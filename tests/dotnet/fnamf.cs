// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// FNAMF, FNA's reader of films and songs over Media Foundation: opens a wave file and reads its sound.

using System;
using System.IO;
using System.Runtime.InteropServices;
using System.Text;

static class Program
{
    const string Library = "FNAMF";
    [DllImport(Library, CallingConvention = CallingConvention.Cdecl, CharSet = CharSet.Unicode)]
    static extern void tf_fopen(string path, out IntPtr reader);
    [DllImport(Library, CallingConvention = CallingConvention.Cdecl)] static extern void tf_close(IntPtr reader);
    [DllImport(Library, CallingConvention = CallingConvention.Cdecl)] static extern int tf_hasaudio(IntPtr reader);
    [DllImport(Library, CallingConvention = CallingConvention.Cdecl)] static extern int tf_hasvideo(IntPtr reader);
    [DllImport(Library, CallingConvention = CallingConvention.Cdecl)] static extern void tf_audioinfo(IntPtr reader, out int channels, out int rate);
    [DllImport(Library, CallingConvention = CallingConvention.Cdecl)] static extern int tf_readaudio(IntPtr reader, float[] samples, int count);

    static void Wave(string path)
    {
        using (var w = new BinaryWriter(File.Create(path)))
        {
            const int count = 44100;
            w.Write(Encoding.ASCII.GetBytes("RIFF")); w.Write(36 + count * 4); w.Write(Encoding.ASCII.GetBytes("WAVEfmt ")); w.Write(16);
            w.Write((short)1); w.Write((short)2); w.Write(44100); w.Write(44100 * 4); w.Write((short)4); w.Write((short)16);
            w.Write(Encoding.ASCII.GetBytes("data")); w.Write(count * 4);
            for (int i = 0; i < count; i++) { short v = (short)(Math.Sin(i * 0.0627) * 16000); w.Write(v); w.Write(v); }
        }
    }

    static int Main()
    {
        Check.Limit(18);
        string path = Path.Combine(Path.GetTempPath(), "mast-fnamf.wav");
        IntPtr reader = IntPtr.Zero;
        Check.Step("library", () =>
        {
            IntPtr none; tf_fopen(path + ".none", out none);
            if (none != IntPtr.Zero) tf_close(none);
        });
        Check.Step("open", () => { Wave(path); tf_fopen(path, out reader); Check.That(reader != IntPtr.Zero, "a reader"); });
        if (reader != IntPtr.Zero)
        {
            Check.Step("streams", () =>
            {
                int channels, rate; tf_audioinfo(reader, out channels, out rate);
                Check.That(tf_hasaudio(reader) != 0 && tf_hasvideo(reader) == 0, "sound and no film");
                Check.That(channels == 2 && rate == 44100, "2 channels at 44100, not " + channels + " at " + rate);
            });
            Check.Step("samples", () =>
            {
                var samples = new float[4096]; int count = tf_readaudio(reader, samples, samples.Length); float most = 0;
                foreach (var s in samples) most = Math.Max(most, Math.Abs(s));
                Check.That(count > 0 && most > 0.3f && most <= 1f, "samples, not " + count + " up to " + most);
            });
            Check.Step("close", () => tf_close(reader));
        }
        File.Delete(path);
        return Check.Done("fnamf");
    }
}
