// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// The registry and version resources.

#include "../test.h"

#define KEY "Software\\Mast Conformance"
static HANDLE k, s;
static u8 b[600];
static u32 n, kind;
#define R(call, error) IS("result", call, error)

static void keys(void) {
    u32 how = 0;
    FOR(RegOpenKeyExA); CASE("none"); R(RegOpenKeyExA(HKCU, KEY, 0, KEY_READ, &k), ERROR_FILE_NOT_FOUND);
    FOR(RegCreateKeyExA); CASE("new"); R(RegCreateKeyExA(HKCU, KEY, 0, 0, 0, KEY_ALL, 0, &k, &how), 0); IS("REG_CREATED_NEW_KEY", how, 1); CASE("there"); R(RegCreateKeyExA(HKCU, KEY, 0, 0, 0, KEY_ALL, 0, &s, &how), 0); IS("REG_OPENED_EXISTING_KEY", how, 2); RegCloseKey(s); CASE("several levels"); R(RegCreateKeyExA(k, "One\\Two\\Three", 0, 0, 0, KEY_ALL, 0, &s, 0), 0); RegCloseKey(s); R(RegOpenKeyExA(k, "one\\TWO", 0, KEY_READ, &s), 0); RegCloseKey(s);
    FOR(RegSetValueExA); CASE("text"); R(RegSetValueExA(k, "Text", 0, REG_SZ, "hello", 6), 0); CASE("a number"); u32 v = 0x12345678; R(RegSetValueExA(k, "Number", 0, REG_DWORD, &v, 4), 0); CASE("the value without a name"); R(RegSetValueExA(k, 0, 0, REG_SZ, "default", 8), 0); CASE("no bytes"); R(RegSetValueExA(k, "Empty", 0, REG_BINARY, 0, 0), 0);
    FOR(RegQueryValueExA); CASE("text"); n = 600; R(RegQueryValueExA(k, "TEXT", 0, &kind, b, &n), 0); IS("size", n, 6); IS("type", kind, REG_SZ); TEXT("data", b, "hello"); CASE("a number"); n = 600; R(RegQueryValueExA(k, "Number", 0, &kind, b, &n), 0); IS("size", n, 4); IS("data", *(u32 *)b, v); CASE("only the size"); n = 0; R(RegQueryValueExA(k, "Text", 0, 0, 0, &n), 0); IS("size", n, 6); CASE("too small"); n = 2; R(RegQueryValueExA(k, "Text", 0, 0, b, &n), ERROR_MORE_DATA); IS("size", n, 6); CASE("none"); n = 600; R(RegQueryValueExA(k, "No", 0, 0, b, &n), ERROR_FILE_NOT_FOUND); CASE("the value without a name"); n = 600; R(RegQueryValueExA(k, "", 0, 0, b, &n), 0); TEXT("data", b, "default");
    CASE("data without a size"); R(RegQueryValueExA(k, "Text", 0, 0, b, 0), ERROR_INVALID_PARAMETER);
    FOR(RegQueryValueExW); CASE("the same text"); n = 600; R(RegQueryValueExW(k, L"Text", 0, &kind, b, &n), 0); IS("size", n, 12); WIDE("data", b, L"hello");
    FOR(RegGetValueA); CASE("RRF_RT_REG_SZ"); n = 600; R(RegGetValueA(HKCU, KEY, "Text", 2, &kind, b, &n), 0); TEXT("data", b, "hello"); CASE("the wrong type"); n = 600; R(RegGetValueA(HKCU, KEY, "Text", 0x10, 0, b, &n), 1630); CASE("text without a zero gets one"); RegSetValueExA(k, "Cut", 0, REG_SZ, "abc", 3); n = 600; b[3] = 9; R(RegGetValueA(k, 0, "Cut", 2, 0, b, &n), 0); TEXT("data", b, "abc"); CASE("expands"); RegSetValueExA(k, "Path", 0, REG_EXPAND_SZ, "%SystemRoot%\\x", 15); n = 600; R(RegGetValueA(k, 0, "Path", 2, &kind, b, &n), 0); IS("type", kind, REG_SZ); TEXT("data", b, "C:\\Windows\\x"); CASE("RRF_NOEXPAND"); n = 600; R(RegGetValueA(k, 0, "Path", 0x10000000 | 4, &kind, b, &n), 0); TEXT("data", b, "%SystemRoot%\\x");

    char name[100]; u32 size, values = 0, i; FOR(RegEnumValueA); CASE("all"); for (i = 0;; i++) { size = 100; if (RegEnumValueA(k, i, name, &size, 0, 0, 0, 0)) break; IS("length of the name", size, text_length(name)); values++; } IS("count", values, 6); CASE("after the last"); size = 100; R(RegEnumValueA(k, i, name, &size, 0, 0, 0, 0), ERROR_NO_MORE_ITEMS); CASE("too small for the name"); for (i = 0; i < values; i++) { size = 100; RegEnumValueA(k, i, name, &size, 0, 0, 0, 0); if (size) break; } size = 1; R(RegEnumValueA(k, i, name, &size, 0, 0, 0, 0), ERROR_MORE_DATA);
    FOR(RegEnumKeyExA); CASE("the only one"); size = 100; R(RegEnumKeyExA(k, 0, name, &size, 0, 0, 0, 0), 0); TEXT("name", name, "One"); IS("length", size, 3); CASE("after the last"); size = 100; R(RegEnumKeyExA(k, 1, name, &size, 0, 0, 0, 0), ERROR_NO_MORE_ITEMS);
    u32 subkeys, longest_key, count, longest_name, longest_data; FOR(RegQueryInfoKeyA); CASE("a key"); R(RegQueryInfoKeyA(k, 0, 0, 0, &subkeys, &longest_key, 0, &count, &longest_name, &longest_data, 0, 0), 0); IS("subkeys", subkeys, 1); IS("longest subkey", longest_key, 3); IS("values", count, 6); IS("longest name", longest_name, 6);

    FOR(RegDeleteValueA); CASE("a value"); R(RegDeleteValueA(k, "Text"), 0); CASE("none"); R(RegDeleteValueA(k, "Text"), ERROR_FILE_NOT_FOUND); FOR(RegDeleteKeyA); CASE("a key with subkeys"); R(RegDeleteKeyA(k, "One"), ERROR_ACCESS_DENIED); CASE("a key"); R(RegDeleteKeyA(k, "One\\Two\\Three"), 0); CASE("none"); R(RegDeleteKeyA(k, "No"), ERROR_FILE_NOT_FOUND); FOR(RegDeleteTreeA); CASE("what is below a key"); R(RegDeleteTreeA(k, "One"), 0); R(RegOpenKeyExA(k, "One", 0, KEY_READ, &s), ERROR_FILE_NOT_FOUND);
    CASE("a key that is open"); RegCreateKeyExA(k, "Open", 0, 0, 0, KEY_ALL, 0, &s, 0); RegDeleteKeyA(k, "Open"); SEE("windows/win32/sysinfo/registry-element-size-limits"); FOR(RegSetValueExA); CASE("in a deleted key"); R(RegSetValueExA(s, "x", 0, REG_SZ, "", 1), ERROR_KEY_DELETED); RegCloseKey(s);
    CASE("without the right to write"); RegOpenKeyExA(HKCU, KEY, 0, KEY_READ, &s); R(RegSetValueExA(s, "x", 0, REG_SZ, "", 1), ERROR_ACCESS_DENIED); RegCloseKey(s); FOR(RegCloseKey); CASE("a key"); R(RegCloseKey(k), 0); CASE("again"); R(RegCloseKey(k), ERROR_INVALID_HANDLE); CASE("a key that is always there"); R(RegCloseKey(HKCU), 0); FOR(RegDeleteTreeA); RegDeleteTreeA(HKCU, KEY);
}

