// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// Whether the bridge's interfaces are as a compiler of Windows programs has them: each IID, each method's place in its table,
// and how large each argument is. layout.inc is what layout.c prints.
#include "check.h"
#include <vector>
#include <sapi.h>
#include <bits.h>
#include <bits2_5.h>
#include <bits3_0.h>
#include <bits5_0.h>
#include <taskschd.h>
#include <mstask.h>
#include <wbemcli.h>
#include <ocidl.h>

// The sizes of what a function gives and takes: a character for each, 'p' for a pointer's size.
template <class T> constexpr char size_of() {
    if constexpr (std::is_void_v<T>) return 'v';
    else if constexpr (std::is_same_v<T, float>) return 'f';
    else if constexpr (std::is_same_v<T, double>) return 'd';
    else if constexpr (std::is_pointer_v<T> || std::is_reference_v<T> || std::is_same_v<T, WPARAM> || std::is_same_v<T, LPARAM>) return 'p';
    else return sizeof(T) <= 4 ? '4' : sizeof(T) == 8 ? '8' : 's';
}
struct Method { size_t place; std::string sizes; };
template <class C, class R, class... A> static Method method(R (STDMETHODCALLTYPE C::*f)(A...)) { size_t at = 0; memcpy(&at, &f, sizeof at); return { (at - 1) / sizeof(void *), { size_of<R>(), 'p', size_of<A>()... } }; }
// The same of the bridge's types.
static std::string sizes_of(const char *t) {
    std::string all;
    for (; *t; t++) {
        if (*t == '{') { bool value = !strncmp(t, "{by:", 4); while (*t != '}') t++; all += value ? 's' : 'p'; }
        else if (*t == 's') { int n = atoi(t + 1); while (*t != ';') t++; all += n == 8 ? '8' : 's'; }
        else if (strchr("bBhHiI", *t)) all += '4';
        else if (strchr("lL", *t)) all += '8';
        else if (strchr("vfd", *t)) all += *t;
        else all += 'p';
    }
    return all;
}
static void compare(const char *of, const char *name, unsigned place, const char *types, const Method &m) {
    std::string mine = sizes_of(types);
    // On 64-bit Windows a pointer's size is that of 64-bit integers, and structures of other sizes go by address. In a 32-bit
    // program a pointer is as a LONG.
    std::string theirs = m.sizes;
    for (auto s : { &mine, &theirs }) for (char &c : *s) if (sizeof(void *) == 8 ? c == '8' || c == 's' : c == '4') c = 'p';
    // mingw-w64 has a VARIANT for the index, where Microsoft's page of the method says LONG.
    if (!strcmp(of, "ITaskNamedValueCollection") && !strcmp(name, "get_Item")) return;
    checks++;
    if (m.place != place || theirs != mine) { failures++; printf("  not ok: %s::%s is number %u with %s, not %u with %s\n", of, name, unsigned(m.place), theirs.c_str(), place, mine.c_str()); }
}
static void compare_id(const char *of, const GUID &id, const char *mine) {
    char t[33];
    for (int i = 0; i < 16; i++) sprintf(t + i * 2, "%02x", reinterpret_cast<const BYTE *>(&id)[i]);
    checks++;
    if (strcmp(t, mine)) { failures++; printf("  not ok: the IID of %s is %s, not %s\n", of, t, mine); }
}
// mstask.h names its IIDs only as constants.
template <class T> static const GUID &id_of() { return __uuidof(T); }
template <> const GUID &id_of<ITaskScheduler>() { return IID_ITaskScheduler; }
template <> const GUID &id_of<IEnumWorkItems>() { return IID_IEnumWorkItems; }
template <> const GUID &id_of<IScheduledWorkItem>() { return IID_IScheduledWorkItem; }
template <> const GUID &id_of<ITask>() { return IID_ITask; }
template <> const GUID &id_of<ITaskTrigger>() { return IID_ITaskTrigger; }
#define BEGIN(type, id, count) compare_id(#type, id_of<type>(), id);
#define METHOD(type, name, place, types) compare(#type, #name, place, types, method(&type::name));
// That a class is registered by its number.
static void registered(const char *of, const GUID &id) {
    wchar_t t[64], path[128];
    HKEY k = nullptr;
    StringFromGUID2(id, t, 64);
    wsprintfW(path, L"CLSID\\%s\\InprocServer32", t);
    bool there = !RegOpenKeyExW(HKEY_CLASSES_ROOT, path, 0, KEY_READ, &k);
    if (k) RegCloseKey(k);
    check(there, of);
}
#define CLASS(type) registered(#type, __uuidof(type));
int wmain() {
#include "layout.inc"
    CLASS(SpVoice) CLASS(SpObjectToken) CLASS(SpObjectTokenCategory) CLASS(SpStream) CLASS(SpFileStream) CLASS(SpMemoryStream) CLASS(SpAudioFormat) CLASS(SpWaveFormatEx) CLASS(SpMMAudioOut) CLASS(SpSharedRecognizer) CLASS(SpInprocRecognizer)
    CLASS(BackgroundCopyManager) CLASS(TaskScheduler) CLASS(WbemLocator) CLASS(WbemContext) CLASS(WbemRefresher) CLASS(UnsecuredApartment) CLASS(WbemStatusCodeText)
    registered("CTaskScheduler", CLSID_CTaskScheduler);
    return done("layout");
}
