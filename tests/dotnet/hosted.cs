// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// tests/dotnet/hosted.cs: what tests/dotnet/host.c calls.

using System;
using System.Runtime.InteropServices;

[assembly: ComVisible(true)]

namespace Mast {
    public static class Hosted {
        public static int Length(string s) { return s.Length; }
        public static int Throw(string s) { throw new ArgumentException("on purpose"); }
        public static int Main() { return 0; }
    }

    [ComVisible(true), Guid("6E1D3C2F-8F1B-4C8C-AB62-4C207D3E5F90"), InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
    public interface IGreeter {
        int Add(int a, int b);
        [return: MarshalAs(UnmanagedType.BStr)] string Greet([MarshalAs(UnmanagedType.BStr)] string who);
    }

    [ComVisible(true), Guid("5D0C2B1E-7E0A-4B7B-9A51-3B1F6C2D4E8F"), ClassInterface(ClassInterfaceType.None)]
    public class Greeter : IGreeter {
        public int Add(int a, int b) { return a + b; }
        public string Greet(string who) { return "Hello, " + who; }
    }
}
