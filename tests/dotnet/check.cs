// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// What every sample shares: steps with a name, each of which prints "ok NAME" or "not ok NAME: why", and a watchdog.

using System;
using System.Diagnostics;
using System.Threading;

static class Check
{
    static int failed;

    /// Ends the program after so many seconds, whatever it does by then.
    public static void Limit(int seconds)
    {
        var dog = new Thread(() =>
        {
            Thread.Sleep(seconds * 1000);
            Console.WriteLine("not ok finished: still running after " + seconds + " s");
            Console.Out.Flush();
            Process.GetCurrentProcess().Kill();
        });
        dog.IsBackground = true;
        dog.Start();
    }

    public static void Step(string name, Action action)
    {
        try { action(); Console.WriteLine("ok " + name); }
        catch (Exception e) { Fail(name, e.ToString()); }
        Console.Out.Flush();
    }

    public static void Fail(string name, string why)
    {
        Interlocked.Increment(ref failed);
        Console.WriteLine("not ok " + name + ": " + why);
        Console.Out.Flush();
    }

    public static void That(bool holds, string what)
    {
        if (!holds) throw new Exception("expected: " + what);
    }

    public static int Done(string name)
    {
        Console.WriteLine(failed == 0 ? "ok " + name : "not ok " + name + ": " + failed + " steps failed");
        Console.WriteLine("bits " + IntPtr.Size * 8);
        Console.Out.Flush();
        return failed == 0 ? 0 : 1;
    }
}
