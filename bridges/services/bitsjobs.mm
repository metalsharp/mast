// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// BITS' jobs and their transfers. Windows has a service for them; here each process that uses BITS works on the jobs of the
// whole container: a job is a file in C:\ProgramData\Microsoft\Network\Downloader, and who holds the lock of a job
// transfers it. When that process ends its lock goes, and another one takes the job up from where it was. If no program that
// uses BITS runs, nothing is transferred until one does.
#import <Foundation/Foundation.h>
// Windows' BOOL has 32 bits.
#define BOOL WINDOWS_BOOL
#include "bits.hpp"
#undef BOOL
#include <condition_variable>
#include <fcntl.h>
#include <set>
#include <sys/file.h>
#include <sys/stat.h>
#include <unistd.h>

namespace bits {

static const std::string &folder() {
    static const std::string at = [] {
        std::u16string windows = u"C:\\ProgramData\\Microsoft\\Network\\Downloader";
        if (!make_folders(windows)) return std::string();
        std::string f = writable(windows + u"\\jobs.lock");
        if (!f.empty()) f.resize(f.rfind('/'));
        return f;
    }();
    return at;
}
static std::string file_of(const GUID &id, const char *kind) { return folder() + "/" + narrow(guid_text(id).c_str()) + kind; }

// A file for a lock. Of several processes that make it at the same moment macOS tells some that there is none, so they ask again.
static int lock_file(const char *path) {
    int f = -1;
    for (int i = 0; f < 0 && i < 8; i++) f = open(path, O_RDWR | O_CREAT | O_CLOEXEC, 0644);
    return f;
}
// One lock for all jobs, held for the moment of a change.
struct Lock {
    int f;
    Lock() : f(lock_file((folder() + "/jobs.lock").c_str())) { if (f >= 0) while (flock(f, LOCK_EX) && errno == EINTR); }
    ~Lock() { if (f >= 0) close(f); }
};

static NSString *string(const std::u16string &t) { return [NSString stringWithCharacters:reinterpret_cast<const unichar *>(t.data()) length:t.size()]; }
static std::u16string string(id o) {
    if (![o isKindOfClass:NSString.class]) return {};
    NSString *s = o;
    std::u16string t(s.length, 0);
    [s getCharacters:reinterpret_cast<unichar *>(t.data()) range:NSMakeRange(0, s.length)];
    return t;
}
static uint64_t whole(id o) { return [o isKindOfClass:NSNumber.class] ? [o unsignedLongLongValue] : 0; }

// What a job has, for writing and for reading: `each` gets the name and the place of every field.
template <class J, class F> static void fields(J &j, F each) {
    each(@"name", j.name); each(@"description", j.description); each(@"command", j.command); each(@"parameters", j.parameters); each(@"headers", j.headers);
    each(@"proxy", j.proxy); each(@"bypass", j.bypass); each(@"owner", j.owner); each(@"type", j.type); each(@"state", j.state); each(@"priority", j.priority); each(@"proxyUsage", j.proxy_usage);
    each(@"notify", j.notify); each(@"retryDelay", j.retry_delay); each(@"noProgress", j.no_progress); each(@"errors", j.errors); each(@"acl", j.acl); each(@"peers", j.peers);
    each(@"mostTime", j.most_time); each(@"security", j.security); each(@"created", j.created); each(@"modified", j.modified); each(@"transferred", j.transferred); each(@"retryAt", j.retry_at);
    each(@"progressAt", j.progress_at); each(@"order", j.order); each(@"context", j.context); each(@"error", j.error); each(@"errorFile", j.error_file); each(@"told", j.told);
}
static std::string written(const Job &j) {
    NSMutableDictionary *d = [NSMutableDictionary dictionary];
    fields(j, [&](NSString *name, const auto &v) {
        if constexpr (requires { v.size(); }) d[name] = string(v);
        else if constexpr (std::is_same_v<std::remove_cvref_t<decltype(v)>, bool>) d[name] = @(v ? 1 : 0);
        else if constexpr (std::is_signed_v<std::remove_cvref_t<decltype(v)>>) d[name] = @(uint64_t(uint32_t(v)));
        else d[name] = @(uint64_t(v));
    });
    NSMutableArray *files = [NSMutableArray array];
    for (auto &f : j.files) {
        NSMutableArray *ranges = [NSMutableArray array];
        for (auto &r : f.ranges) { [ranges addObject:@(r.InitialOffset)]; [ranges addObject:@(r.Length)]; }
        [files addObject:@{ @"remote": string(f.remote), @"local": string(f.local), @"temporary": string(f.temporary), @"mark": @(f.mark.c_str()) ?: @"", @"total": @(f.total), @"done": @(f.done),
                            @"complete": @(f.complete ? 1 : 0), @"ranges": ranges }];
    }
    d[@"files"] = files;
    NSData *data = [NSPropertyListSerialization dataWithPropertyList:d format:NSPropertyListXMLFormat_v1_0 options:0 error:nil];
    return data ? std::string(static_cast<const char *>(data.bytes), data.length) : std::string();
}
static bool load(const GUID &id, Job &j) {
    std::string text;
    if (!read_file(file_of(id, ".job"), text)) return false;
    NSObject *parsed = [NSPropertyListSerialization propertyListWithData:[NSData dataWithBytes:text.data() length:text.size()] options:0 format:nil error:nil];
    if (![parsed isKindOfClass:NSDictionary.class]) return false;
    NSDictionary *d = static_cast<NSDictionary *>(parsed);
    j = Job();
    j.id = id;
    fields(j, [&](NSString *name, auto &v) {
        using T = std::remove_cvref_t<decltype(v)>;
        if constexpr (requires { v.size(); }) v = string(d[name]); else v = static_cast<T>(whole(d[name]));
    });
    NSArray *files = d[@"files"];
    if ([files isKindOfClass:NSArray.class]) for (NSDictionary *e in files) {
        if (![e isKindOfClass:NSDictionary.class]) continue;
        File f;
        f.remote = string(e[@"remote"]); f.local = string(e[@"local"]); f.temporary = string(e[@"temporary"]); f.mark = narrow(string(e[@"mark"]).c_str());
        f.total = whole(e[@"total"]); f.done = whole(e[@"done"]); f.complete = whole(e[@"complete"]) != 0;
        NSArray *r = e[@"ranges"];
        if ([r isKindOfClass:NSArray.class]) for (NSUInteger i = 0; i + 1 < r.count; i += 2) f.ranges.push_back({ whole(r[i]), whole(r[i + 1]) });
        j.files.push_back(f);
    }
    return true;
}

std::vector<Job> jobs() {
    std::vector<Job> all;
    @autoreleasepool {
        Lock l;
        for (NSString *name in [NSFileManager.defaultManager contentsOfDirectoryAtPath:@(folder().c_str()) error:nil]) {
            GUID id;
            Job j;
            if ([name hasSuffix:@".job"] && read_guid(string(name.stringByDeletingPathExtension), id) && load(id, j)) all.push_back(j);
        }
    }
    std::sort(all.begin(), all.end(), [](const Job &a, const Job &b) { return a.order < b.order; });
    return all;
}
HRESULT with(const GUID &id, bool change, const std::function<HRESULT(Job &)> &what) {
    @autoreleasepool {
        Lock l;
        Job j;
        if (!load(id, j)) return NOT_FOUND;
        HRESULT r = what(j);
        if (change && r >= 0 && j.state != ACKNOWLEDGED && j.state != CANCELLED && !write_file(file_of(id, ".job"), written(j))) return E_FAIL;
        return r;
    }
}
bool add(const Job &j) { @autoreleasepool { Lock l; return write_file(file_of(j.id, ".job"), written(j)); } }
void remove(const GUID &id) { Lock l; unlink(file_of(id, ".job").c_str()); unlink(file_of(id, ".run").c_str()); }

// Passwords stay in the process that gave them.
static std::mutex credentials_lock;
static std::map<std::string, std::pair<std::u16string, std::u16string>> &credentials() { static auto *c = new std::map<std::string, std::pair<std::u16string, std::u16string>>; return *c; }
static std::string key(const GUID &id) { return { reinterpret_cast<const char *>(&id), 16 }; }
void set_credentials(const GUID &id, const std::u16string &user, const std::u16string &password) {
    std::lock_guard g(credentials_lock);
    if (user.empty()) credentials().erase(key(id)); else credentials()[key(id)] = { user, password };
}

// The queue.

static std::mutex queue_lock;
static std::condition_variable queue_came;
static bool queue_poked;
void wake() { { std::lock_guard g(queue_lock); queue_poked = true; } queue_came.notify_all(); }

static HRESULT code_of(NSError *e) {
    if (![e.domain isEqual:NSURLErrorDomain]) return hr(0x80072EFD);
    switch (e.code) {       // WinINet's codes, which BITS gives as HRESULTs
    case NSURLErrorTimedOut: return hr(0x80072EE2);
    case NSURLErrorCannotFindHost: case NSURLErrorDNSLookupFailed: return hr(0x80072EE7);
    case NSURLErrorNetworkConnectionLost: return hr(0x80072EFE);
    case NSURLErrorNotConnectedToInternet: return hr(0x80200010);
    case NSURLErrorBadURL: case NSURLErrorUnsupportedURL: return hr(0x80072EE5);
    case NSURLErrorServerCertificateHasBadDate: case NSURLErrorServerCertificateNotYetValid: return hr(0x80072F05);
    case NSURLErrorServerCertificateUntrusted: case NSURLErrorServerCertificateHasUnknownRoot: return hr(0x80072F0D);
    case NSURLErrorSecureConnectionFailed: return hr(0x80072F7D);
    }
    return hr(0x80072EFD);
}
static bool lasting(HRESULT r) { return r == hr(0x80072EE5) || r == hr(0x80072F05) || r == hr(0x80072F0D); }

} // namespace bits

