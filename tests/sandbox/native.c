// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// tests/sandbox/native.c: a bridge whose functions ask macOS itself for files, as a program that broke out of Mast would.

#include <errno.h>
#include <fcntl.h>
#include <dirent.h>
#include <mbi.h>
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>

// 0, or macOS's error.
static int32_t native_read(const char *path) { int f = open(path, O_RDONLY); char c; int r = f < 0 ? errno : read(f, &c, 1) < 0 && errno != EISDIR ? errno : 0; if (f >= 0) close(f); return r; }
static int32_t native_write(const char *path) { int f = open(path, O_WRONLY | O_CREAT | O_EXCL, 0600); if (f < 0) return errno; close(f); unlink(path); return 0; }
static int32_t native_list(const char *path) { DIR *d = opendir(path); if (!d) return errno; closedir(d); return 0; }
static int32_t native_start(const char *path) {
    char *words[] = { (char *)path, NULL };
    pid_t p;
    int r = posix_spawn(&p, path, NULL, NULL, words, NULL);
    if (!r) waitpid(p, NULL, 0);
    return r;
}
static int32_t native_signal(int32_t process) { extern int kill(pid_t, int); return kill(process, 0) ? errno : 0; }
static const mbi_export exports[] = {
    { "NativeRead", native_read, "ip", 0, 0 }, { "NativeWrite", native_write, "ip", 0, 0 }, { "NativeList", native_list, "ip", 0, 0 },
    { "NativeStart", native_start, "ip", 0, 0 }, { "NativeSignal", native_signal, "ii", 0, 0 },
};
static const mbi_module modules[] = { { "native.dll", exports, sizeof exports / sizeof *exports, "1.0.0.0" } };
static mbi_status attach(const mbi_host *h) { return h->abi_version == MBI_ABI_VERSION ? MBI_OK : MBI_FAILED; }
__attribute__((visibility("default"))) const mbi_bridge *mbi_bridge_entry(void) {
    static mbi_bridge b = { MBI_ABI_VERSION, sizeof(mbi_bridge), "native", "1.0", "AGPL-3.0-only", modules, 1, 0, 0, attach, 0, 0, 0 };
    return &b;
}
