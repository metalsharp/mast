// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// The Mac's voices for SAPI: which there are, as the registry's tokens, and what they say, by AVSpeechSynthesizer. Its calls
// back come on the main thread, which the host keeps turning. AVFAudio is loaded when something is said.
#define BOOL WINDOWS_BOOL
#include "speech.hpp"
#undef BOOL
#import <AVFAudio/AVFAudio.h>
#import <AudioToolbox/AudioToolbox.h>
#include <algorithm>
#include <cmath>
#include <dlfcn.h>

@interface MastSpeaking : NSObject <AVSpeechSynthesizerDelegate>
@property dispatch_semaphore_t done;
@end
@implementation MastSpeaking
- (void)speechSynthesizer:(AVSpeechSynthesizer *)s didFinishSpeechUtterance:(AVSpeechUtterance *)u { dispatch_semaphore_signal(self.done); }
- (void)speechSynthesizer:(AVSpeechSynthesizer *)s didCancelSpeechUtterance:(AVSpeechUtterance *)u { dispatch_semaphore_signal(self.done); }
@end

namespace speech {

static bool load() { static const bool there = dlopen("/System/Library/Frameworks/AVFAudio.framework/AVFAudio", RTLD_LAZY) != nullptr; return there; }
static std::u16string wide(NSString *t) { std::u16string o(t.length, 0); [t getCharacters:reinterpret_cast<unichar *>(o.data()) range:NSMakeRange(0, o.size())]; return o; }
static NSString *mac(const std::u16string &t) { return [NSString stringWithCharacters:reinterpret_cast<const unichar *>(t.data()) length:t.size()]; }

// Windows' number of a language, by the Mac's table, as the runtime knows only the language that programs run in.
uint32_t language_number(const std::u16string &name) {
    @autoreleasepool { return CFLocaleGetWindowsLocaleCodeFromLocaleIdentifier((__bridge CFStringRef)[mac(name) stringByReplacingOccurrencesOfString:@"-" withString:@"_"]); }
}
// Of each voice the best form that is installed. The novelties and Eloquence's eight for every language are left out, and so
// are personal voices, which say who the Mac's user is.
static std::vector<Voice> installed() {
    std::vector<Voice> all;
    @autoreleasepool {
        if (!load()) return all;
        NSMutableDictionary<NSString *, AVSpeechSynthesisVoice *> *best = [NSMutableDictionary dictionary];
        for (AVSpeechSynthesisVoice *v in [NSClassFromString(@"AVSpeechSynthesisVoice") speechVoices]) {
            if (v.voiceTraits & (AVSpeechSynthesisVoiceTraitIsNoveltyVoice | AVSpeechSynthesisVoiceTraitIsPersonalVoice) || [v.identifier containsString:@".eloquence."]) continue;
            // The name of a better form has it in brackets: Ava (Premium).
            NSString *name = [v.name componentsSeparatedByString:@" ("].firstObject, *key = [NSString stringWithFormat:@"%@ %@", v.language, name];
            if (!best[key] || best[key].quality < v.quality) best[key] = v;
        }
        for (NSString *key in [best.allKeys sortedArrayUsingSelector:@selector(compare:)]) {
            AVSpeechSynthesisVoice *v = best[key];
            Voice o{ wide(v.identifier), wide([v.name componentsSeparatedByString:@" ("].firstObject), wide(v.language), int(v.gender), 0, {} };
            o.lcid = language_number(o.language);
            if (!o.lcid || (o.lcid & 0x3FF) == 0 || o.lcid == 0x1000) continue;     // a language that Windows has no number for
            std::u16string plain;
            for (char16_t c : o.name) plain += (c | 32) >= 'a' && (c | 32) <= 'z' ? char16_t(c & ~32) : c < 128 ? u'_' : c;
            o.token = u"TTS_MAC_" + wide(v.language.uppercaseString) + u"_" + plain;
            all.push_back(o);
        }
    }
    return all;
}
static const std::vector<Voice> &voices() { static const auto all = installed(); return all; }
static std::u16string best_token() {
    static const std::u16string id = [] {
        std::u16string pick;
        @autoreleasepool {
            // The one that the Mac takes for the program's language, or the first of that language.
            WCHAR name[86] = {};
            program<int32_t>("kernel32.dll", "GetUserDefaultLocaleName", mbi::out<WCHAR, mbi::fixed(86)>{ name }, int32_t(85));
            std::u16string language = *name ? std::u16string(name) : u"en-US", chosen;
            if (load()) if (AVSpeechSynthesisVoice *v = [NSClassFromString(@"AVSpeechSynthesisVoice") voiceWithLanguage:mac(language)]) chosen = wide(v.identifier);
            for (auto &v : voices()) if (v.identifier == chosen) pick = v.token;
            if (pick.empty()) for (auto &v : voices()) if (same(v.language, language)) { pick = v.token; break; }
            if (pick.empty()) for (auto &v : voices()) if (v.language == u"en-US") { pick = v.token; break; }
            if (pick.empty() && !voices().empty()) pick = voices()[0].token;
        }
        return pick.empty() ? pick : std::u16string(VOICES) + u"\\Tokens\\" + pick;
    }();
    return id;
}
std::u16string default_voice() { put_voices(); return best_token(); }
// As installed voices are there on Windows. The keys are this process's own and go with it, so that a container that is used on
// another Mac, or after a voice was removed, has only what is there.
void put_voices() {
    static std::once_flag once;
    std::call_once(once, [] {
        const std::u16string root = u"SOFTWARE\\Microsoft\\Speech\\Voices\\Tokens";
        for (auto &v : voices()) {
            Key k(Key::root(HKLM), root + u"\\" + v.token, true, true), a(Key::root(HKLM), root + u"\\" + v.token + u"\\Attributes", true, true);
            std::u16string language = wide([[NSLocale localeWithLocaleIdentifier:@"en_US"] localizedStringForLocaleIdentifier:mac(v.language)]);
            std::u16string shown = v.name + u" - " + (language.empty() ? v.language : language);
            char hex[12];
            snprintf(hex, sizeof hex, "%X", v.lcid);
            k.set(u"", shown); k.set(widen(hex), shown); k.set(u"CLSID", guid_text(OWN_ENGINE)); k.set(u"MacVoice", v.identifier);
            a.set(u"Name", v.name); a.set(u"Language", widen(hex)); a.set(u"Vendor", u"Apple"); a.set(u"Version", u"1.0"); a.set(u"Age", u"Adult");
            if (v.gender) a.set(u"Gender", v.gender == 1 ? u"Male" : u"Female");
        }
        // The sound devices, by the numbers that winmm has for them.
        DWORD n = program<DWORD>("winmm.dll", "waveOutGetNumDevs");
        for (DWORD i = 0; i < n && i < 16; i++) {
            Reachable c(84);
            if (host->narrow ? program<DWORD>("winmm.dll", "waveOutGetDevCapsW", i, static_cast<void *>(c.data()), DWORD(84)) : program<DWORD>("winmm.dll", "waveOutGetDevCapsW", uint64_t(i), static_cast<void *>(c.data()), DWORD(84))) continue;
            std::u16string name = reinterpret_cast<const char16_t *>(c.data() + 8);
            Key k(Key::root(HKLM), u"SOFTWARE\\Microsoft\\Speech\\AudioOutput\\Tokens\\MMAudioOut" + number(i), true, true), a(k.handle(), u"Attributes", true, true);
            k.set(u"", name); k.set(u"CLSID", u"{A8C680EB-3D32-11D2-9EE7-00C04F797396}"); k.set(u"DeviceId", 4, &i, 4); k.set(u"DeviceName", name);
            a.set(u"Vendor", u"Microsoft"); a.set(u"Technology", u"MMSys");
        }
        Key(Key::root(HKLM), u"SOFTWARE\\Microsoft\\Speech\\Recognizers\\Tokens", true, true);     // of which there are none
    });
}

// The synthesizer's rate for one of SAPI's, which goes to three times as fast and to a third: 0.5 is as usual, and these are the
// speeds that were measured with the others.
static float rate_for(int rate) {
    static const std::pair<double, float> measured[] = { { 0.55, 0.0f }, { 0.67, 0.1f }, { 0.715, 0.2f }, { 0.833, 0.3f }, { 0.91, 0.4f }, { 1, 0.5f }, { 1.29, 0.55f }, { 1.585, 0.6f }, { 1.827, 0.65f }, { 2.1, 0.7f }, { 2.79, 0.8f }, { 4.04, 1.0f } };
    double speed = pow(3, std::clamp(rate, -10, 10) / 10.0);
    if (speed <= measured[0].first) return measured[0].second;
    for (size_t i = 1; i < std::size(measured); i++) if (speed <= measured[i].first) {
        auto [a, x] = measured[i - 1];
        auto [b, y] = measured[i];
        return x + (y - x) * float((speed - a) / (b - a));
    }
    return 1;
}
bool synthesize(const std::u16string &text, const std::u16string &voice, int rate, int pitch, Spoken &out) {
    static std::mutex one;
    std::lock_guard g(one);
    @autoreleasepool {
        if (!load()) return false;
        static AVSpeechSynthesizer *synthesizer = [[NSClassFromString(@"AVSpeechSynthesizer") alloc] init];
        static MastSpeaking *delegate = [[MastSpeaking alloc] init];
        AVSpeechUtterance *u = [NSClassFromString(@"AVSpeechUtterance") speechUtteranceWithString:mac(text)];
        if (!synthesizer || !u) return false;
        dispatch_semaphore_t done = dispatch_semaphore_create(0);
        delegate.done = done;
        synthesizer.delegate = delegate;
        u.voice = [NSClassFromString(@"AVSpeechSynthesisVoice") voiceWithIdentifier:mac(voice)];
        u.rate = rate_for(rate);
        u.pitchMultiplier = std::clamp(float(pow(2, std::clamp(pitch, -24, 24) / 24.0)), 0.5f, 2.0f);
        // What still comes after this gave up must not go to memory that is gone.
        auto got = std::make_shared<Spoken>();
        auto lock = std::make_shared<std::mutex>();
        auto count = std::make_shared<std::atomic<size_t>>(0);
        [synthesizer writeUtterance:u toBufferCallback:^(AVAudioBuffer *b) {
            AVAudioPCMBuffer *p = static_cast<AVAudioPCMBuffer *>(b);
            std::lock_guard g(*lock);
            size_t n = p.frameLength, step = p.stride;
            got->rate = p.format.sampleRate;
            size_t at = got->samples.size();
            got->samples.resize(at + n);
            if (auto f = p.floatChannelData) for (size_t i = 0; i < n; i++) got->samples[at + i] = f[0][i * step];
            else if (auto s = p.int16ChannelData) for (size_t i = 0; i < n; i++) got->samples[at + i] = float(s[0][i * step]) / 32768;
            else if (auto l = p.int32ChannelData) for (size_t i = 0; i < n; i++) got->samples[at + i] = float(l[0][i * step]) / 2147483648.0f;
            ++*count;
        } toMarkerCallback:^(NSArray<AVSpeechSynthesisMarker *> *marks) {
            std::lock_guard g(*lock);
            for (AVSpeechSynthesisMarker *m in marks) {
                if (m.mark != AVSpeechSynthesisMarkerMarkWord && m.mark != AVSpeechSynthesisMarkerMarkSentence) continue;
                got->marks.push_back({ m.mark == AVSpeechSynthesisMarkerMarkSentence, m.textRange.location, m.textRange.length, m.byteSampleOffset / 4 });
            }
            ++*count;
        }];
        for (size_t before = 0; dispatch_semaphore_wait(done, dispatch_time(DISPATCH_TIME_NOW, 20ll * NSEC_PER_SEC)); before = *count) {
            if (*count != before) continue;
            say(MBI_LOG_ERROR, "the Mac's synthesizer doesn't answer");
            [synthesizer stopSpeakingAtBoundary:AVSpeechBoundaryImmediate];
            synthesizer = nil;
            return false;
        }
        std::lock_guard l(*lock);
        out = std::move(*got);
        // The sentence before the word that it begins with.
        std::stable_sort(out.marks.begin(), out.marks.end(), [](auto &a, auto &b) { return a.offset != b.offset ? a.offset < b.offset : a.sentence > b.sentence; });
        return true;
    }
}

static AudioStreamBasicDescription described(const Wave &w) {
    AudioStreamBasicDescription d{};
    d.mSampleRate = w.rate; d.mChannelsPerFrame = w.channels; d.mFramesPerPacket = 1; d.mBytesPerFrame = d.mBytesPerPacket = w.align; d.mBitsPerChannel = w.bits;
    d.mFormatID = w.tag == 6 ? kAudioFormatALaw : w.tag == 7 ? kAudioFormatULaw : kAudioFormatLinearPCM;
    if (w.tag == 3) d.mFormatFlags = kAudioFormatFlagIsFloat | kAudioFormatFlagIsPacked;
    else if (w.tag == 1) d.mFormatFlags = kAudioFormatFlagIsPacked | (w.bits > 8 ? kAudioFormatFlagIsSignedInteger : 0);
    return d;
}
Converter::Converter(const Wave &a, const Wave &b) : from(a), to(b) {
    if (a == b) return;
    for (auto *w : { &a, &b }) if ((w->tag != 1 && w->tag != 3 && w->tag != 6 && w->tag != 7) || !w->channels || !w->rate || !w->bits || w->align != w->channels * w->bits / 8) return;
    auto x = described(a), y = described(b);
    AudioConverterRef c = nullptr;
    if (!AudioConverterNew(&x, &y, &c)) converter = c;
    if (c && a.channels == 1 && b.channels > 1) { std::vector<SInt32> map(b.channels, 0); AudioConverterSetProperty(c, kAudioConverterChannelMap, UInt32(map.size() * 4), map.data()); }
}
Converter::~Converter() { if (converter) AudioConverterDispose(static_cast<AudioConverterRef>(converter)); }
std::string Converter::turn(const void *data, size_t size, bool last) {
    if (from == to) return std::string(static_cast<const char *>(data), size);
    std::string out;
    if (!converter) return out;
    struct Input { const void *data; UInt32 size; const Wave *w; bool last; } in{ data, UInt32(size / from.align * from.align), &from, last };
    constexpr OSStatus ENOUGH = 'mast';
    std::vector<char> room(4096 * size_t(to.align));
    for (;;) {
        UInt32 frames = 4096;
        AudioBufferList list{ 1, { { to.channels, UInt32(room.size()), room.data() } } };
        OSStatus e = AudioConverterFillComplexBuffer(static_cast<AudioConverterRef>(converter), [](AudioConverterRef, UInt32 *packets, AudioBufferList *to, AudioStreamPacketDescription **, void *with) -> OSStatus {
            auto *in = static_cast<Input *>(with);
            if (!in->size) { *packets = 0; return in->last ? noErr : ENOUGH; }
            to->mBuffers[0] = { in->w->channels, in->size, const_cast<void *>(in->data) };
            *packets = in->size / in->w->align;
            in->size = 0;
            return noErr;
        }, &in, &frames, &list, nullptr);
        out.append(room.data(), frames * size_t(to.align));
        if (e || !frames) break;
    }
    return out;
}

} // namespace speech
