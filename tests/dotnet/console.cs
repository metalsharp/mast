// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// The class library without a window: generics, tasks, exceptions, threads, files, the registry, processes, P/Invoke.

using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Globalization;
using System.IO;
using System.IO.Compression;
using System.Linq;
using System.Net;
using System.Net.Sockets;
using System.Runtime.InteropServices;
using System.Security.Cryptography;
using System.Text;
using System.Text.RegularExpressions;
using System.Threading;
using System.Threading.Tasks;
using System.Xml.Linq;
using Microsoft.Win32;

static class Program
{
    [DllImport("kernel32.dll", SetLastError = true, CharSet = CharSet.Unicode)]
    static extern IntPtr GetModuleHandleW(string name);
    [DllImport("kernel32.dll")]
    static extern uint GetCurrentProcessId();
    [DllImport("user32.dll", CharSet = CharSet.Unicode)]
    static extern uint RegisterWindowMessageW(string name);
    [DllImport("kernel32.dll", CharSet = CharSet.Unicode)]
    static extern int GetTempPathW(int size, StringBuilder text);
    [DllImport("kernel32.dll")]
    static extern bool EnumSystemLocalesW(EnumLocale each, uint flags);
    [UnmanagedFunctionPointer(CallingConvention.Winapi, CharSet = CharSet.Unicode)]
    delegate bool EnumLocale([MarshalAs(UnmanagedType.LPWStr)] string locale);

    struct Pair<A, B> { public A First; public B Second; }

    static T Largest<T>(IEnumerable<T> items) where T : IComparable<T>
    {
        var best = items.First();
        foreach (var item in items) if (item.CompareTo(best) > 0) best = item;
        return best;
    }

    static async Task<int> Later(int value)
    {
        await Task.Delay(20);
        return value;
    }

    static async Task<int> Sum()
    {
        int sum = 0;
        for (int i = 1; i <= 4; i++) sum += await Later(i).ConfigureAwait(false);
        return sum;
    }

    static int Deep(int depth)
    {
        try { return depth == 0 ? throw new InvalidOperationException("bottom") : Deep(depth - 1); }
        finally { unwound++; }
    }
    static int unwound;

