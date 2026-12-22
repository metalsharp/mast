// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// The firewall's COM interface, as installers use it: INetFwPolicy2 with its rules, and INetFwMgr with its programs. What it prints
// is the same for 32-bit and 64-bit programs, see firewall.txt.
#define _WIN32_WINNT 0x0A00
#define COBJMACROS
#define INITGUID
#include <windows.h>
#include <oleauto.h>
#include <netfw.h>

void *memset(void *to, int value, size_t n) { volatile char *p = to; while (n--) *p++ = (char)value; return to; }
int memcmp(const void *a, const void *b, size_t n) { const volatile unsigned char *p = a, *q = b; for (; n--; p++, q++) if (*p != *q) return *p - *q; return 0; }

static HANDLE out;
static void say(const char *format, ...) {
    char text[600];
    DWORD did;
    va_list list;
    va_start(list, format);
    int n = wvsprintfA(text, format, list);
    va_end(list);
    WriteFile(out, text, n, &did, NULL);
}
// A text of the firewall's, which is freed.
static void text(const char *what, HRESULT r, BSTR b) { say("%s: %08lx %ls\n", what, r, b ? b : L"(none)"); SysFreeString(b); }

static void rules(void) {
    INetFwPolicy2 *policy = NULL;
    INetFwRules *list = NULL, *again = NULL;
    INetFwRule *rule = NULL, *found = NULL;
    INetFwRule2 *second = NULL;
    IDispatch *dispatch = NULL;
    IStream *stream = NULL;
    IUnknown *each = NULL;
    BSTR b = NULL, name = SysAllocString(L"Mast test"), lower = SysAllocString(L"mast TEST"), other = SysAllocString(L"Nothing"), port = SysAllocString(L"27015-27030");
    LONG n = -1;
    VARIANT_BOOL on = 7;
    NET_FW_ACTION action = 7;
    NET_FW_RULE_DIRECTION way = 7;
    VARIANT v;
    HRESULT r = CoCreateInstance(&CLSID_NetFwPolicy2, NULL, CLSCTX_INPROC_SERVER, &IID_INetFwPolicy2, (void **)&policy);
    say("policy: %08lx %d\n", r, policy != NULL);
    if (!policy) return;
    r = INetFwPolicy2_get_CurrentProfileTypes(policy, &n);
    say("profiles: %08lx %ld\n", r, n);
    r = INetFwPolicy2_get_FirewallEnabled(policy, NET_FW_PROFILE2_PRIVATE, &on);
    say("on: %08lx %d\n", r, on);
    r = INetFwPolicy2_get_DefaultInboundAction(policy, NET_FW_PROFILE2_PUBLIC, &action);
    say("inbound: %08lx %d\n", r, action);
    VariantInit(&v);
    r = INetFwPolicy2_put_ExcludedInterfaces(policy, NET_FW_PROFILE2_PUBLIC, v);
    say("excluded: %08lx\n", r);
    r = INetFwPolicy2_QueryInterface(policy, &IID_IDispatch, (void **)&dispatch);
    say("dispatch: %08lx %d\n", r, (void *)dispatch == (void *)policy);
    if (dispatch) IDispatch_Release(dispatch);
    r = INetFwPolicy2_QueryInterface(policy, &IID_IStream, (void **)&stream);
    say("stream: %08lx %d\n", r, stream != NULL);
    r = INetFwPolicy2_get_Rules(policy, &list);
    say("rules: %08lx\n", r);
    INetFwRules_get_Count(list, &n);
    say("count: %ld\n", n);

    r = CoCreateInstance(&CLSID_NetFwRule, NULL, CLSCTX_INPROC_SERVER, &IID_INetFwRule, (void **)&rule);
    say("rule: %08lx\n", r);
    r = INetFwRule_get_Name(rule, &b); text("no name", r, b);
    r = INetFwRule_get_LocalAddresses(rule, &b); text("addresses", r, b);
    r = INetFwRule_get_InterfaceTypes(rule, &b); text("interface types", r, b);
    INetFwRule_get_Protocol(rule, &n); INetFwRule_get_Direction(rule, &way); INetFwRule_get_Action(rule, &action); INetFwRule_get_Enabled(rule, &on);
    say("protocol %ld, direction %d, action %d, enabled %d\n", n, way, action, on);
    r = INetFwRule_put_Name(rule, name); say("name: %08lx\n", r);
    r = INetFwRule_put_Protocol(rule, NET_FW_IP_PROTOCOL_UDP); say("protocol: %08lx\n", r);
    r = INetFwRule_put_LocalPorts(rule, port); say("ports: %08lx\n", r);
    r = INetFwRule_put_Interfaces(rule, v); say("interfaces: %08lx\n", r);
    r = INetFwRule_put_Direction(rule, 9); say("bad direction: %08lx\n", r);
    r = INetFwRule_put_Direction(rule, NET_FW_RULE_DIR_OUT); say("direction: %08lx\n", r);
    r = INetFwRule_put_Action(rule, NET_FW_ACTION_BLOCK); say("action: %08lx\n", r);
    r = INetFwRule_put_Enabled(rule, VARIANT_TRUE); say("enabled: %08lx\n", r);
    r = INetFwRule_put_Profiles(rule, NET_FW_PROFILE2_PRIVATE | NET_FW_PROFILE2_PUBLIC); say("profiles: %08lx\n", r);
    r = INetFwRule_QueryInterface(rule, &IID_INetFwRule2, (void **)&second); say("second: %08lx\n", r);
    if (second) {
        INetFwRule2_put_EdgeTraversalOptions(second, 3);
        INetFwRule2_get_EdgeTraversalOptions(second, &n);
        say("edge: %ld\n", n);
        INetFwRule2_Release(second);
    }
    r = INetFwRules_Add(list, rule); say("add: %08lx\n", r);
    INetFwRule_Release(rule);
    INetFwRules_Release(list);

    // The rule is there for another list too.
    INetFwPolicy2_get_Rules(policy, &again);
    INetFwRules_get_Count(again, &n);
    say("count: %ld\n", n);
    r = INetFwRules_Item(again, other, &found); say("other: %08lx %d\n", r, found != NULL);
    r = INetFwRules_Item(again, lower, &found); say("item: %08lx %d\n", r, found != NULL);
    if (found) {
        r = INetFwRule_get_Name(found, &b); text("its name", r, b);
        r = INetFwRule_get_LocalPorts(found, &b); text("its ports", r, b);
        INetFwRule_get_Protocol(found, &n); INetFwRule_get_Direction(found, &way); INetFwRule_get_Action(found, &action); INetFwRule_get_Enabled(found, &on);
        say("protocol %ld, direction %d, action %d, enabled %d\n", n, way, action, on);
        INetFwRule_get_Profiles(found, &n);
        say("profiles %ld\n", n);
        INetFwRule_Release(found);
    }
    r = INetFwRules_get__NewEnum(again, &each); say("enumerator: %08lx %d\n", r, each != NULL);
    r = INetFwRules_Remove(again, other); say("remove other: %08lx\n", r);
    r = INetFwRules_Remove(again, name); INetFwRules_get_Count(again, &n); say("remove: %08lx, count %ld\n", r, n);
    INetFwRules_Release(again);
    say("last: %lu\n", INetFwPolicy2_Release(policy));
    SysFreeString(name); SysFreeString(lower); SysFreeString(other); SysFreeString(port);
}
static void programs(void) {
    INetFwMgr *manager = NULL;
    INetFwPolicy *policy = NULL;
    INetFwProfile *profile = NULL;
    INetFwAuthorizedApplications *list = NULL;
    INetFwAuthorizedApplication *app = NULL, *found = NULL;
    BSTR path = SysAllocString(L"C:\\Games\\game.exe"), upper = SysAllocString(L"c:\\games\\GAME.EXE"), name = SysAllocString(L"Game"), b = NULL;
    VARIANT_BOOL on = 7;
    VARIANT allowed, restricted;
    LONG n = -1;
    HRESULT r = CoCreateInstance(&CLSID_NetFwMgr, NULL, CLSCTX_INPROC_SERVER, &IID_INetFwMgr, (void **)&manager);
    say("manager: %08lx\n", r);
    if (!manager) return;
    r = INetFwMgr_get_LocalPolicy(manager, &policy); say("policy: %08lx\n", r);
    r = INetFwPolicy_get_CurrentProfile(policy, &profile); say("profile: %08lx\n", r);
    r = INetFwProfile_get_FirewallEnabled(profile, &on); say("on: %08lx %d\n", r, on);
    r = INetFwProfile_get_ExceptionsNotAllowed(profile, &on); say("no exceptions: %08lx %d\n", r, on);
    r = INetFwProfile_get_AuthorizedApplications(profile, &list); say("programs: %08lx\n", r);
    r = CoCreateInstance(&CLSID_NetFwAuthorizedApplication, NULL, CLSCTX_INPROC_SERVER, &IID_INetFwAuthorizedApplication, (void **)&app);
    say("program: %08lx\n", r);
    INetFwAuthorizedApplication_put_ProcessImageFileName(app, path);
    INetFwAuthorizedApplication_put_Name(app, name);
    // Twice the same program is one.
    r = INetFwAuthorizedApplications_Add(list, app); say("add: %08lx\n", r);
    r = INetFwAuthorizedApplications_Add(list, app); say("add: %08lx\n", r);
    INetFwAuthorizedApplications_get_Count(list, &n); say("count: %ld\n", n);
    r = INetFwAuthorizedApplications_Item(list, upper, &found); say("item: %08lx\n", r);
    if (found) {
        r = INetFwAuthorizedApplication_get_Name(found, &b); text("its name", r, b);
        r = INetFwAuthorizedApplication_get_Enabled(found, &on); say("enabled: %08lx %d\n", r, on);
        INetFwAuthorizedApplication_Release(found);
    }
    r = INetFwMgr_IsPortAllowed(manager, path, NET_FW_IP_VERSION_ANY, 27015, NULL, NET_FW_IP_PROTOCOL_UDP, &allowed, &restricted);
    say("port: %08lx %d %d %d %d\n", r, allowed.vt, allowed.boolVal, restricted.vt, restricted.boolVal);
    r = INetFwAuthorizedApplications_Remove(list, path); INetFwAuthorizedApplications_get_Count(list, &n); say("remove: %08lx, count %ld\n", r, n);
    say("last: %lu\n", INetFwAuthorizedApplication_Release(app));
    INetFwAuthorizedApplications_Release(list);
    INetFwProfile_Release(profile);
    INetFwPolicy_Release(policy);
    INetFwMgr_Release(manager);
    SysFreeString(path); SysFreeString(upper); SysFreeString(name);
}
void start(void) {
    CLSID class;
    out = GetStdHandle(STD_OUTPUT_HANDLE);
    say("start: %08lx\n", CoInitializeEx(NULL, COINIT_APARTMENTTHREADED));
    say("by name: %08lx\n", CLSIDFromProgID(L"HNetCfg.FwPolicy2", &class));
    say("the same: %d\n", IsEqualCLSID(&class, &CLSID_NetFwPolicy2) != 0);
    rules();
    programs();
    CoUninitialize();
    ExitProcess(0);
}