// One part of one file, from the server into the temporary file.
@interface MastTransfer : NSObject <NSURLSessionDataDelegate> {
@public
    GUID job;
    size_t index;
    int file;
    uint64_t at, start, wanted;             // where the next byte goes, where the part began, and how much a range has, or 0
    uint64_t saved;                         // when the job's file last heard of it, in ms
    HRESULT failed;
    int context;
    bool stopped, retry;
    std::u16string user, password;
    dispatch_semaphore_t done;
}
@end
static uint64_t ms() { return clock_gettime_nsec_np(CLOCK_UPTIME_RAW) / 1000000; }
@implementation MastTransfer
- (void)fail:(HRESULT)code context:(int)what retry:(bool)again { if (!failed) { failed = code; context = what; retry = again; } }
// Tells the job how far this is. False if somebody suspended it, or it is gone.
- (bool)tell:(bool)now {
    if (!now && ms() - saved < 250) return true;
    saved = ms();
    uint64_t upto = at;
    size_t which = index;
    HRESULT r = bits::with(job, true, [&](bits::Job &j) {
        if (which >= j.files.size() || (j.state != bits::TRANSFERRING && j.state != bits::CONNECTING)) return E_FAIL;
        if (j.files[which].done != upto) j.progress_at = file_time();
        j.files[which].done = upto;
        j.state = bits::TRANSFERRING;
        return S_OK;
    });
    if (r < 0) stopped = true;
    return r >= 0;
}
- (void)URLSession:(NSURLSession *)session dataTask:(NSURLSessionDataTask *)task didReceiveResponse:(NSURLResponse *)response completionHandler:(void (^)(NSURLSessionResponseDisposition))next {
    NSHTTPURLResponse *r = static_cast<NSHTTPURLResponse *>(response);
    long long size = -1;
    if (![r isKindOfClass:NSHTTPURLResponse.class]) [self fail:hr(0x80072EFD) context:bits::TRANSPORT retry:true];
    else if (r.statusCode >= 400) {
        // What the server may do later is tried again.
        bool later = r.statusCode == 408 || r.statusCode == 429 || r.statusCode == 500 || (r.statusCode >= 502 && r.statusCode <= 504);
        [self fail:hr(0x80190000 | uint32_t(r.statusCode)) context:bits::REMOTE_FILE retry:later];
    } else {
        size = r.expectedContentLength;
        if (size < 0) [self fail:bits::NO_SIZE context:bits::REMOTE_FILE retry:false];
        else if (r.statusCode != 206 && wanted) [self fail:bits::NO_RANGES context:bits::REMOTE_FILE retry:false];
        else if (r.statusCode != 206 && at) { at = 0; if (ftruncate(file, 0)) [self fail:hr(0x80070070) context:bits::LOCAL_FILE retry:true]; }   // another file than before: from its start
    }
    if (!failed) {
        NSString *mark = [r valueForHTTPHeaderField:@"ETag"] ?: [r valueForHTTPHeaderField:@"Last-Modified"] ?: @"";
        std::string text = mark.UTF8String;
        if (text.starts_with("W/")) text.clear();       // a weak one doesn't say that the bytes are the same
        uint64_t total = wanted ? 0 : at + uint64_t(size), upto = at;
        size_t which = index;
        HRESULT e = bits::with(job, true, [&](bits::Job &j) {
            if (which >= j.files.size() || (j.state != bits::CONNECTING && j.state != bits::TRANSFERRING)) return E_FAIL;
            j.state = bits::TRANSFERRING;
            j.files[which].mark = text;
            if (total) j.files[which].total = total;
            else if (j.files[which].ranges.empty()) j.files[which].total = 0;
            j.files[which].done = upto;
            return S_OK;
        });
        if (e < 0) stopped = true;
        saved = ms();
    }
    next(failed || stopped ? NSURLSessionResponseCancel : NSURLSessionResponseAllow);
}
- (void)URLSession:(NSURLSession *)session dataTask:(NSURLSessionDataTask *)task didReceiveData:(NSData *)data {
    if (failed || stopped) return;
    __block bool good = true;
    [data enumerateByteRangesUsingBlock:^(const void *bytes, NSRange range, BOOL *stop) {
        for (size_t n = 0; n < range.length;) {
            ssize_t w = pwrite(self->file, static_cast<const char *>(bytes) + n, range.length - n, off_t(self->at));
            if (w <= 0) { good = false; *stop = YES; return; }
            n += size_t(w);
            self->at += uint64_t(w);
        }
    }];
    if (!good) { [self fail:hr(0x80070070) context:bits::LOCAL_FILE retry:true]; [task cancel]; }        // ERROR_DISK_FULL
    else if (![self tell:false] || leaving) { stopped = true; [task cancel]; }
}
- (void)URLSession:(NSURLSession *)session task:(NSURLSessionTask *)task didReceiveChallenge:(NSURLAuthenticationChallenge *)c completionHandler:(void (^)(NSURLSessionAuthChallengeDisposition, NSURLCredential *))next {
    NSString *how = c.protectionSpace.authenticationMethod;
    bool password_asked = [how isEqual:NSURLAuthenticationMethodHTTPBasic] || [how isEqual:NSURLAuthenticationMethodHTTPDigest] || [how isEqual:NSURLAuthenticationMethodNTLM];
    if (!password_asked) next(NSURLSessionAuthChallengePerformDefaultHandling, nil);
    else if (user.empty() || c.previousFailureCount) next(NSURLSessionAuthChallengeRejectProtectionSpace, nil);
    else next(NSURLSessionAuthChallengeUseCredential, [NSURLCredential credentialWithUser:bits::string(user) password:bits::string(password) persistence:NSURLCredentialPersistenceNone]);
}
- (void)URLSession:(NSURLSession *)session dataTask:(NSURLSessionDataTask *)task willCacheResponse:(NSCachedURLResponse *)r completionHandler:(void (^)(NSCachedURLResponse *))next { next(nil); }
- (void)URLSession:(NSURLSession *)session task:(NSURLSessionTask *)task didCompleteWithError:(NSError *)error {
    if (error && !failed && !stopped) { HRESULT r = bits::code_of(error); say(MBI_LOG_WARNING, "a BITS transfer failed: %s %ld", error.domain.UTF8String, long(error.code)); [self fail:r context:bits::TRANSPORT retry:!bits::lasting(r)]; }
    dispatch_semaphore_signal(done);
}
@end

