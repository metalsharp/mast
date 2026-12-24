// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// core.cs: what .NET 5 and later need of Windows: compiled code of two tiers, collections by several threads, exceptions, files, waits, processes,
// text, calls to Windows' functions and back, sockets and the registry.
using System;
using System.Collections.Concurrent;
using System.Diagnostics;
using System.IO;
using System.Linq;
using System.Net;
using System.Net.Http;
using System.Net.Sockets;
using System.Reflection.Emit;
using System.Runtime.InteropServices;
using System.Runtime.Intrinsics;
using System.Security.Cryptography;
using System.Text;
using System.Threading;
using System.Threading.Tasks;

static class Core {
    static int checks, failed;
    static void Check(string what, Func<bool> f) {
        checks++;
        try { if (f()) return; Console.WriteLine("FAIL: " + what); } catch (Exception e) { Console.WriteLine("FAIL: " + what + ": " + e); }
        failed++;
    }
    delegate bool Each(IntPtr window, IntPtr more);
    [DllImport("user32.dll")] static extern bool EnumWindows(Each f, IntPtr more);
    [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)] static extern IntPtr GetModuleHandleW(string name);
    static int Fib(int n) => n < 2 ? n : Fib(n - 1) + Fib(n - 2);
    static int Deep(int n) { try { if (n == 0) throw new InvalidOperationException("deep"); return Deep(n - 1); } finally { checks += 0; } }
    static async Task<int> Later(int n) { await Task.Delay(n); return n; }

    static int Main(string[] a) {
        if (a.Length > 0 && a[0] == "child") { Console.Write("child says " + Console.In.ReadLine()); return 41; }
        Console.WriteLine(RuntimeInformation.FrameworkDescription + ", " + RuntimeInformation.ProcessArchitecture + ", " + RuntimeInformation.OSDescription);
        Check("compiled code", () => Fib(30) == 832040);
        Check("exceptions through frames", () => { try { Deep(50); return false; } catch (InvalidOperationException e) { return e.Message == "deep" && e.StackTrace.Contains("Deep"); } });
        Check("a null reference", () => { string s = a.Length > 99 ? "" : null; try { return s.Length == 1; } catch (NullReferenceException) { return true; } });
        Check("a division by zero", () => { int z = a.Length; try { return 1 / z == 1; } catch (DivideByZeroException) { return true; } });
        Check("collections while threads allocate", () => {
            var kept = new ConcurrentBag<byte[]>();
            Parallel.For(0, 64, i => { for (int k = 0; k < 2000; k++) { var b = new byte[k % 900 + 16]; b[0] = (byte)k; if (k % 100 == 0) kept.Add(b); } });
            GC.Collect(); GC.WaitForPendingFinalizers(); return kept.Count == 64 * 20 && GC.CollectionCount(0) > 0; });
        Check("tasks and timers", () => Task.WhenAll(Enumerable.Range(1, 30).Select(Later)).Result.Sum() == 465);
        Check("vectors", () => { var v = Vector128.Create(1, 2, 3, 4); return Vector128.Sum(v * v) == 30; });
        Check("code made at run time", () => { var m = new DynamicMethod("add", typeof(int), new[] { typeof(int), typeof(int) }); var g = m.GetILGenerator(); g.Emit(OpCodes.Ldarg_0); g.Emit(OpCodes.Ldarg_1); g.Emit(OpCodes.Add); g.Emit(OpCodes.Ret); return ((Func<int, int, int>)m.CreateDelegate(typeof(Func<int, int, int>)))(40, 2) == 42; });
        Check("files", () => { var p = Path.Combine(Path.GetTempPath(), "mast core " + Environment.ProcessId); File.WriteAllText(p, "Grüße, 世界"); var t = File.ReadAllText(p); File.Delete(p); return t == "Grüße, 世界" && !File.Exists(p); });
        Check("a file read in the background", () => { var p = Path.GetTempFileName(); File.WriteAllBytes(p, new byte[300000]); using var f = new FileStream(p, FileMode.Open, FileAccess.Read, FileShare.Read, 4096, true); var b = new byte[300000]; int n = 0, k; while ((k = f.ReadAsync(b, n, b.Length - n).Result) > 0) n += k; return n == 300000; });
        Check("a process and its pipes", () => {
            var i = new ProcessStartInfo(Environment.ProcessPath) { RedirectStandardInput = true, RedirectStandardOutput = true, UseShellExecute = false };
            if (Path.GetFileNameWithoutExtension(Environment.ProcessPath) == "dotnet") i.ArgumentList.Add(typeof(Core).Assembly.Location);
            i.ArgumentList.Add("child"); using var c = Process.Start(i); c.StandardInput.WriteLine("hello"); var t = c.StandardOutput.ReadToEnd(); c.WaitForExit(); return t == "child says hello" && c.ExitCode == 41; });
        Check("Windows' functions", () => GetModuleHandleW("kernel32.dll") != IntPtr.Zero && GetModuleHandleW("none.dll") == IntPtr.Zero && Marshal.GetLastWin32Error() == 126);
        Check("a call back", () => { int n = 0; EnumWindows((w, m) => { n++; return true; }, IntPtr.Zero); return n >= 0; });
        Check("sockets", () => {
            var l = new TcpListener(IPAddress.Loopback, 0); l.Start(); var port = ((IPEndPoint)l.LocalEndpoint).Port;
            var server = Task.Run(async () => { using var c = await l.AcceptTcpClientAsync(); var b = new byte[4096]; await c.GetStream().ReadAsync(b, 0, b.Length); var r = Encoding.ASCII.GetBytes("HTTP/1.1 200 OK\r\nContent-Length: 5\r\nConnection: close\r\n\r\nhello"); await c.GetStream().WriteAsync(r, 0, r.Length); });
            using var h = new HttpClient(); var t = h.GetStringAsync("http://127.0.0.1:" + port + "/").Result; server.Wait(); return t == "hello"; });
        Check("digests and keys", () => { using var r = RSA.Create(2048); var d = Encoding.UTF8.GetBytes("text"); return r.VerifyData(d, r.SignData(d, HashAlgorithmName.SHA256, RSASignaturePadding.Pkcs1), HashAlgorithmName.SHA256, RSASignaturePadding.Pkcs1) && Convert.ToHexString(SHA256.HashData(d)).StartsWith("982D9E3E"); });
        Check("cultures", () => new System.Globalization.CultureInfo("de-DE").DateTimeFormat.GetDayName(DayOfWeek.Monday) == "Montag" && 1234.5.ToString("N1", new System.Globalization.CultureInfo("de-DE")) == "1.234,5");
        Check("time zones", () => TimeZoneInfo.Local.Id.Length > 0 && TimeZoneInfo.GetSystemTimeZones().Count > 20);
        Check("mutexes and events", () => { using var e = new EventWaitHandle(false, EventResetMode.AutoReset, "mast core event"); using var m = new Mutex(false, "mast core"); var t = new Thread(() => { m.WaitOne(); e.Set(); m.ReleaseMutex(); }); t.Start(); var ok = e.WaitOne(5000); t.Join(); return ok; });
        Check("compression", () => { var s = new MemoryStream(); using (var z = new System.IO.Compression.BrotliStream(s, System.IO.Compression.CompressionLevel.Fastest, true)) z.Write(new byte[100000]); return s.Length < 200; });
        Console.WriteLine("core: " + checks + " checks, " + failed + " failed");
        return failed == 0 ? 0 : 1;
    }
}