    static int Main()
    {
        Check.Limit(18);
        Check.Step("version", () => Console.WriteLine("   " + Environment.Version + ", " + Environment.OSVersion + ", 64-bit " + Environment.Is64BitProcess));
        Check.Step("generics", () =>
        {
            Check.That(Largest(new[] { 3, 9, 4 }) == 9, "9");
            Check.That(Largest(new List<string> { "a", "c", "b" }) == "c", "c");
            var pairs = Enumerable.Range(0, 1000).Select(i => new Pair<int, double> { First = i, Second = i * 0.5 }).ToDictionary(p => p.First);
            Check.That(pairs[500].Second == 250.0, "250");
        });
        Check.Step("tasks", () =>
        {
            Check.That(Sum().Result == 10, "10");
            Check.That(Task.WhenAll(Enumerable.Range(0, 20).Select(i => Task.Run(() => i))).Result.Sum() == 190, "190");
            long total = 0;
            Parallel.For(0, 1000, i => Interlocked.Add(ref total, i));
            Check.That(total == 499500, "499500");
        });
        Check.Step("exceptions", () =>
        {
            try { Deep(50); Check.That(false, "an exception"); }
            catch (InvalidOperationException e) when (e.Message == "bottom") { }
            Check.That(unwound == 51, "51 frames unwound, not " + unwound);
            string none = Environment.GetEnvironmentVariable("NOT_SET_ANYWHERE");
            try { none.Trim(); Check.That(false, "an exception"); } catch (NullReferenceException) { }
            int zero = unwound - 51;
            try { zero = 1 / zero; Check.That(false, "an exception"); } catch (DivideByZeroException) { }
        });
        Check.Step("threads", () =>
        {
            int count = 0; var gate = new object(); var ready = new ManualResetEventSlim();
            var threads = Enumerable.Range(0, 8).Select(_ => new Thread(() =>
            {
                ready.Wait();
                for (int i = 0; i < 10000; i++) lock (gate) count++;
            })).ToArray();
            foreach (var t in threads) t.Start();
            ready.Set();
            foreach (var t in threads) Check.That(t.Join(5000), "a thread that ends");
            Check.That(count == 80000, "80000, not " + count);
            using (var timer = new Timer(_ => Interlocked.Increment(ref count), null, 10, 10)) Thread.Sleep(200);
            Check.That(count > 80002, "a timer that fires");
        });
        Check.Step("garbage", () =>
        {
            var kept = new List<byte[]>();
            for (int i = 0; i < 20000; i++) { var b = new byte[4096]; if (i % 100 == 0) kept.Add(b); }
            GC.Collect(); GC.WaitForPendingFinalizers();
            Check.That(GC.CollectionCount(0) > 0 && kept.Count == 200, "collections");
        });
        string folder = Path.Combine(Path.GetTempPath(), "mast-dotnet-" + GetCurrentProcessId());
        Check.Step("files", () =>
        {
            Directory.CreateDirectory(folder);
            string file = Path.Combine(folder, "text \u00e9.txt");
            File.WriteAllText(file, "one\r\ntwo\r\n", Encoding.UTF8);
            File.AppendAllText(file, "three");
            Check.That(File.ReadAllLines(file).Length == 3, "3 lines");
            File.Copy(file, file + ".copy");
            Check.That(Directory.GetFiles(folder).Length == 2, "2 files");
            Check.That(new FileInfo(file).Length == 18, "18 bytes, not " + new FileInfo(file).Length);
            using (var zip = new GZipStream(File.Create(file + ".gz"), CompressionMode.Compress)) zip.Write(new byte[10000], 0, 10000);
            using (var zip = new GZipStream(File.OpenRead(file + ".gz"), CompressionMode.Decompress))
            using (var all = new MemoryStream()) { zip.CopyTo(all); Check.That(all.Length == 10000, "10000 bytes"); }
            try { File.OpenRead(Path.Combine(folder, "none")); Check.That(false, "an exception"); } catch (FileNotFoundException) { }
            Directory.Delete(folder, true);
            Check.That(!Directory.Exists(folder), "the folder gone");
        });
        Check.Step("registry", () =>
        {
            const string path = @"Software\Mast Test\DotNet";
            using (var key = Registry.CurrentUser.CreateSubKey(path))
            {
                key.SetValue("text", "value"); key.SetValue("number", 42);
                key.SetValue("list", new[] { "a", "b" }); key.SetValue("bytes", new byte[] { 1, 2, 3 });
            }
            using (var key = Registry.CurrentUser.OpenSubKey(path))
            {
                Check.That((string)key.GetValue("text") == "value" && (int)key.GetValue("number") == 42, "both values");
                Check.That(((string[])key.GetValue("list")).Length == 2 && ((byte[])key.GetValue("bytes"))[2] == 3, "a list and bytes");
                Check.That(key.GetValueNames().Length == 4, "4 names");
            }
            Registry.CurrentUser.DeleteSubKeyTree(@"Software\Mast Test");
            Check.That(Registry.CurrentUser.OpenSubKey(path) == null, "the key gone");
        });
        Check.Step("pinvoke", () =>
        {
            Check.That(GetModuleHandleW("kernel32.dll") != IntPtr.Zero, "a module");
            Check.That(GetModuleHandleW("not-there.dll") == IntPtr.Zero && Marshal.GetLastWin32Error() == 126, "error 126, not " + Marshal.GetLastWin32Error());
            Check.That(RegisterWindowMessageW("Mast.DotNet") >= 0xC000, "a message");
            var text = new StringBuilder(300);
            Check.That(GetTempPathW(300, text) == text.Length, "the temporary folder");
            int locales = 0;
            EnumSystemLocalesW(_ => { locales++; return true; }, 1);
            Check.That(locales > 0, "a call back for every locale");
        });
        Check.Step("text", () =>
        {
            Check.That(1234.5.ToString("N2", new CultureInfo("de-DE")) == "1.234,50", "German numbers");
            Check.That(Regex.Replace("a1b22", @"\d+", m => "<" + m.Value + ">") == "a<1>b<22>", "a regular expression");
            Check.That(XDocument.Parse("<a><b c='1'/></a>").Descendants("b").Single().Attribute("c").Value == "1", "XML");
            Check.That(Encoding.GetEncoding(1252).GetBytes("\u20ac")[0] == 0x80, "code page 1252");
            Check.That(string.Compare("apple", "Banana", StringComparison.CurrentCultureIgnoreCase) < 0, "words in order");
        });
        Check.Step("hashes", () =>
        {
            var hash = SHA256.Create().ComputeHash(Encoding.ASCII.GetBytes("abc"));
            Check.That(hash[0] == 0xba && hash[31] == 0xad, "the SHA-256 of abc");
            var random = new byte[16]; using (var source = RandomNumberGenerator.Create()) source.GetBytes(random);
            Check.That(random.Any(b => b != 0), "random bytes");
        });
        Check.Step("sockets", () =>
        {
            var listener = new TcpListener(IPAddress.Loopback, 0); listener.Start();
            var server = Task.Run(() => { using (var c = listener.AcceptTcpClient()) { var b = new byte[4]; c.GetStream().Read(b, 0, 4); c.GetStream().Write(b, 0, 4); } });
            using (var client = new TcpClient())
            {
                client.Connect(IPAddress.Loopback, ((IPEndPoint)listener.LocalEndpoint).Port);
                client.GetStream().Write(new byte[] { 1, 2, 3, 4 }, 0, 4);
                var back = new byte[4]; Check.That(client.GetStream().Read(back, 0, 4) == 4 && back[3] == 4, "4 bytes back");
            }
            Check.That(server.Wait(5000), "a server that ends"); listener.Stop();
        });
        Check.Step("clock", () =>
        {
            var watch = Stopwatch.StartNew(); Thread.Sleep(50);
            Check.That(watch.ElapsedMilliseconds >= 45 && watch.ElapsedMilliseconds < 1000, "about 50 ms, not " + watch.ElapsedMilliseconds);
            Check.That(DateTime.UtcNow.Year >= 2026 && TimeZoneInfo.Local.Id.Length > 0, "a date and a time zone");
        });
        return Check.Done("console");
    }
}
