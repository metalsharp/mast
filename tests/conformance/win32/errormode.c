// SPDX-License-Identifier: AGPL-3.0-only

#include "../test.h"

enum { critical = 1, fault_box = 2, open_box = 0x8000 };

static u32 child(void *unused) {
    u32 old;
    if (GetThreadErrorMode() != critical) return 1;
    if (!SetThreadErrorMode(critical | open_box, &old) || old != critical) return 2;
    if (GetThreadErrorMode() != (critical | open_box)) return 3;
    if (GetErrorMode() != critical) return 4;
    return 0;
}

void test(void) {
    u32 process = SetErrorMode(critical);
    u32 initial = GetThreadErrorMode(), old = ~0u;
    FOR(SetThreadErrorMode);
    CASE("a thread override leaves the process alone");
    TRUE_("set", SetThreadErrorMode(fault_box, &old));
    IS("previous", old, initial);
    IS("process", GetErrorMode(), critical);

    FOR(GetThreadErrorMode);
    CASE("a new thread inherits from the process");
    HANDLE thread = CreateThread(NULL, 0, child, NULL, 0, NULL);
    TRUE_("thread", thread);
    if (thread) {
        u32 exit_code = ~0u;
        IS("wait", WaitForSingleObject(thread, 10000), WAIT_OBJECT);
        TRUE_("exit code", GetExitCodeThread(thread, &exit_code));
        IS("child checks", exit_code, 0);
        CloseHandle(thread);
    }
    IS("parent thread", GetThreadErrorMode(), fault_box);
    IS("process", GetErrorMode(), critical);

    FOR(SetThreadErrorMode);
    CASE("unknown flag");
    IS("rejected", SetThreadErrorMode(4, NULL), 0);
    IS("unchanged", GetThreadErrorMode(), fault_box);
    CASE("explicit zero with no previous mode requested");
    TRUE_("set", SetThreadErrorMode(0, NULL));
    IS("thread", GetThreadErrorMode(), 0);
    IS("process", GetErrorMode(), critical);
    SetThreadErrorMode(initial, NULL);
    SetErrorMode(process);
}