static void version(void) {
    static u32 block[2000]; void *at; u32 zero = 1;
    FOR(GetFileVersionInfoSizeA); CASE("a DLL"); n = GetFileVersionInfoSizeA("C:\\Windows\\System32\\kernel32.dll", &zero); TRUE_("result", n && n < sizeof block); IS("handle", zero, 0); CASE("none"); IS("result", GetFileVersionInfoSizeA("C:\\no.dll", 0), 0); CASE("a file without one"); GetModuleFileNameA(0, (char *)b, 600); LAST(GetFileVersionInfoSizeA((char *)b, 0), 0, 1812);
    FOR(GetFileVersionInfoA); CASE("a DLL"); LAST(GetFileVersionInfoA("kernel32.dll", 0, n, block), 1, ANY);
    FOR(VerQueryValueA); CASE("the root block"); LAST(VerQueryValueA(block, "\\", &at, &n), 1, ANY); IS("size", n, 52); IS("signature", *(u32 *)at, 0xFEEF04BD); IS("major version", *(u16 *)(at + 10), 10); CASE("the languages"); IS("result", VerQueryValueA(block, "\\VarFileInfo\\Translation", &at, &n), 1); IS("size", n, 4); IS("US English in Unicode", *(u32 *)at, 0x04B00409); CASE("a text"); IS("result", VerQueryValueA(block, "\\StringFileInfo\\040904B0\\OriginalFilename", &at, &n), 1); TEXT("text", at, "kernel32.dll"); CASE("none"); LAST(VerQueryValueA(block, "\\StringFileInfo\\040904B0\\No", &at, &n), 0, ERROR_RESOURCE_TYPE_NOT_FOUND);
}

void test(void) { keys(); version(); }