namespace bits {

struct Outcome { HRESULT code = S_OK; int context = 0; bool retry = false, stopped = false; };

static Outcome fetch(const Job &j, size_t index, int file, uint64_t from, const BG_FILE_RANGE *range, uint64_t *end) {
    const File &f = j.files[index];
    NSURL *url = [NSURL URLWithString:string(f.remote) encodingInvalidCharacters:YES];
    if (!url) return { hr(0x80072EE5), REMOTE_FILE };
    NSURLSessionConfiguration *c = NSURLSessionConfiguration.ephemeralSessionConfiguration;
    c.requestCachePolicy = NSURLRequestReloadIgnoringLocalCacheData;
    c.URLCache = nil;
    c.timeoutIntervalForRequest = 60;
    if (j.proxy_usage == 1) c.connectionProxyDictionary = @{};              // no proxy
    else if (j.proxy_usage == 2) {                                          // the job's own: "http=host:port;…" or "host:port"
        NSMutableDictionary *d = [NSMutableDictionary dictionary];
        for (NSString *one in [string(j.proxy) componentsSeparatedByCharactersInSet:[NSCharacterSet characterSetWithCharactersInString:@"; ,"]]) {
            NSString *kind = nil, *at = one;
            NSRange is = [one rangeOfString:@"="];
            if (is.length) { kind = [one substringToIndex:is.location].lowercaseString; at = [one substringFromIndex:is.location + 1]; }
            NSRange scheme = [at rangeOfString:@"://"];
            if (scheme.length) at = [at substringFromIndex:NSMaxRange(scheme)];
            NSRange colon = [at rangeOfString:@":" options:NSBackwardsSearch];
            NSString *name = colon.length ? [at substringToIndex:colon.location] : at;
            NSNumber *port = @(colon.length ? [at substringFromIndex:colon.location + 1].intValue : 80);
            if (!name.length) continue;
            if (!kind || [kind isEqual:@"http"]) { d[@"HTTPEnable"] = @1; d[@"HTTPProxy"] = name; d[@"HTTPPort"] = port; }
            if (!kind || [kind isEqual:@"https"]) { d[@"HTTPSEnable"] = @1; d[@"HTTPSProxy"] = name; d[@"HTTPSPort"] = port; }
        }
        c.connectionProxyDictionary = d;
    }
    MastTransfer *t = [MastTransfer new];
    t->job = j.id;
    t->index = index;
    t->file = file;
    t->at = t->start = from;
    t->wanted = range ? range->Length : 0;
    t->done = dispatch_semaphore_create(0);
    { std::lock_guard g(credentials_lock); auto at = credentials().find(key(j.id)); if (at != credentials().end()) { t->user = at->second.first; t->password = at->second.second; } }
    NSMutableURLRequest *r = [NSMutableURLRequest requestWithURL:url];
    [r setValue:@"Microsoft BITS/7.8" forHTTPHeaderField:@"User-Agent"];
    [r setValue:@"identity" forHTTPHeaderField:@"Accept-Encoding"];
    for (NSString *line in [string(j.headers) componentsSeparatedByString:@"\r\n"]) {
        NSRange colon = [line rangeOfString:@":"];
        if (colon.length && colon.location) [r setValue:[[line substringFromIndex:NSMaxRange(colon)] stringByTrimmingCharactersInSet:NSCharacterSet.whitespaceCharacterSet] forHTTPHeaderField:[line substringToIndex:colon.location]];
    }
    if (range && range->Length == SIZE_UNKNOWN) [r setValue:[NSString stringWithFormat:@"bytes=%llu-", range->InitialOffset] forHTTPHeaderField:@"Range"];
    else if (range) [r setValue:[NSString stringWithFormat:@"bytes=%llu-%llu", range->InitialOffset, range->InitialOffset + range->Length - 1] forHTTPHeaderField:@"Range"];
    else if (from) {
        [r setValue:[NSString stringWithFormat:@"bytes=%llu-", from] forHTTPHeaderField:@"Range"];
        if (!f.mark.empty()) [r setValue:@(f.mark.c_str()) forHTTPHeaderField:@"If-Range"];
    }
    NSURLSession *s = [NSURLSession sessionWithConfiguration:c delegate:t delegateQueue:nil];
    NSURLSessionDataTask *task = [s dataTaskWithRequest:r];
    [task resume];
    // Somebody may suspend a job whose server says nothing.
    while (dispatch_semaphore_wait(t->done, dispatch_time(DISPATCH_TIME_NOW, 300 * NSEC_PER_MSEC))) {
        bool goes_on = false;
        with(j.id, false, [&](Job &now) { goes_on = now.state == CONNECTING || now.state == TRANSFERRING; return S_OK; });
        if (!goes_on || leaving) { t->stopped = true; [task cancel]; }
    }
    [s invalidateAndCancel];
    if (end) *end = t->at;
    if (!t->failed && !t->stopped) [t tell:true];
    return { t->failed, t->context, t->retry, t->stopped };
}

static Outcome transfer_file(const GUID &id, size_t index) {
    Job j;
    if (with(id, false, [&](Job &now) { j = now; return S_OK; }) < 0) return { S_OK, 0, false, true };
    File &f = j.files[index];
    DWORD refused = 0;
    std::string at = writable(f.temporary, &refused);
    if (at.empty()) return { hr(0x80070000 | (refused ? refused : 3)), LOCAL_FILE };
    struct stat s;
    int file = open(at.c_str(), O_RDWR | O_CLOEXEC);
    if (file < 0) return { hr(0x80070005), LOCAL_FILE };
    Outcome o;
    uint64_t end = 0;
    if (f.ranges.empty()) {
        // No more than what both the job and the file have.
        uint64_t from = f.done;
        if (fstat(file, &s) || uint64_t(s.st_size) < from) from = 0;
        if (f.total != SIZE_UNKNOWN && from >= f.total) from = 0;
        if (ftruncate(file, off_t(from))) from = 0;
        o = fetch(j, index, file, from, nullptr, &end);
        // The connection went before the end: there is more.
        if (!o.code && !o.stopped) { with(id, false, [&](Job &now) { if (now.files[index].total != end) o = { hr(0x80072EFE), TRANSPORT, true }; return S_OK; }); }
    } else {
        // The ranges one after the other, from the start each time.
        uint64_t to = 0;
        if (ftruncate(file, 0)) to = 0;
        for (auto &r : f.ranges) { o = fetch(j, index, file, to, &r, &end); if (o.code || o.stopped) break; to = end; }
    }
    if (!o.code && !o.stopped) {
        with(id, true, [&](Job &now) { File &n = now.files[index]; n.complete = true; n.total = n.done = end; now.modified = file_time(); return S_OK; });
    }
    close(file);
    return o;
}

static void run_command(const Job &j) {
    if (j.command.empty()) return;
    bool mine = false;
    with(j.id, true, [&](Job &now) { mine = !now.told; now.told = true; return S_OK; });
    if (!mine) return;
    // The parameters begin with the program's name, as the documentation asks.
    DWORD e = start_program(j.command, j.parameters.empty() ? u"\"" + j.command + u"\"" : j.parameters, u"", nullptr, nullptr);
    if (e) say(MBI_LOG_WARNING, "the command of a BITS job didn't start: %u", e);
}

// All of a job's files, one after the other. The caller has the job's lock.
static void transfer(const GUID &id) {
    size_t index = 0;
    HRESULT begun = with(id, true, [&](Job &j) { j.state = CONNECTING; j.context = j.error = 0; j.error_file = -1; if (!j.progress_at) j.progress_at = file_time(); return S_OK; });
    if (begun < 0) return;
    for (;; index++) {
        bool over = false, there = false;
        HRESULT r = with(id, false, [&](Job &j) { over = index >= j.files.size(); there = !over && j.files[index].complete; return j.state == CONNECTING || j.state == TRANSFERRING ? S_OK : E_FAIL; });
        if (r < 0 || leaving) return;
        if (over) break;
        if (there) continue;
        Outcome o;
        @autoreleasepool { o = transfer_file(id, index); }
        if (o.stopped) return;
        if (!o.code) continue;
        Job now;
        with(id, true, [&](Job &j) {
            if (j.state != CONNECTING && j.state != TRANSFERRING) return E_FAIL;
            uint64_t time = file_time();
            j.errors++;
            j.error = o.code;
            j.context = o.context;
            j.error_file = int32_t(index);
            // One in the foreground is tried again soon.
            j.retry_at = time + uint64_t(j.priority ? j.retry_delay : std::min(j.retry_delay, 5u)) * 10000000;
            j.state = o.retry && time - j.progress_at < uint64_t(j.no_progress) * 10000000 ? TRANSIENT_ERROR : ERROR;
            j.modified = time;
            now = j;
            return S_OK;
        });
        if (now.state == ERROR && now.notify & 2 && !(now.notify & 4)) run_command(now);
        return;
    }
    Job now;
    with(id, true, [&](Job &j) {
        if (j.state != CONNECTING && j.state != TRANSFERRING) return E_FAIL;
        j.state = TRANSFERRED;
        j.transferred = j.modified = file_time();
        now = j;
        return S_OK;
    });
    if (now.state == TRANSFERRED && now.notify & 1 && !(now.notify & 4)) run_command(now);
}

void notify(const std::vector<Job> &all);       // bits.cpp

static void queue() {
    static std::mutex running_lock;
    static std::set<std::string> running;
    while (!leaving) {
        std::vector<Job> all = jobs();
        uint64_t time = file_time();
        // By priority, and then as they came. Those in the foreground run at once, and of the others one.
        std::stable_sort(all.begin(), all.end(), [](const Job &a, const Job &b) { return a.priority < b.priority; });
        int active = 0;
        for (auto &j : all) {
            bool wants = j.state == QUEUED || j.state == CONNECTING || j.state == TRANSFERRING || (j.state == TRANSIENT_ERROR && time >= j.retry_at);
            if (j.state == TRANSIENT_ERROR && time < j.retry_at) continue;
            if (!wants) continue;
            { std::lock_guard g(running_lock); if (running.count(key(j.id))) { active += j.priority != 0; continue; } }
            if (j.priority && active) continue;
            int job_lock = lock_file(file_of(j.id, ".run").c_str()), background = -1;
            if (job_lock < 0) continue;
            if (flock(job_lock, LOCK_EX | LOCK_NB)) { close(job_lock); active += j.priority != 0; continue; }
            if (j.priority) {
                background = lock_file((folder() + "/background.run").c_str());
                if (background < 0 || flock(background, LOCK_EX | LOCK_NB)) { if (background >= 0) close(background); close(job_lock); active++; continue; }
                active++;
            }
            { std::lock_guard g(running_lock); running.insert(key(j.id)); }
            GUID id = j.id;
            start_thread([id, job_lock, background] {
                transfer(id);
                { std::lock_guard g(running_lock); running.erase(key(id)); }
                close(job_lock);
                if (background >= 0) close(background);
                wake();
            });
        }
        notify(all);
        std::unique_lock g(queue_lock);
        queue_came.wait_for(g, std::chrono::milliseconds(all.empty() ? 1000 : 250), [] { return queue_poked || leaving; });
        queue_poked = false;
    }
}
void begin() {
    static std::once_flag once;
    std::call_once(once, [] { if (folder().empty()) say(MBI_LOG_ERROR, "BITS has no folder for its jobs"); else start_thread(queue); });
}

} // namespace bits
