// SPDX-License-Identifier: AGPL-3.0-only

#include "../test.h"

static void windows_directory(void) {
    char expected[300], path[300];
    wchar expected_w[300], path_w[300];
    u32 n = GetWindowsDirectoryA(expected, COUNT(expected));
    u32 w = GetWindowsDirectoryW(expected_w, COUNT(expected_w));

    FOR(GetSystemWindowsDirectoryA);
    CASE("single-user Windows directory");
    TRUE_("reference fits", n > 0 && n < COUNT(path) - 1);
    if (n && n < COUNT(path) - 1) {
        IS("size query", GetSystemWindowsDirectoryA(path, 0), n + 1);
        IS("one short", GetSystemWindowsDirectoryA(path, n), n + 1);
        path[n] = path[n + 1] = '!';
        IS("exact fit", GetSystemWindowsDirectoryA(path, n + 1), n);
        IS("terminator", path[n], 0);
        IS("past end", path[n + 1], '!');
        IS("path", same_bytes(path, expected, n), 1);
    }

    FOR(GetSystemWindowsDirectoryW);
    CASE("size in wide characters");
    TRUE_("reference fits", w > 0 && w < COUNT(path_w) - 1);
    if (w && w < COUNT(path_w) - 1) {
        IS("size query", GetSystemWindowsDirectoryW(path_w, 0), w + 1);
        IS("one short", GetSystemWindowsDirectoryW(path_w, w), w + 1);
        path_w[w] = path_w[w + 1] = '!';
        IS("exact fit", GetSystemWindowsDirectoryW(path_w, w + 1), w);
        IS("terminator", path_w[w], 0);
        IS("past end", path_w[w + 1], '!');
        IS("path", same_bytes(path_w, expected_w, w * sizeof(wchar)), 1);
    }
}

static void temp_directory(const char *expected) {
    char path[300];
    u32 n = text_length(expected);
    IS("size query", GetTempPath2A(0, path), n + 1);
    IS("one short", GetTempPath2A(n, path), n + 1);
    path[n] = path[n + 1] = '!';
    IS("exact fit", GetTempPath2A(n + 1, path), n);
    IS("path and terminator", same_bytes(path, expected, n + 1), 1);
    IS("past end", path[n + 1], '!');
}

static void temp_limit(void) {
    enum { max_path = 260 };
    char tmp[max_path + 1] = "C:\\first\\";
    char path[max_path + 2];
    wchar wide[max_path + 2];
    for (u32 i = text_length(tmp); i < max_path - 1; i++) tmp[i] = 'a';
    FOR(GetTempPath2A);
    CASE("the last character is the separator");
    TRUE_("set TMP", SetEnvironmentVariableA("TMP", tmp));
    IS("size query", GetTempPath2A(0, path), max_path + 1);
    IS("exact fit", GetTempPath2A(max_path + 1, path), max_path);
    IS("separator", path[max_path - 1], '\\');
    IS("terminator", path[max_path], 0);
    FOR(GetTempPath2W);
    CASE("the last character is the separator");
    IS("size query", GetTempPath2W(0, wide), max_path + 1);
    IS("exact fit", GetTempPath2W(max_path + 1, wide), max_path);
    IS("separator", wide[max_path - 1], '\\');
    IS("terminator", wide[max_path], 0);

    tmp[max_path - 1] = 'a';
    TRUE_("extend TMP", SetEnvironmentVariableA("TMP", tmp));
    CASE("the required size cannot exceed MAX_PATH plus one");
    TRUE_("wide limit", GetTempPath2W(0, wide) <= max_path + 1);
    FOR(GetTempPath2A);
    CASE("the required size cannot exceed MAX_PATH plus one");
    TRUE_("ANSI limit", GetTempPath2A(0, path) <= max_path + 1);
}

void test(void) {
    windows_directory();
    FOR(GetTempPath2A);
    CASE("TMP wins even when the directory does not exist");
    TRUE_("set TMP", SetEnvironmentVariableA("TMP", "C:\\missing-dir"));
    TRUE_("set TEMP", SetEnvironmentVariableA("TEMP", "C:\\second\\"));
    TRUE_("set profile", SetEnvironmentVariableA("USERPROFILE", "C:\\profile"));
    temp_directory("C:\\missing-dir\\");
    CASE("TEMP already has its separator");
    TRUE_("remove TMP", SetEnvironmentVariableA("TMP", NULL));
    temp_directory("C:\\second\\");
    CASE("profile when neither variable is set");
    TRUE_("remove TEMP", SetEnvironmentVariableA("TEMP", NULL));
    temp_directory("C:\\profile\\");
    temp_limit();
}
