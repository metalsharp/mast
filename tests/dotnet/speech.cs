// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// System.Speech: a synthesizer, its voices, and a sentence into a wave stream.

using System;
using System.IO;
using System.Linq;
using System.Speech.Synthesis;

static class Program
{
    static int Main()
    {
        Check.Limit(18);
        SpeechSynthesizer synthesizer = null;
        Check.Step("synthesizer", () => synthesizer = new SpeechSynthesizer());
        if (synthesizer == null) return Check.Done("speech");
        Check.Step("builder", () =>
        {
            var builder = new PromptBuilder(); builder.StartSentence(); builder.AppendText("Hello"); builder.EndSentence();
            Check.That(builder.ToXml().Contains("Hello"), "the text in the markup");
        });
        Check.Step("voices", () =>
        {
            var voices = synthesizer.GetInstalledVoices();
            foreach (var voice in voices) Console.WriteLine("   " + voice.VoiceInfo.Name + ", " + voice.VoiceInfo.Culture);
            Check.That(voices.Count > 0, "a voice");
        });
        Check.Step("wave", () =>
        {
            var stream = new MemoryStream();
            synthesizer.SetOutputToWaveStream(stream);
            synthesizer.Speak("Hello from a program.");
            synthesizer.SetOutputToNull();
            var bytes = stream.ToArray();
            Check.That(bytes.Length > 10000 && bytes[0] == 'R' && bytes[8] == 'W', "a wave of some length, not " + bytes.Length + " bytes");
            Check.That(bytes.Skip(100).Any(b => b != 0), "sound in it");
        });
        Check.Step("disposed", () => synthesizer.Dispose());
        return Check.Done("speech");
    }
}
