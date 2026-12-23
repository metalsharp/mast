// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// proxies.cs: COM interfaces of objects that live in another application domain, called through their vtables as a native
// program calls them (third_party/wine-mono/patches/0006).

using System;
using System.Runtime.InteropServices;
using System.Runtime.Remoting;

[ComVisible(true), Guid("7A1E5B0C-1C0B-4A55-9B53-0C1B2F0A9D11"), InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
public interface IWhere
{
    int Add(int a, int b);
    [return: MarshalAs(UnmanagedType.BStr)] string Domain();
    void Throw();
}

public class Far : MarshalByRefObject, IWhere
{
    public int Add(int a, int b) { return a + b; }
    public string Domain() { return AppDomain.CurrentDomain.FriendlyName; }
    public void Throw() { throw new InvalidOperationException("far"); }
}

static class Program
{
    [UnmanagedFunctionPointer(CallingConvention.StdCall)] delegate int Add(IntPtr self, int a, int b, out int sum);
    [UnmanagedFunctionPointer(CallingConvention.StdCall)] delegate int Text(IntPtr self, out IntPtr text);
    [UnmanagedFunctionPointer(CallingConvention.StdCall)] delegate int Nothing(IntPtr self);
    [UnmanagedFunctionPointer(CallingConvention.StdCall)] delegate int Load(IntPtr self, IntPtr name, out IntPtr assembly);

    static T Method<T>(IntPtr self, int slot)
    {
        return Marshal.GetDelegateForFunctionPointer<T>(Marshal.ReadIntPtr(Marshal.ReadIntPtr(self), slot * IntPtr.Size));
    }

    static string Say(IntPtr self, int slot)
    {
        IntPtr text;
        Marshal.ThrowExceptionForHR(Method<Text>(self, slot)(self, out text));
        try { return Marshal.PtrToStringBSTR(text); } finally { Marshal.FreeBSTR(text); }
    }

    static IntPtr Query(IntPtr self, Type type)
    {
        Guid id = type.GUID; IntPtr to;
        Marshal.ThrowExceptionForHR(Marshal.QueryInterface(self, ref id, out to));
        return to;
    }

    static int Main()
    {
        string here = AppDomain.CurrentDomain.FriendlyName;
        AppDomain domain = AppDomain.CreateDomain("far");
        var far = (Far)domain.CreateInstanceAndUnwrap(typeof(Far).Assembly.FullName, "Far");
        IntPtr where = IntPtr.Zero, other = IntPtr.Zero;
        Check.Step("object", () =>
        {
            Check.That(RemotingServices.IsTransparentProxy(far), "a proxy");
            where = Query(Marshal.GetIUnknownForObject(far), typeof(IWhere));
            int sum;
            Check.That(Method<Add>(where, 3)(where, 2, 3, out sum) == 0 && sum == 5, "2 + 3 = 5");
            Check.That(Say(where, 4) == "far", "a call in the other domain");
            Check.That(Method<Nothing>(where, 5)(where) == new InvalidOperationException().HResult, "the exception's HRESULT");
            Check.That(AppDomain.CurrentDomain.FriendlyName == here, "back in this domain");
            Check.That(ReferenceEquals(Marshal.GetObjectForIUnknown(where), far), "the same object back");
        });
        Check.Step("unknown interface", () =>
        {
            Guid id = new Guid("7A1E5B0C-1C0B-4A55-9B53-0C1B2F0A9D12"); IntPtr to;
            Check.That(Marshal.QueryInterface(where, ref id, out to) == unchecked((int)0x80004002), "E_NOINTERFACE");
        });
        Check.Step("domain", () =>
        {
            other = Query(Marshal.GetIUnknownForObject(domain), typeof(_AppDomain));
            Query(Marshal.GetComInterfaceForObject(domain, typeof(_AppDomain)), typeof(_AppDomain));
            Check.That(Say(other, 7).Contains("far"), "ToString of the other domain");
            IntPtr name = Marshal.StringToBSTR("nothing, Version=1.0.0.0"), assembly;
            Check.That(Method<Load>(other, 44)(other, name, out assembly) == unchecked((int)0x80070002), "Load_2 of no assembly");
            Marshal.FreeBSTR(name);
        });
        Check.Step("unloaded", () =>
        {
            AppDomain.Unload(domain);
            int gone = new AppDomainUnloadedException().HResult, sum; IntPtr text;
            Check.That(Method<Text>(other, 7)(other, out text) == gone, "the domain is gone");
            Check.That(Method<Add>(where, 3)(where, 2, 3, out sum) == gone, "the object is gone");
        });
        return Check.Done("proxies");
    }
}
