// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// tests/winrt/system.cpp: the classes that say something about the system. What they say is compared with what the older functions say.
#define _WIN32_WINNT 0x0A00
#include <winsock2.h>
#include "winrt.h"
#include <iphlpapi.h>

struct Size { float w, h; };
struct Color { UINT8 a, r, g, b; };

static void test_settings() {
    P u; OK(make(L"Windows.UI.ViewManagement.UISettings", u)); OBJECT(u, L"Windows.UI.ViewManagement.UISettings");
    P p; OK(p.ask(u, I_UI));
    IS(get<int>(p, 6), 1); Size s = get<Size>(p, 7); IS(s.w, GetSystemMetrics(SM_CXCURSOR)); IS(s.h, GetSystemMetrics(SM_CYCURSOR));
    s = get<Size>(p, 8); IS(s.w, GetSystemMetrics(SM_CXVSCROLL)); IS(s.h, GetSystemMetrics(SM_CYHSCROLL));
    CHECK(get<bool>(p, 12)); CHECK(!get<bool>(p, 13)); IS(get<UINT32>(p, 14), GetCaretBlinkTime()); IS(get<UINT32>(p, 16), GetDoubleClickTime());
    Color c = {}; OK(call(p, 18, 6, &c)); IS(RGB(c.r, c.g, c.b), GetSysColor(COLOR_HIGHLIGHT)); IS(c.a, 255); OK(call(p, 18, 11, &c)); IS(RGB(c.r, c.g, c.b), GetSysColor(COLOR_WINDOW)); IS(call(p, 18, 5000, &c), E_INVALIDARG);
    P two; OK(two.ask(u, I_UI2)); double scale = get<double>(two, 6); CHECK(scale == 1.0);
    P three; OK(three.ask(u, I_UI3)); OK(call(three, 6, 0, &c)); CHECK(c.a == 255 && c.r == 255 && c.g == 255 && c.b == 255); OK(call(three, 6, 1, &c)); CHECK(c.a == 255 && !c.r && !c.g && !c.b);
    OK(call(three, 6, 5, &c)); CHECK(c.a == 255 && c.b > c.r);
    P four; OK(four.ask(u, I_UI4)); CHECK(get<bool>(four, 6));
    Handler h; INT64 token = 0; OK(call(three, 7, &h, &token)); CHECK(token); OK(call(three, 8, token)); IS(h.count, 1);
    P a; OK(make(L"Windows.UI.ViewManagement.AccessibilitySettings", a)); OBJECT(a, L"Windows.UI.ViewManagement.AccessibilitySettings"); P q; OK(q.ask(a, I_ACCESSIBILITY)); CHECK(!get<bool>(q, 6)); words(q, 7);
}
static void test_version() {
    P f, v; OK(factory(L"Windows.System.Profile.AnalyticsInfo", I_ANALYTICS, f)); OK(call(f, 6, v.to())); OBJECT(v, L"Windows.System.Profile.AnalyticsVersionInfo");
    WORDS_ARE(words(v, 6), L"Windows.Desktop"); WORDS_ARE(words(f, 7), L"Desktop");
    UINT64 n = _wcstoui64(words(v, 7).c_str(), NULL, 10); OSVERSIONINFOW o = { sizeof o };
    ((LONG (WINAPI *)(OSVERSIONINFOW *))(void *)GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "RtlGetVersion"))(&o);
    IS(n >> 48, o.dwMajorVersion); IS(n >> 32 & 0xFFFF, o.dwMinorVersion); IS(n >> 16 & 0xFFFF, o.dwBuildNumber);
    DWORD ubr = 0, size = 4; IS(RegGetValueW(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion", L"UBR", RRF_RT_REG_DWORD, NULL, &ubr, &size), 0); IS(n & 0xFFFF, ubr);
    wchar_t name[100] = L""; size = sizeof name; RegGetValueW(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion", L"ProductName", RRF_RT_REG_SZ, NULL, name, &size);
    P two; OK(two.ask(v, I_VERSION2)); printf("  %ls, and %ls in the registry\n", words(two, 6).c_str(), name);
}
static void test_api() {
    P f; OK(factory(L"Windows.Foundation.Metadata.ApiInformation", I_API, f)); bool b = false;
    auto type = [&](const wchar_t *t) { b = false; OK(call(f, 6, (Text)T(t), &b)); return b; };
    CHECK(type(L"Windows.Gaming.Input.Gamepad")); CHECK(type(L"Windows.System.DispatcherQueue")); CHECK(!type(L"Windows.UI.ViewManagement.UIViewSettings")); CHECK(!type(L"Windows.Phone.UI.Input.HardwareButtons")); CHECK(!type(L""));
    // What it says is there can be had, and what isn't can't.
    for (const wchar_t *t : { L"Windows.Foundation.Uri", L"Windows.Media.SystemMediaTransportControls", L"Windows.UI.Notifications.ToastNotificationManager", L"Windows.Storage.Streams.Buffer" }) { P o; IS(type(t), SUCCEEDED(factory(t, FACTORY, o))); }
    auto member = [&](int slot, const wchar_t *t, const wchar_t *m) { b = false; OK(call(f, slot, (Text)T(t), (Text)T(m), &b)); return b; };
    CHECK(member(7, L"Windows.Foundation.Uri", L"CombineUri")); CHECK(!member(7, L"Windows.Security.Credentials.KeyCredentialManager", L"OpenAsync")); CHECK(!member(7, L"No.Type", L"CombineUri"));
    CHECK(member(12, L"Windows.Gaming.Input.Gamepad", L"Vibration")); CHECK(!member(11, L"Windows.Gaming.Input.Gamepad", L"Vibration")); CHECK(member(11, L"Windows.Storage.Streams.Buffer", L"Capacity"));
    b = true; OK(call(f, 8, (Text)T(L"No.Type"), (Text)T(L"M"), 1u, &b)); CHECK(!b);
    b = true; OK(call(f, 14, (Text)T(L"Windows.Foundation.UniversalApiContract"), (UINT16)7, &b)); CHECK(!b); b = true; OK(call(f, 15, (Text)T(L"Windows.Foundation.UniversalApiContract"), (UINT16)7, (UINT16)0, &b)); CHECK(!b);
}
static void test_device() {
    P d, p, q; OK(make(L"Windows.Security.ExchangeActiveSyncProvisioning.EasClientDeviceInformation", d)); OBJECT(d, L"Windows.Security.ExchangeActiveSyncProvisioning.EasClientDeviceInformation");
    OK(p.ask(d, I_DEVICE)); OK(q.ask(d, I_DEVICE2));
    GUID id = get<GUID>(p, 6); CHECK(id != GUID{}); CHECK(id == get<GUID>(p, 6)); WORDS_ARE(words(p, 7), L"WINDOWS");
    wchar_t name[100]; DWORD n = 100; GetComputerNameW(name, &n); WORDS_ARE(words(p, 8), name);
    n = sizeof name; RegGetValueW(HKEY_LOCAL_MACHINE, L"HARDWARE\\DESCRIPTION\\System\\BIOS", L"SystemProductName", RRF_RT_REG_SZ, NULL, name, &n); WORDS_ARE(words(p, 10), name); CHECK(!words(p, 9).empty()); words(p, 11); words(q, 6); words(q, 7);
}
static void test_languages() {
    P f, s, l; OK(factory(L"Windows.Globalization.Language", I_LANGUAGE_NEW, f)); OK(factory(L"Windows.Globalization.Language", I_LANGUAGES, s));
    OK(call(f, 6, (Text)T(L"DE-de"), l.to())); OBJECT(l, L"Windows.Globalization.Language"); WORDS_ARE(words(l, 6), L"de-DE"); WORDS_ARE(words(l, 9), L"Latn"); CHECK(!words(l, 7).empty()); CHECK(words(l, 8).find(L"Deutsch") == 0);
    OK(call(f, 6, (Text)T(L"ja"), l.to())); WORDS_ARE(words(l, 9), L"Jpan"); OK(call(f, 6, (Text)T(L"zh-Hant-TW"), l.to())); WORDS_ARE(words(l, 9), L"Hant"); OK(call(f, 6, (Text)T(L"ar-SA"), l.to())); P d; OK(d.ask(l, I_LANGUAGE2)); IS(get<int>(d, 6), 1);
    OK(call(f, 6, (Text)T(L"en-US"), l.to())); WORDS_ARE(words(l, 9), L"Latn"); WORDS_ARE(words(l, 8), L"English (United States)"); OK(d.ask(l, I_LANGUAGE2)); IS(get<int>(d, 6), 0);
    IS(call(f, 6, (Text)T(L"no language"), l.to()), E_INVALIDARG); CHECK(!l.p);
    OK(call(f, 6, (Text)T(L"en-US-u-ca-buddhist-x-more"), l.to())); P x, tags; OK(x.ask(l, I_SUBTAGS)); OK(call(x, 6, (Text)T(L"u"), tags.to())); IS(get<UINT32>(tags, 7), 2); WORDS_ARE(words(tags, 6, 1u), L"buddhist");
    bool b = false; OK(call(s, 6, (Text)T(L"pt-BR"), &b)); CHECK(b); OK(call(s, 6, (Text)T(L"a_b"), &b)); CHECK(!b);
    wchar_t user[LOCALE_NAME_MAX_LENGTH]; GetUserDefaultLocaleName(user, LOCALE_NAME_MAX_LENGTH); WORDS_ARE(words(s, 7), user);
    P a, v; OK(factory(L"Windows.Globalization.ApplicationLanguages", I_APP_LANGUAGES, a)); OK(call(a, 8, v.to())); OBJECT(v, L"Windows.Foundation.Collections.IVectorView`1<String>");
    ULONG many = 0, size = 0; GetUserPreferredUILanguages(MUI_LANGUAGE_NAME, &many, NULL, &size); std::wstring names(size, 0); GetUserPreferredUILanguages(MUI_LANGUAGE_NAME, &many, &names[0], &size); WORDS_ARE(words(v, 6, 0u), names.c_str());
    OK(call(a, 7, (Text)T(L"fr-FR"))); WORDS_ARE(words(a, 6), L"fr-FR"); OK(call(a, 8, v.to())); WORDS_ARE(words(v, 6, 0u), L"fr-FR"); OK(call(a, 7, (Text)NULL)); WORDS_ARE(words(a, 6), L"");
    P g; OK(factory(L"Windows.System.UserProfile.GlobalizationPreferences", I_PREFERENCES, g));
    for (int slot = 6; slot < 10; slot++) { OK(call(g, slot, v.to())); CHECK(get<UINT32>(v, 7) >= 1); CHECK(!words(v, 6, 0u).empty()); }
    wchar_t w[20]; GetLocaleInfoEx(LOCALE_NAME_USER_DEFAULT, LOCALE_SISO3166CTRYNAME, w, 20); WORDS_ARE(words(g, 10), w); GetLocaleInfoEx(LOCALE_NAME_USER_DEFAULT, LOCALE_SINTLSYMBOL, w, 20); OK(call(g, 8, v.to())); WORDS_ARE(words(v, 6, 0u), w);
    DWORD day = 9; GetLocaleInfoEx(LOCALE_NAME_USER_DEFAULT, LOCALE_IFIRSTDAYOFWEEK | LOCALE_RETURN_NUMBER, (wchar_t *)&day, 2); IS(get<int>(g, 11), (day + 1) % 7);
}
static void test_network() {
    P f, p, l; OK(factory(L"Windows.Networking.Connectivity.NetworkInformation", I_NETWORK, f)); OK(call(f, 7, p.to())); OK(call(f, 6, l.to()));
    DWORD best = 0; bool online = GetBestInterface(0x08080808, &best) == NO_ERROR && best > 1;
    CHECK(online == (p.p != NULL)); IS(get<UINT32>(l, 7), online ? 1 : 0);
    if (p.p) {
        OBJECT(p, L"Windows.Networking.Connectivity.ConnectionProfile"); CHECK(!words(p, 6).empty()); IS(get<int>(p, 7), 3);
        P c, a, n, s, d, names; OK(call(p, 9, c.to())); OBJECT(c, L"Windows.Networking.Connectivity.ConnectionCost"); IS(get<int>(c, 6), 1); CHECK(!get<bool>(c, 7) && !get<bool>(c, 8) && !get<bool>(c, 9));
        OK(call(p, 11, a.to())); OBJECT(a, L"Windows.Networking.Connectivity.NetworkAdapter"); CHECK(get<UINT64>(a, 6) > 0); CHECK(get<UINT32>(a, 8) > 0); CHECK(get<GUID>(a, 10) != GUID{}); OK(call(a, 9, n.to())); OBJECT(n, L"Windows.Networking.Connectivity.NetworkItem");
        OK(call(p, 14, s.to())); OBJECT(s, L"Windows.Networking.Connectivity.NetworkSecuritySettings"); OK(call(p, 10, d.to())); OBJECT(d, L"Windows.Networking.Connectivity.DataPlanStatus"); P none; OK(call(d, 6, none.to())); CHECK(!none.p); OK(call(p, 8, names.to())); IS(get<UINT32>(names, 7), 1);
        P two; OK(two.ask(p, I_PROFILE2)); CHECK(!get<bool>(two, 6)); CHECK(!get<bool>(two, 7));
    }
    OK(call(f, 9, l.to())); UINT32 n = get<UINT32>(l, 7); CHECK(n >= 1); P h; OK(call(l, 6, 0u, h.to())); OBJECT(h, L"Windows.Networking.HostName"); IS(get<int>(h, 10), 0); wchar_t name[100]; DWORD size = 100; GetComputerNameW(name, &size); WORDS_ARE(words(h, 7), name);
    for (UINT32 i = 1; i < n; i++) { OK(call(l, 6, i, h.to())); int kind = get<int>(h, 10); CHECK(kind == 1 || kind == 2); P ip, x; OK(call(h, 6, ip.to())); CHECK(ip.p); if (!ip.p) continue; OBJECT(ip, L"Windows.Networking.Connectivity.IPInformation"); OK(call(ip, 7, x.to())); P r; OK(r.ask(x, REF_UINT8)); UINT8 bits = get<UINT8>(r, 6); CHECK(bits >= 1 && bits <= (kind == 1 ? 32 : 128)); P w; OK(call(ip, 6, w.to())); CHECK(w.p); }
    Handler e; INT64 token = 0; OK(call(f, 12, &e, &token)); CHECK(token); OK(call(f, 13, token)); IS(e.count, 1);
    P m, s; OK(factory(L"Windows.Networking.HostName", I_HOST_NEW, m)); OK(factory(L"Windows.Networking.HostName", I_HOSTS, s)); OK(call(m, 6, (Text)T(L"[::1]"), h.to())); IS(get<int>(h, 10), 2); WORDS_ARE(words(h, 8), L"::1");
    OK(call(m, 6, (Text)T(L"A.Example.com"), h.to())); WORDS_ARE(words(h, 9), L"a.example.com"); P o; OK(call(m, 6, (Text)T(L"a.example.COM"), o.to())); bool same = false; OK(call(h, 11, o.p, &same)); CHECK(same); P q; CHECK(!FAILED(call(h, 6, q.to()))); CHECK(!q.p);
    P z; OK(z.ask(h, I_STRINGABLE)); WORDS_ARE(words(z, 6), L"A.Example.com");
    int c = 9; OK(call(s, 6, (Text)T(L"a.com"), (Text)T(L"A.com"), &c)); IS(c, 0); OK(call(s, 6, (Text)T(L"z.a.com"), (Text)T(L"a.b.com"), &c)); CHECK(c < 0); IS(call(m, 6, (Text)NULL, h.to()), E_INVALIDARG);
}
// The outcome of an operation that has ended.
template <class V> static V outcome(void *o, const wchar_t *name) {
    OBJECT(o, name); P i; OK(i.ask(o, I_ASYNC_INFO)); IS(get<int>(i, 7), 1); IS(get<int>(i, 8), 0);
    int status = 9; Handler &h = kept_handler([&](void *a, void *b) { CHECK(a == o); status = (int)(INT_PTR)b; }); OK(call(o, 6, &h)); IS(h.calls, 1); IS(status, 1); CHECK(FAILED(call(o, 6, &h)));
    V v = {}; OK(call(o, 8, &v)); OK(call(i, 10)); return v;
}
static void test_absent() {
    P k, u, c, o; OK(factory(L"Windows.Security.Credentials.KeyCredentialManager", I_KEYS, k)); OK(call(k, 6, o.to())); CHECK(!outcome<bool>(o, L"Windows.Foundation.IAsyncOperation`1<Boolean>")); P t; OK(t.ask(o, ASYNC_BOOL));
    OK(factory(L"Windows.Security.Credentials.UI.UserConsentVerifier", I_CONSENT, u)); OK(call(u, 6, o.to())); IS(outcome<int>(o, L"Windows.Foundation.IAsyncOperation`1<Windows.Security.Credentials.UI.UserConsentVerifierAvailability>"), 1); OK(t.ask(o, ASYNC_AVAILABILITY));
    OK(factory(L"Windows.Graphics.Capture.GraphicsCaptureSession", I_CAPTURE, c)); CHECK(!get<bool>(c, 6));
}

static const Test tests[] = { { "settings", test_settings }, { "version", test_version }, { "api", test_api }, { "device", test_device }, { "languages", test_languages }, { "network", test_network }, { "absent", test_absent } };
MAIN_RT(tests)
