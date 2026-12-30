// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// What the bridges get of Mast in a Linux program's process, see include/mbi.h. A program's addresses are the process' own, and its
// structures have the Mac's layout, so most of it is little.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include "graphics.h"

mbi_host bridge_host;

static mbi_status read_program(mbi_addr from, void *to, size_t size) { memcpy(to, (const void *)from, size); return MBI_OK; }
static mbi_status write_program(mbi_addr to, const void *from, size_t size) { memcpy((void *)to, from, size); return MBI_OK; }
static void *map(mbi_addr at, size_t size, uint32_t access) { return (void *)at; }
static mbi_status expose(const void *at, size_t size, uint32_t access) { return linux_calls->allow((uint64_t)at, access & MBI_WRITE) ? MBI_OK : MBI_NO_ACCESS; }
static void conceal(const void *at, size_t size) {}
static mbi_status allocate(size_t size, void **out) {
    if (posix_memalign(out, 0x10000, size ? size : 1)) return MBI_NO_MEMORY;
    memset(*out, 0, size);
    return MBI_OK;
}
static void release(void *at) { free(at); }

static mbi_status add_interfaces(const mbi_interface *of, size_t count) { return MBI_FAILED; }     // Linux has no COM
static mbi_status expose_object(void *object, const mbi_interface *of) { return MBI_FAILED; }
static mbi_status thread_attach(void) { return linux_calls->registers() ? MBI_OK : MBI_FAILED; }
static void thread_detach(void) {}
static _Thread_local uint32_t error;
static uint32_t get_last_error(void) { return error; }
static void set_last_error(uint32_t to) { error = to; }

static mbi_status no_object(mbi_handle handle, mbi_object **out) { return MBI_FAILED; }
static mbi_status no_event(int manual, int set, mbi_handle *handle, mbi_object **out) { return MBI_FAILED; }
static mbi_status no_semaphore(uint32_t count, uint32_t most, mbi_handle *handle, mbi_object **out) { return MBI_FAILED; }
static void nothing(mbi_object *object) {}
static mbi_status no_release(mbi_object *object, uint32_t count) { return MBI_FAILED; }
static mbi_status no_wait(mbi_object *object, uint32_t milliseconds) { return MBI_FAILED; }
static mbi_status no_close(mbi_handle handle) { return MBI_FAILED; }
static mbi_status no_handle(mbi_object *object, mbi_handle *out) { return MBI_FAILED; }

static size_t text(const char *from, char *to, size_t room) {
    size_t size = strlen(from) + 1;
    if (to && size <= room) memcpy(to, from, size);
    return size;
}
static size_t program_path(char *to, size_t room) { return text(linux_calls->program(), to, room); }
static const char *name(void) { const char *path = linux_calls->program(), *last = strrchr(path, '/'); return last ? last + 1 : path; }
static size_t program_name(char *to, size_t room) { return text(name(), to, room); }
static size_t cache_folder(char *to, size_t room) {
    const char *home = getenv("HOME"), *given = getenv("MAST_LINUX_CACHES");
    char path[1024];
    if (given) snprintf(path, sizeof path, "%s", given);
    else if (home) snprintf(path, sizeof path, "%s/Library/Caches/framework.mast.linux/%s", home, name());
    else return 0;
    for (char *at = path + 1; at; ) {
        if ((at = strchr(at, '/'))) *at = 0;
        mkdir(path, 0700);
        if (at) *at++ = '/';
    }
    struct stat s;
    return stat(path, &s) ? 0 : text(path, to, room);
}
static size_t setting(const char *name, char *to, size_t room) {
    // Programs of Windows look for a card that they know. Linux' are told what is there.
    if (!strcmp(name, "nvidia")) return text("0", to, room);
    if (!strcmp(name, "WINEMETALGL_IDENTITY")) return text("own", to, room);
    return 0;
}
static size_t mac_path(const uint16_t *path, char *to, size_t room) { return 0; }
static mbi_addr program_export(const char *module, const char *name) {
    static const char *const known[] = {"WindowFromDC", "CreateCompatibleDC", "DeleteDC"};
    for (uint32_t i = 0; i < sizeof known / sizeof *known; i++) if (!strcmp(name, known[i])) return i + 1;
    return 0;
}

static int log_wanted(mbi_log_level level) {
    static int most = -1;
    if (most < 0) { const char *given = getenv("MAST_LINUX_LOG"); most = given ? atoi(given) : MBI_LOG_ERROR; }
    return (int)level <= most;
}
static void write_log(mbi_log_level level, const char *message) { if (log_wanted(level)) say("%s", message); }

static uint64_t input_device(const mbi_input_device *device) { return 0; }
static void input_device_gone(uint64_t handle) {}
static int input_report(uint64_t handle, const void *report, size_t size) { return 0; }
static void input_exclusive(uint32_t devices) {}
static mbi_status input_events(mbi_input_callback callback, void *context) { return MBI_FAILED; }
static void input_events_end(mbi_input_callback callback, void *context) {}

static void *low(const void *at, size_t size) { return (void *)at; }
static mbi_status add_structures(const mbi_structure *structures, size_t count) { return MBI_OK; }
static mbi_addr object_for_program(void *object, const mbi_interface *of) { return (mbi_addr)object; }
static void *object_from_program(mbi_addr object, const mbi_interface *of) { return (void *)object; }
static uint64_t same_handle(uint64_t handle) { return handle; }
static void *structures_from_program(const char *name, mbi_addr at, uint32_t count) { return (void *)at; }
static mbi_status structures_to_program(const char *name, const void *from, mbi_addr to, uint32_t count) { return MBI_OK; }

void host_begin(void) {
    bridge_host = (mbi_host){
        .abi_version = MBI_ABI_VERSION, .size = sizeof bridge_host, .read = read_program, .write = write_program, .map = map, .expose = expose, .conceal = conceal,
        .allocate = allocate, .release = release, .add_interfaces = add_interfaces, .expose_object = expose_object, .thread_attach = thread_attach,
        .thread_detach = thread_detach, .get_last_error = get_last_error, .set_last_error = set_last_error, .object_open = no_object, .event_create = no_event,
        .semaphore_create = no_semaphore, .event_set = nothing, .event_reset = nothing, .semaphore_release = no_release, .object_wait = no_wait, .object_close = nothing,
        .handle_close = no_close, .cache_folder = cache_folder, .program_path = program_path, .program_name = program_name, .setting = setting, .mac_path = mac_path,
        .program_export = program_export, .log = write_log, .log_wanted = log_wanted, .object_handle = no_handle, .input_events = input_events,
        .input_events_end = input_events_end, .input_device = input_device, .input_device_gone = input_device_gone, .input_report = input_report,
        .input_exclusive = input_exclusive, .low = low, .add_structures = add_structures, .object_for_program = object_for_program,
        .object_from_program = object_from_program, .handle_for_program = same_handle, .handle_from_program = same_handle,
        .structures_from_program = structures_from_program, .structures_to_program = structures_to_program,
    };
    frames_begin(&bridge_host);
}
