// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// host/bridge.c: bridges, see include/mbi.h, and the crossings between the guest's code and theirs.
//
// - A bridge's DLL is an image that this file makes when a program loads it: its exports are stubs, each a syscall
//   with the number of a native function. host/dispatch.s brings the call to mast_native, which moves the arguments
//   from Windows' convention to the Mac's as the function's types say.
// - A native object's vtable holds native addresses. The guest's jump to one is a fault, since the page isn't the
//   guest's: BRIDGE_FETCH finds the method's types by the address, makes a stub for it, and the translator remembers
//   the stub's code for the address, so the next jump goes straight there.
// - The guest's read of native memory is a fault too, the first time: BRIDGE_TOUCH looks at what the memory is and
//   puts the region into the guest's page table.
// - Native code's call to a guest address is a fault of the Mac's, since those pages can't be run: the handler sends
//   it to mast_from_native, which runs the guest's code on the thread, with records made for it if it had none.
//
// - In a 32-bit program all this is different: host/bridge-narrow.c has it.
//
// Locks: the runtime's comes before `tables`, and nothing of a bridge's is called with either held.

#include <crt_externs.h>
#include <dirent.h>
#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <libproc.h>
#include <mach/mach.h>
#include <mach/mach_vm.h>
#include <os/lock.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <ctype.h>
#include <sys/stat.h>
#include <sys/ucontext.h>
#include <time.h>
#include <unistd.h>

#include "host/arm.h"
#include "host/ec.h"
#include "host/bridge-parts.h"
#include "host/calls.h"
#include "host/tape.h"

extern void mast_runtime_lock(void);
extern void mast_runtime_unlock(void);
extern uint64_t mast_bridge_ask(uint64_t thread, uint64_t what, uint64_t a, uint64_t b, uint64_t c, uint64_t d);
extern void mast_native_invoke(void *function, uint64_t *registers, const void *stack, size_t size);
#if defined(__x86_64__)
extern void mast_windows_invoke(void *function, uint64_t *registers, const void *stack, size_t size);
#endif
extern void mast_guest_entry(void);
extern void mast_on_stack(void *top, void (*function)(void *), void *argument);
void mast_from_native(uint64_t function, uint64_t *registers);
// host/bridge-ui.m
extern void mast_bridge_ui(mbi_host *host);

#define R8 0x40
#define R9 0x48

// Bridges.

typedef struct With { char *leader, *follower; struct With *next; } With;
typedef struct Bridge {
    char name[64], folder[1024], library[256];
    char **dlls;
    With *with;                     // DLLs that it only gives when it is also the one that gives another
    int dll_count, order, shipped, chosen;
    int narrow;                     // whether 32-bit programs can use all of its DLLs
    char **narrow_dlls;             // or these
    int narrow_count;
    char **programs;                // DLLs that are files in its folder Programs, Windows' own kind: 64-bit programs load those
    int program_count;
    int own;                        // an engine of the person's own, of DLLs of Windows' kind alone: its number from 1, else 0
    Scope scope;
    int state;                      // 0 not loaded, 1 in use, 2 it can't be used, 3 being loaded
    const mbi_bridge *table;
    void *image;                    // where its library is
    struct Bridge *next;
} Bridge;
static Bridge *bridges;
static pthread_once_t scanned = PTHREAD_ONCE_INIT;
// Loading a bridge, which only one thread at a time does.
static pthread_mutex_t loading = PTHREAD_MUTEX_INITIALIZER;

static uint64_t service;            // records for calls to the runtime from threads that have none, used with its lock held
uint8_t **bridge_pages;             // the guest's page table
static mbi_host services;
int bridge_level = MBI_LOG_WARNING, bridge_narrow, bridge_arm;
__thread uint64_t bridge_current;   // the records of this thread
static __thread Bridge *attaching;
static pthread_key_t attached_key;

int64_t mast_log(const void *at, int64_t size);
void bridge_say(const char *format, ...) {
    char line[1024];
    va_list list;
    va_start(list, format);
    int n = snprintf(line, sizeof line, "mast: ");
    n += vsnprintf(line + n, sizeof line - n - 1, format, list);
    va_end(list);
    if (n > (int)sizeof line - 2) n = sizeof line - 2;
    line[n++] = '\n';
    // Into the same file as Mast's own lines, as a program that the Finder starts has nobody to read its errors.
    mast_log(line, n);
}
// The last call of the Mac's code that no bridge describes, for the report of the program that it ends.
char bridge_unknown[1024];

static int same_name(const char *a, const char *b) { return strcasecmp(a, b) == 0; }

// Reads the bridge.conf in the bridge's folder, or gives 0 if there is none.
static int read_conf(Bridge *b) {
    char path[1200];
    snprintf(path, sizeof path, "%s/bridge.conf", b->folder);
    FILE *f = fopen(path, "r");
    if (!f) return 0;
    char line[2048];
    while (fgets(line, sizeof line, f)) {
        char *hash = strchr(line, '#');
        if (hash) *hash = 0;
        char *rest = line, *word = strsep(&rest, " \t\r\n"), *value, *leader = NULL;
        if (!word || !*word) continue;
        while ((value = strsep(&rest, " \t\r\n"))) {
            if (!*value) continue;
            if (!strcmp(word, "library") && !strchr(value, '/')) snprintf(b->library, sizeof b->library, "%s", value);
            else if (!strcmp(word, "order")) b->order = atoi(value);
            else if (!strcmp(word, "shipped")) b->shipped = !strcmp(value, "yes");
            else if (!strcmp(word, "narrow") && !strcmp(value, "yes")) b->narrow = 1;
            else if (!strcmp(word, "narrow")) {
                b->narrow_dlls = realloc(b->narrow_dlls, (b->narrow_count + 1) * sizeof *b->narrow_dlls);
                b->narrow_dlls[b->narrow_count++] = strdup(value);
            }
            else if (!strcmp(word, "with")) {
                if (!leader) { leader = strdup(value); continue; }
                With *w = calloc(1, sizeof *w);
                *w = (With){ leader, strdup(value), b->with };
                b->with = w;
            }
            else if (!strcmp(word, "program") && !strchr(value, '/')) {
                b->programs = realloc(b->programs, (b->program_count + 1) * sizeof *b->programs);
                b->programs[b->program_count++] = strdup(value);
            }
            else if (!strcmp(word, "dll")) {
                b->dlls = realloc(b->dlls, (b->dll_count + 1) * sizeof *b->dlls);
                b->dlls[b->dll_count++] = strdup(value);
            }
        }
    }
    fclose(f);
    return 1;
}
static void read_bridge(const char *folder, const char *name) {
    Bridge *b = calloc(1, sizeof *b);
    snprintf(b->name, sizeof b->name, "%s", name);
    snprintf(b->folder, sizeof b->folder, "%s/%s", folder, name);
    b->order = 50;
    if (!read_conf(b)) { free(b); return; }
    Bridge **at = &bridges;
    while (*at && (*at)->order <= b->order) at = &(*at)->next;
    b->next = *at;
    *at = b;
}

static void tell_problem(const char *what, const char *why);
// The machine that a DLL of Windows' kind is for, or 0.
static unsigned machine_of(const char *path) {
    uint8_t head[64], more[6];
    uint32_t at = 0;
    int f = open(path, O_RDONLY | O_CLOEXEC);
    int good = f >= 0 && read(f, head, sizeof head) == sizeof head && head[0] == 'M' && head[1] == 'Z';
    if (good) memcpy(&at, head + 60, 4);
    good = good && pread(f, more, sizeof more, at) == sizeof more && !memcmp(more, "PE\0", 4);
    if (f >= 0) close(f);
    return good ? more[4] | more[5] << 8 : 0;
}
// DLLs that are the core's own, which no engine takes the place of.
static int of_core(const char *dll) {
    static const char *const names[] = { "ntdll", "kernel32", "kernelbase", "user32", "win32u", "gdi32", "gdi32full", "advapi32", "sechost",
        "rpcrt4", "combase", "ole32", "ucrtbase", "msvcrt", "ws2_32" };
    if (!strncasecmp(dll, "api-ms-win-", 11) || !strncasecmp(dll, "ext-ms-", 7)) return 1;
    for (size_t i = 0; i < sizeof names / sizeof *names; i++) if (!strncasecmp(dll, names[i], strlen(names[i])) && same_name(dll + strlen(names[i]), ".dll")) return 1;
    return 0;
}
// An engine that a person made in the app of DLLs of their own: Engines/ID/engine.conf in Mast's folder, see app/CORE.md. Only one that is
// chosen is read. A DLL of it that can't be used isn't among its DLLs, so the next bridge gives that one.
// With `bridge yes` it is a graphics runtime for the Mac that a person added, a bridge as include/mbi.h has it: its folder has the
// bridge.conf and the library. That is loaded as any bridge, in the mast-host that may load it, see OWN_CODE in runtime/src/launch.rt.
static void without_core(const char *name, char **list, int *count) {
    int kept = 0;
    for (int i = 0; i < *count; i++) {
        if (!of_core(list[i])) { list[kept++] = list[i]; continue; }
        bridge_say("%s of the engine %s isn't used: it is one of Mast's own, which no engine takes the place of", list[i], name);
        tell_problem(list[i], "it is one of Mast's own, which no engine takes the place of");
    }
    *count = kept;
}
static void read_own(const char *id) {
    static int own_count;
    char path[1200], name[64];
    const char *game = getenv("MAST_GAME"), *home = getenv("HOME");
    size_t length = strlen(id);
    if (!length || length > 40 || strspn(id, "abcdefghijklmnopqrstuvwxyz0123456789-") != length) return;
    snprintf(name, sizeof name, "user/%s", id);
    for (Bridge *b = bridges; b; b = b->next) if (same_name(b->name, name)) return;
    const char *slash = game ? strrchr(game, '/') : NULL;
    if (slash) snprintf(path, sizeof path, "%.*s/Engines/%s/engine.conf", (int)(slash - game), game, id);
    else if (home) snprintf(path, sizeof path, "%s/Library/Application Support/Mast/Engines/%s/engine.conf", home, id);
    else return;
    FILE *f = fopen(path, "r");
    if (!f) { bridge_say("the engine %s isn't there", name); tell_problem(name, "it isn't there"); return; }
    Bridge *b = calloc(1, sizeof *b);
    snprintf(b->name, sizeof b->name, "%s", name);
    b->shipped = 1;
    char line[2400];
    int version = 0, native = 0;
    while (fgets(line, sizeof line, f)) {
        size_t n = strlen(line);
        while (n && strchr(" \r\n", line[n - 1])) line[--n] = 0;
        char *value = strchr(line, ' ');
        if (!n || line[0] == '#' || !value) continue;
        *value++ = 0;
        if (!strcmp(line, "engine")) version = !strcmp(value, "1");
        else if (!version) break;
        else if (!strcmp(line, "folder") && value[0] == '/') snprintf(b->folder, sizeof b->folder, "%s", value);
        else if (!strcmp(line, "override")) b->shipped = strcmp(value, "yes") != 0;
        else if (!strcmp(line, "bridge")) native = !strcmp(value, "yes");
        else if (native) continue;
        else if (!strcmp(line, "program") || !strcmp(line, "narrow")) {
            int narrow = line[0] == 'n';
            if (narrow != bridge_narrow || strchr(value, '/') || strchr(value, '\\')) continue;
            snprintf(path, sizeof path, "%s/%s/%s", b->folder, narrow ? "x86" : "x64", value);
            unsigned machine = machine_of(path);
            const char *why = of_core(value) ? "it is one of Mast's own, which no engine takes the place of" : access(path, R_OK) ? "it isn't there"
                : machine != (narrow ? 0x14C : 0x8664) ? "it isn't for this kind of program" : NULL;
            if (why) { bridge_say("%s of the engine %s isn't used: %s", value, name, why); tell_problem(value, why); continue; }
            char ***list = narrow ? &b->narrow_dlls : &b->dlls;
            int *count = narrow ? &b->narrow_count : &b->dll_count;
            *list = realloc(*list, (*count + 1) * sizeof **list);
            (*list)[(*count)++] = strdup(value);
        }
    }
    fclose(f);
    if (native) {
        // What the person chose about the game's own DLLs counts, not what the runtime's file says.
        int shipped = b->shipped;
        if (!b->folder[0] || !read_conf(b) || !b->library[0]) {
            bridge_say("the engine %s isn't used: its folder has no bridge.conf with a library", name);
            tell_problem(name, "its folder has no bridge.conf with a library");
            free(b);
            return;
        }
        b->shipped = shipped;
        without_core(name, b->dlls, &b->dll_count);
        without_core(name, b->narrow_dlls, &b->narrow_count);
    } else b->own = ++own_count;
    b->next = bridges;
    bridges = b;
}

// MAST_BRIDGES names the bridges to use, first to last, with commas between, or `none`: for the choice of one over another.
// Those that it doesn't name come after them, and only for the DLLs that none of the chosen has.
static void choose(const char *list) {
    Bridge *chosen = NULL, **end = &chosen;
    char *copy = strdup(list), *rest = copy, *name;
    while ((name = strsep(&rest, ", "))) {
        if (!strncmp(name, "user/", 5)) read_own(name + 5);
        for (Bridge **at = &bridges; *at; at = &(*at)->next)
            if (same_name((*at)->name, name)) { Bridge *b = *at; *at = b->next; b->next = NULL; *end = b; end = &b->next; break; }
    }
    free(copy);
    if (!strcmp(list, "none")) { bridges = NULL; return; }
    for (Bridge *b = chosen; b; b = b->next) b->chosen = 1;
    *end = bridges;
    bridges = chosen;
}

static void scan(void) {
    char folder[1024];
    const char *given = getenv("MAST_BRIDGE_FOLDER");
    if (given) snprintf(folder, sizeof folder, "%s", given);
    else {
        Dl_info own;
        if (!dladdr((void *)&scan, &own) || !own.dli_fname) return;
        // Versions/A/Libraries/libmast.dylib
        snprintf(folder, sizeof folder, "%s", own.dli_fname);
        for (int i = 0; i < 2; i++) { char *slash = strrchr(folder, '/'); if (!slash) return; *slash = 0; }
        strlcat(folder, "/Bridges", sizeof folder);
    }
    DIR *d = opendir(folder);
    if (!d) return;
    struct dirent *e;
    while ((e = readdir(d))) if (e->d_name[0] != '.') read_bridge(folder, e->d_name);
    closedir(d);
    const char *wanted = getenv("MAST_BRIDGES");
    if (wanted && *wanted) choose(wanted);
}

// Whether 32-bit programs' DLLs are meant. A 32-bit program finds those of 64-bit ones in System32, as files to look at.
static __thread int of_system32;
static int narrow_image(void) { return bridge_narrow && !of_system32; }
static int lists(const Bridge *b, const char *dll) {
    for (int i = 0; narrow_image() && i < b->narrow_count; i++) if (same_name(b->narrow_dlls[i], dll)) return 1;
    if (narrow_image() && !b->narrow) return 0;
    for (int i = 0; i < b->dll_count; i++) if (same_name(b->dlls[i], dll)) return 1;
    return 0;
}
// The path of a DLL that the bridge brings as a file of Windows' kind, or 0. Such a file keeps its signature, which NVIDIA's
// NGX looks at before it loads its core, and what is checked is what runs.
static int program_file(const Bridge *b, const char *dll, char *to, size_t room) {
    for (int i = 0; b->own && i < (narrow_image() ? b->narrow_count : b->dll_count); i++) {
        const char *name = narrow_image() ? b->narrow_dlls[i] : b->dlls[i];
        if (!same_name(name, dll)) continue;
        snprintf(to, room, "%s/%s/%s", b->folder, narrow_image() ? "x86" : bridge_arm ? "arm64" : "x64", name);
        return !access(to, R_OK);
    }
    // These are x64's.
    for (int i = 0; !narrow_image() && !bridge_arm && i < b->program_count; i++) {
        if (!same_name(b->programs[i], dll)) continue;
        snprintf(to, room, "%s/Programs/%s", b->folder, b->programs[i]);
        return !access(to, R_OK);
    }
    return 0;
}
// A DLL that the program surely needs, or 0. DXGI's objects are of one bridge, and D3DMetal has no Direct3D 10: a program
// of that has both from the next bridge then, even if D3DMetal was chosen.
static const char *together;
static int passed_over(const Bridge *b, const char *dll) {
    if (!together || lists(b, together)) return 0;
    for (Bridge *c = bridges; c; c = c->next) if (c->state != 2 && lists(c, together) && lists(c, dll)) return 1;
    return 0;
}
// Which of the person's own engines asks, and whether for the next one's of its own name: it wraps that one then.
#define ASKED_BY(asker) ((asker) & 0xFF)
#define ASKS_NEXT 0x100
static Bridge *own_engine(uint64_t number) { for (Bridge *b = bridges; number && b; b = b->next) if ((uint64_t)b->own == number) return b; return NULL; }
static int bridge_has(Bridge *b, const char *dll);
// The first bridge from `b` on that has a DLL, for the one that asks; NULL if there is none. `b` is NULL for the first.
static Bridge *next_with(Bridge *b, const char *dll, uint64_t asker) {
    Bridge *own = own_engine(ASKED_BY(asker));
    if (!own) { for (b = b ? b->next : bridges; b; b = b->next) if (bridge_has(b, dll)) return b; return NULL; }
    if (asker & ASKS_NEXT) {
        for (b = b ? b->next : own->next; b; b = b->next) if (b->state != 2 && lists(b, dll) && !passed_over(b, dll)) return b;
        return NULL;
    }
    // What an engine's DLL needs is the same engine's first.
    if (!b && lists(own, dll)) return own;
    for (b = !b || b == own ? bridges : b->next; b; b = b->next) if (b != own && bridge_has(b, dll)) return b;
    return NULL;
}
static int bridge_has(Bridge *b, const char *dll) {
    if (b->state == 2 || !lists(b, dll) || passed_over(b, dll)) return 0;
    for (Bridge *c = bridges; c && c->chosen && !b->chosen; c = c->next) if (lists(c, dll) && !passed_over(c, dll)) return 0;
    return 1;
}

// Functions and their types.

static os_unfair_lock tables = OS_UNFAIR_LOCK_INIT;
void bridge_lock(void) { os_unfair_lock_lock(&tables); }
void bridge_unlock(void) { os_unfair_lock_unlock(&tables); }

#define CHUNK 4096
#define CHUNKS 1024
static Native *natives[CHUNKS];
static uint32_t native_count;

uint64_t *table_find(const Table *t, uint64_t key) {
    if (!t->room) return NULL;
    size_t i = (key * 0x9E3779B97F4A7C15ull) >> 20 & (t->room - 1);
    while (t->at[2 * i]) { if (t->at[2 * i] == key) return &t->at[2 * i + 1]; i = (i + 1) & (t->room - 1); }
    return NULL;
}
void table_put(Table *t, uint64_t key, uint64_t value) {
    uint64_t *there = table_find(t, key);
    if (there) { *there = value; return; }
    if (2 * (t->count + 1) > t->room) {
        Table n = { calloc(t->room ? 4 * t->room : 2048, 16), t->room ? 4 * t->room : 2048, 0 };
        for (size_t i = 0; i < t->room; i++) if (t->at[2 * i]) table_put(&n, t->at[2 * i], t->at[2 * i + 1]);
        free(t->at);
        *t = n;
    }
    size_t i = (key * 0x9E3779B97F4A7C15ull) >> 20 & (t->room - 1);
    while (t->at[2 * i]) i = (i + 1) & (t->room - 1);
    t->at[2 * i] = key;
    t->at[2 * i + 1] = value;
    t->count++;
}
// One key of two addresses.
static uint64_t pair(uint64_t a, uint64_t b) { return ((a * 0x9E3779B97F4A7C15ull) ^ (b * 0xC2B2AE3D27D4EB4Full >> 7)) | 1; }
static Table by_function;           // a native function's address: its number, plus 1
static Table by_vtable;             // a native vtable, by its address and interface: 1
static Table by_guest;              // a function of the guest's: its Types
static Table by_method;             // a guest's vtable and a function in it: the Types, plus 1 if methods with other types are the same function
static Table guest_shared;          // a function of the guest's that was seen with different types: 1

// What a name means to its bridge, and else to any other: the names are Windows', and a bridge may describe an interface without all
// that its methods take.
static const mbi_interface *known_interface(Scope *scope, const char *name, size_t length);
static Structure *known_structure(Scope *scope, const char *name, size_t length);
static uint32_t known_size(Scope *scope, const char *name, size_t length);

// Reads {in:NAME*COUNT} at `c`, and gives where it ends, or NULL if it is wrong.
static const char *described(Types *t, Argument *a, const char *c) {
    const char *colon = strchr(c, ':'), *end = c;
    for (int depth = 0; *end; end++) { if (*end == '{') depth++; else if (*end == '}' && !--depth) break; }
    if (!*end || !colon || colon > end) return NULL;
    size_t way = colon - c - 1;
    const char *star = colon + 1;
    a->name = star;
    while (star < end && *star != '*') star++;
    a->length = (uint32_t)(star - a->name);
    if (star < end) {
        a->counted = star[1] == '@' || star[1] == '=' ? star[1] : '*';
        char *stop;
        a->number = (uint32_t)strtoul(star + (a->counted == '*' ? 1 : 2), &stop, 0);
        if (stop != end || (a->counted != '=' && a->number >= MOST_ARGUMENTS)) return NULL;
    }
    if (way == 2 && !memcmp(c + 1, "by", 2) && (a->ref = known_interface(t->scope, a->name, a->length))) {
        a->kind = 'O';
        t->before = 1;
        return a->counted ? NULL : end;
    }
#if defined(__x86_64__)
    if (!bridge_narrow && (a->structure = known_structure(t->scope, a->name, a->length))) {
        if (!(way == 2 && !memcmp(c + 1, "by", 2)) && structure_leads(a->structure)) t->before = 1; else a->structure = NULL;
    }
#endif
    // What isn't described is passed as it is, which a 64-bit program doesn't notice.
    if (bridge_narrow && !(a->structure = known_structure(t->scope, a->name, a->length)))
        bridge_say("a bridge has a function with a structure that it doesn't describe: %.*s", (int)a->length, a->name);
    if (way == 2 && !memcmp(c + 1, "by", 2)) {
        a->kind = 's';
        a->size = (uint16_t)known_size(t->scope, a->name, a->length);
        return a->size && !a->counted ? end : NULL;
    }
    if (way == 2 && !memcmp(c + 1, "in", 2)) a->way = 'i';
    else if (way == 2 && !memcmp(c + 1, "io", 2)) a->way = 'b';
    else if (way == 3 && !memcmp(c + 1, "out", 3)) a->way = 'o';
    else return NULL;
    a->ref = known_interface(t->scope, a->name, a->length);
    if (a->ref && a->way != 'i') t->after = 1;
    return end;
}

// The types of a function from their text. `tables` is held. NULL if the text is wrong.
static const Types *types_of(const char *text, const void *const *refs, Scope *scope) {
    if (!text) return NULL;
    // Few functions share both, but a method is asked for once for each class that has it.
    static Table known;
    uint64_t key = pair((uint64_t)text, (uint64_t)refs);
    uint64_t *there = table_find(&known, key);
    for (const Types *t = there ? (const Types *)*there : NULL; t; t = t->next) if (t->text == text && t->refs == refs) return t;
    Types *t = calloc(1, sizeof *t + MOST_ARGUMENTS * sizeof(Argument));
    t->text = text;
    t->refs = refs;
    t->scope = scope;
    int x = 0, d = 0, stack = 0, far = 0, ref = 0;
    const char *c = text;
    if (*c == '_') { t->cdecl = 1; c++; }
    else if (*c == '%') {
        c++;
#if defined(__x86_64__)
        t->windows = !bridge_narrow;
#endif
    }
    t->result = *c;
    t->plain = 1;
    if (!strchr("vbBhHiIlLfdpOzZkSW", *c) || !*c) goto wrong;
    if (*c == 'O') { t->result_ref = refs ? refs[ref++] : NULL; t->after = 1; }
    if (*c == 'f' || *c == 'd') t->plain = 0;
    for (c++; *c; c++) {
        if (t->count == MOST_ARGUMENTS) goto wrong;
        Argument *a = &t->a[t->count++];
        a->kind = *c;
        int size = 8, align = 8, reals = 0, words = 1;
        switch (*c) {
        case 'b': case 'B': size = align = 1; break;
        case 'h': case 'H': size = align = 2; break;
        case 'i': case 'I': size = align = 4; break;
        case 'l': case 'L': case 'p': case 'q': case 'z': case 'Z': case 'k': case 'S': case 'W': break;
        case 'f': size = align = 4; reals = 1; break;
        case 'd': reals = 1; break;
        case 'Q': t->after = 1; break;
        case 'o': t->after = 1; a->ref = refs ? refs[ref++] : NULL; break;
        case 'O': case 'c': t->before = 1; a->ref = refs ? refs[ref++] : NULL; break;
        case 's': {
            char *end;
            long n = strtol(c + 1, &end, 10);
            if (n <= 0 || n > 65535 || *end != ';') goto wrong;
            c = end;
            a->size = n;
            if (n > 16) break;       // by the address of a copy, which the guest already made
            words = n > 8 ? 2 : 1;
            size = 8 * words;
            break;
        }
        case '{': {
            const char *end = described(t, a, c);
            if (!end) goto wrong;
            c = end;
            if (a->kind == 's' && a->size <= 16) { words = a->size > 8 ? 2 : 1; size = 8 * words; }
            break;
        }
        case 'F': case 'D':
            a->size = reals = c[1] - '0';
            if (reals < 1 || reals > 4) goto wrong;
            align = *c == 'F' ? 4 : 8;
            size = reals * align;
            c++;
            break;
        default: goto wrong;
        }
        if (bridge_narrow && (a->kind == 'O' || a->kind == 'o') && !a->ref && bridge_level >= MBI_LOG_WARNING)
            bridge_say("argument %d of a function has an object of an unnamed interface: %s", t->count - 1, text);
        if (reals || a->kind == 's') t->plain = 0;
        t->slots += a->kind == 's' ? (a->structure ? (structure_size(a->structure, 0) + 3) / 4 : (a->size + 3) / 4)
            : a->kind == 'l' || a->kind == 'L' ? 2 : reals && align == 8 ? 2 * reals : reals ? reals : 1;
#if defined(__x86_64__)
        // Each argument has its place there: of four registers, and past them 8 bytes on the stack, above the 32 that the caller leaves.
        // What doesn't fit is passed by its address, and structures as whole numbers.
        if (t->windows) {
            int i = t->count - 1;
            t->plain = 0;
            a->where = i > 3 ? 2 : a->kind == 'f' || a->kind == 'd';
            a->at = i > 3 ? 8 * i : i;
            stack = 8 * (i > 3 ? i + 1 : 4);
            continue;
        }
        // The x86-64 convention: six registers for whole numbers, and eight for real ones, two floats of a structure in each. A structure
        // of more than 16 bytes is on the stack itself, all there takes 8 bytes or more, and what is on the stack ends nothing.
        int large = a->kind == 's' && a->size > 16, of = (size + 7) / 8;
        size = large ? (a->size + 7) & ~7 : 8 * of;
        if (!large && (reals ? size <= 16 && d + of <= 8 : x + words <= 6)) {
            a->where = reals ? 1 : words == 2 ? 3 : 0;
            a->at = reals ? d : x;
            if (reals) d += of; else x += words;
            continue;
        }
        align = 8;
#else
        if (reals ? d + reals <= 8 : x + words <= 8) {
            a->where = reals ? 1 : words == 2 ? 3 : 0;
            a->at = reals ? d : x;
            if (reals) d += reals; else x += words;
            continue;
        }
        // The rest of the registers of the kind stay free, and Apple's convention packs the stack.
        if (reals) d = 8; else x = 8;
#endif
        stack = (stack + align - 1) & -align;
        a->where = 2;
        a->at = stack;
        stack += size;
        a->far = far;
        far += (size + 7) & ~7;
    }
    t->far = far;
    if (t->windows && stack < 32) stack = 32;
    // The frame of a call of the program's has room for so many.
    if (bridge_narrow && t->slots > 250) goto wrong;
    t->stack = (stack + 15) & ~15;
    t->direct = !t->after && !t->windows && !bridge_narrow && !bridge_arm && strchr("viIlLpzZk", t->result) != NULL;
    for (int i = 0; i < t->count; i++) {
        const Argument *a = &t->a[i];
        // A structure of 8 bytes, as Direct3D 12's handles of descriptors are, goes from register to register like a number.
        int whole = a->kind == 's' && a->size == 8;
        if (a->where || !(whole || strchr("iIlLpqzZkSWO{", a->kind)) || (a->structure && !(a->ref && a->way == 'i' && a->counted == '*' && a->number < t->count))) t->direct = 0;
    }
    t->next = there ? (Types *)*there : NULL;
    table_put(&known, key, (uint64_t)t);
    return t;
wrong:
    bridge_say("a bridge has a function with types that Mast doesn't know: %s", text);
    free(t);
    return NULL;
}

static Native *native(uint32_t number) { return number < native_count ? &natives[number / CHUNK][number % CHUNK] : NULL; }
Native *bridge_numbered(uint32_t number) { return native(number); }

// A native function's number, plus 1, or 0. `tables` is held.
uint32_t bridge_native(void *function, const Types *types, const char *module, const char *name, uint32_t slot) {
    if (!types || native_count == CHUNK * CHUNKS) return 0;
    if (!natives[native_count / CHUNK]) natives[native_count / CHUNK] = calloc(CHUNK, sizeof(Native));
    Native *n = &natives[native_count / CHUNK][native_count % CHUNK];
    n->function = function;
    n->types = types;
    n->module = module;
    n->name = name;
    n->slot = slot;
    n->call = calls_kind(module, name);
    n->sight = calls_sight(module, name);
    n->quiet = calls_quiet(module, name, types);
    return __atomic_add_fetch(&native_count, 1, __ATOMIC_RELEASE);
}
const Types *bridge_types(const char *text, const void *const *refs, Scope *scope) { return types_of(text, refs, scope); }

// The same for a method or a function that the guest reaches by its own address.
static uint32_t add_reached(void *function, const char *text, const void *const *refs, Scope *scope, const char *module, const char *name) {
    uint64_t *there = table_find(&by_function, (uint64_t)function);
    if (there) {
        Native *n = native((uint32_t)*there - 1);
        if (strcmp(n->types->text, text ? text : ""))
            bridge_say("%s of %s and %s of %s are one function with two types: link the bridge with -Wl,-no_deduplicate",
                name ? name : "?", module ? module : "?", n->name ? n->name : "?", n->module ? n->module : "?");
        return (uint32_t)*there;
    }
    uint32_t number = function ? bridge_native(function, types_of(text, refs, scope), module, name, 0) : 0;
    if (number) table_put(&by_function, (uint64_t)function, number);
    return number;
}

// Interfaces, by their IIDs.

// The table is read without the lock of `tables` while another bridge may add to it: its size stands in front of it, a larger one is
// whole before anybody sees it, and the old ones stay, which together are smaller than the last.
static const mbi_interface **interfaces;
static size_t interface_room, interface_count;
static uint64_t iid_hash(const uint8_t *iid) { uint64_t a, b; memcpy(&a, iid, 8); memcpy(&b, iid + 8, 8); return (a ^ b * 31) * 0x9E3779B97F4A7C15ull >> 20; }
// Whether its methods have Windows' calling convention, as D3DMetal's do in the build for Rosetta 2, and not the Mac's.
static int as_windows(const mbi_interface *of) { return of->method_count && of->methods[0].types && of->methods[0].types[0] == '%'; }
// Two engines may describe the same interface, each with its own convention: a program that has Direct3D 9 from Mullion and 11 from
// D3DMetal has both. An object is only what its own engine says.
static const mbi_interface *interface_of(const uint8_t *iid, int windows) {
    const mbi_interface **all = __atomic_load_n(&interfaces, __ATOMIC_ACQUIRE), *of;
    if (!all) return NULL;
    size_t room = (size_t)all[-1];
    for (size_t i = iid_hash(iid) & (room - 1); (of = __atomic_load_n(&all[i], __ATOMIC_ACQUIRE)); i = (i + 1) & (room - 1))
        if (!memcmp(of->iid, iid, 16) && as_windows(of) == windows) return of;
    return NULL;
}
// An interface that no bridge describes, as a private one of an engine's, has IUnknown's methods first all the same. A layer
// between a program and an engine, as NVIDIA's Streamline, passes such a question on and holds the object that comes back.
static const mbi_function unknown_methods[] = { { "QueryInterface", "ipqQ", 0 }, { "AddRef", "Ip", 0 }, { "Release", "Ip", 0 } };
static const mbi_interface unknown = { { 0, 0, 0, 0, 0, 0, 0, 0, 0xC0, 0, 0, 0, 0, 0, 0, 0x46 }, "IUnknown", unknown_methods, 3 };
static const mbi_function unknown_windows_methods[] = { { "QueryInterface", "%ipqQ", 0 }, { "AddRef", "%Ip", 0 }, { "Release", "%Ip", 0 } };
static const mbi_interface unknown_windows = { { 0, 0, 0, 0, 0, 0, 0, 0, 0xC0, 0, 0, 0, 0, 0, 0, 0x46 }, "IUnknown", unknown_windows_methods, 3 };
static const mbi_interface *asked_for(const uint8_t *iid, const Types *types) {
    const mbi_interface *of = interface_of(iid, types->windows != 0);
    return of ? of : types->windows ? &unknown_windows : &unknown;
}
const mbi_interface *bridge_interface(const uint8_t *iid) {
    bridge_lock();
    const mbi_interface *of = interface_of(iid, 0);
    if (!of) of = interface_of(iid, 1);
    bridge_unlock();
    return of;
}
const mbi_interface *bridge_named(const char *name) {
    const mbi_interface *of = NULL;
    bridge_lock();
    for (size_t i = 0; i < interface_room && !of; i++) if (interfaces[i] && !strcmp(interfaces[i]->name, name)) of = interfaces[i];
    bridge_unlock();
    return of;
}
static void put_interface(const mbi_interface **all, size_t room, const mbi_interface *of) {
    size_t i = iid_hash(of->iid) & (room - 1);
    while (all[i]) i = (i + 1) & (room - 1);
    __atomic_store_n(&all[i], of, __ATOMIC_RELEASE);
}
static void add_interface(const mbi_interface *of) {
    if (interface_of(of->iid, as_windows(of))) return;
    if (2 * (interface_count + 1) > interface_room) {
        size_t room = interface_room ? 2 * interface_room : 1024;
        const mbi_interface **more = calloc(room + 1, sizeof *more);
        if (!more) return;
        *more++ = (const mbi_interface *)room;
        for (size_t i = 0; i < interface_room; i++) if (interfaces[i]) put_interface(more, room, interfaces[i]);
        __atomic_store_n(&interfaces, more, __ATOMIC_RELEASE);
        interface_room = room;
    }
    put_interface(interfaces, interface_room, of);
    interface_count++;
}

#ifdef MAST_IOS
#include "ios/bridges.h"
#include "ios/held.h"
#endif

// Whether an address is in memory that the guest got from Mast: the runtime keeps these places for it, see
// PLACES in runtime/src/vm.rt.
static int guests(uint64_t at) {
#ifdef MAST_IOS
    extern int mast_ios_is_guests(uint64_t at);     // they are elsewhere at each start
    return mast_ios_is_guests(at);
#else
    return (at >= 0x10000 && at < 0x110000000) || (at >= 0x140000000 && at < 0x160000000) || (at >= 0x10000000000 && at < 0x20000000000)
#if defined(__x86_64__)
        || (at >= 0x7000000000 && at < 0x10000000000) || (at >= 0x7FF600000000 && at < 0x7FF700000000);    // tools/intel.py
#else
        || (at >= 0x8000000000 && at < 0x10000000000) || (at >= 0x7FF000000000 && at < 0x7FF7FE000000) || (at >= 0x700000000000 && at < 0x701000000000);
#endif
#endif
}
static uint8_t page_of(uint64_t at) {
    if (at >> 47 || !bridge_pages) return 0;
    uint8_t *part = bridge_pages[at >> 32];
    return part ? part[at >> 12 & 0xFFFFF] : 0;
}

// In an ARM64 program's process, see mast_first_door in native.s.
extern char mast_first_door[];
#define DOORS 32768
uint64_t mast_doors[DOORS][2];
static Table by_door;               // a function's address: its door's number, plus 1
static uint32_t door_count; uint32_t doors_in;     // doors_in: whether native code has some to functions of the program's that no vtable has
static int is_door(uint64_t at) { return at - (uint64_t)mast_first_door < 8 * DOORS; }
// The door to a function, or the function itself if there are no more. `tables` is held.
static uint64_t door(uint64_t function, uint64_t native, uint64_t second) {
    uint64_t *there = table_find(&by_door, function), number = there ? *there - 1 : door_count;
    if (!there) {
        static int said;
        if (door_count == DOORS) { if (!said++ && DOORED) bridge_say("there are more functions between the program and its bridges than Mast has doors for"); return function; }
        mast_doors[number][0] = native;
        mast_doors[number][1] = second;
        door_count++;
        table_put(&by_door, function, number + 1);
    }
    return (uint64_t)mast_first_door + 8 * number;
}
// What native code calls a function of the program's by.
static uint64_t door_in(uint64_t function) {
    if (!DOORED || !guests(function)) return function;
    os_unfair_lock_lock(&tables);
    doors_in = 1;
    uint64_t at = door(function, (uint64_t)mast_guest_entry, function);
    os_unfair_lock_unlock(&tables);
    return at;
}
// What native code gives back is what the program gave it.
static uint64_t door_out(uint64_t at) {
    if (!is_door(at)) return at;
    const uint64_t *d = mast_doors[(at - (uint64_t)mast_first_door) / 8];
    return d[0] == (uint64_t)mast_guest_entry ? d[1] : at;
}
// What a stub of native code's does: syscall; ret.
#if defined(__x86_64__)
// With call [7FFE1010h] in the place of the syscall, see host/intel/dispatch.s.
#define INTO "\xff\x14\x25\x10\x10\xfe\x7f\xc3"
#else
#define INTO "\x0f\x05\xc3\xcc\xcc\xcc\xcc\xcc"
#endif
#if !defined(MAST_IOS)
// In the arm64 build native code can call an x86 program's function by its own address, but each such call is a fault, which takes some 5 µs.
uint64_t bridge_door_in(uint64_t function) {
    if (!guests(function)) return function;
    os_unfair_lock_lock(&tables);
    doors_in = 1;
    uint64_t at = door(function, (uint64_t)mast_guest_entry, function);
    os_unfair_lock_unlock(&tables);
    return at;
}
uint64_t bridge_door_out(uint64_t at) { return door_out(at); }
#endif
// The stubs of native functions, 4096 in each block, whose numbers are known before the functions are: the program never
// finds one half written.
static uint64_t stub_blocks[CHUNKS];
static void arm_stub_at(uint8_t *at, uint32_t number) {
#if defined(__x86_64__)
    // As stub_of has it.
    uint32_t value = number | NATIVE_BIT;
    memcpy(at, "\x4c\x8b\xd1\xb8", 4);
    memcpy(at + 4, &value, 4);
    memcpy(at + 8, INTO, 8);
#else
    // ldr x16, [x18, #0x1F00]; adr x17, the stub; br x16, and the number.
    const uint32_t words[4] = { 0xF94F8250, 0x10FFFFF1, 0xD61F0200, number | NATIVE_BIT };
    memcpy(at, words, 16);
#endif
}
static uint64_t arm_stub(uint32_t number) { uint64_t block = stub_blocks[number / CHUNK]; return block ? block + 16 * (number % CHUNK) : 0; }
// So that arm_stub has one for all that is described next. The runtime's lock isn't held.
static void stubs_ahead(void) {
    static pthread_mutex_t making = PTHREAD_MUTEX_INITIALIZER;
    uint32_t last = (native_count + CHUNK / 2) / CHUNK;
    if (last >= CHUNKS || __atomic_load_n(&stub_blocks[last], __ATOMIC_ACQUIRE)) return;
    pthread_mutex_lock(&making);
    for (uint32_t i = 0; i <= last; i++) {
        if (stub_blocks[i]) continue;
        uint64_t block = mast_bridge_asks(ASK_STUBS, 0, 0, 0, 0);
        for (uint32_t k = 0; block && k < CHUNK; k++) arm_stub_at((uint8_t *)block + 16 * k, i * CHUNK + k);
        __atomic_store_n(&stub_blocks[i], block, __ATOMIC_RELEASE);
    }
    pthread_mutex_unlock(&making);
}
// A vtable of native code's can be written to from now on.
static int opened(uint64_t vtable, uint32_t count) {
    uint64_t from = vtable & -vm_page_size, end = (vtable + 8 * count + vm_page_size - 1) & -vm_page_size;
    if (!mprotect((void *)from, end - from, PROT_READ | PROT_WRITE)) return 1;
    bridge_say("a vtable of a bridge's can't be written to: %s", strerror(errno));
    return 0;
}
static void see_newer_ones(uint64_t object, uint64_t vtable, uint32_t count);


// Programs hook methods as they do on Windows: VirtualProtect makes a vtable writable, and an address of the program's
// takes the place of a method's. All objects of a class share the table, so what is called through any of them is seen.
// Streamline does so with DXGI's factories and swapchains, and without it its Frame Generation never sees a frame.
typedef struct { uint64_t vtable; const mbi_interface *of; Scope *scope; } Known;
static Known *known_tables;         // all that see_object was told of
static size_t known_count, known_room;
static Table table_pages;           // a page with vtables: how Windows would say it is protected
static Table table_before;          // a vtable that may have been written to: its methods as they were, TABLE_MOST of them, 0 after the last
#define TABLE_MOST 256
static Table code_said;             // a method whose code's protection the program changed: what it is said to be
#define READ_ONLY 0x02
#define READ_WRITE 0x04
#define EXECUTE_READ 0x20
static int peeked(uint64_t at, uint64_t *to);
static int is_object(uint64_t at);
// `tables` is held for all of these.
static void remember(uint64_t vtable) {
    if (table_find(&table_before, vtable)) return;
    uint64_t *was = calloc(TABLE_MOST, 8);
    for (uint32_t i = 0; was && i < TABLE_MOST && peeked(vtable + 8 * i, &was[i]); i++) if (guests(was[i])) was[i] = 0;
    if (was) table_put(&table_before, vtable, (uint64_t)was);
}
static void know_table(uint64_t vtable, const mbi_interface *of, Scope *scope) {
    if (known_count == known_room) {
        size_t room = known_room ? 2 * known_room : 256;
        Known *more = realloc(known_tables, room * sizeof *more);
        if (!more) return;
        known_tables = more;
        known_room = room;
    }
    known_tables[known_count++] = (Known){ vtable, of, scope };
    for (uint64_t at = vtable & -vm_page_size; at < vtable + 8 * of->method_count; at += vm_page_size) {
        uint64_t *there = table_find(&table_pages, at);
        if (!there) table_put(&table_pages, at, READ_ONLY); else if (*there != READ_ONLY) remember(vtable);
    }
}
// What a method was before the program wrote to its table.
static uint64_t method_before(uint64_t vtable, uint32_t slot, uint64_t now) {
    if (!guests(now) || slot >= TABLE_MOST) return now;
    uint64_t *there = table_find(&table_before, vtable), was = there ? ((uint64_t *)*there)[slot] : 0;
    return was ? was : now;
}
void *bridge_method(uint64_t object, uint32_t slot) {
    uint64_t vtable = *(uint64_t *)object, now = ((uint64_t *)vtable)[slot];
    if (is_door(now)) {
        const uint64_t *d = mast_doors[(now - (uint64_t)mast_first_door) / 8];
        now = d[0] == (uint64_t)mast_guest_entry ? d[1] : d[0];
    }
    if (!guests(now)) return (void *)now;
    os_unfair_lock_lock(&tables);
    now = method_before(vtable, slot, now);
    os_unfair_lock_unlock(&tables);
    return is_door(now) ? (void *)mast_doors[(now - (uint64_t)mast_first_door) / 8][0] : (void *)now;
}
// Native code calls what the program put into tables between `from` and `end` with the types of the methods that were there.
static void see_hooks(uint64_t from, uint64_t end) {
    for (size_t i = 0; i < known_count; i++) {
        const Known *k = &known_tables[i];
        if (k->vtable >= end || k->vtable + 8 * k->of->method_count <= from) continue;
        for (uint32_t m = 0; m < k->of->method_count; m++) {
            uint64_t *slot = (uint64_t *)k->vtable + m, function = __atomic_load_n(slot, __ATOMIC_ACQUIRE);
            if ((uint64_t)slot < from || (uint64_t)slot >= end || !function || !guests(function)) continue;
            if (!table_find(&by_guest, function)) {
                const Types *types = types_of(k->of->methods[m].types, k->of->methods[m].refs, k->scope);
                if (types) table_put(&by_guest, function, (uint64_t)types);
            }
            if (DOORED) __atomic_store_n(slot, door(function, (uint64_t)mast_guest_entry, function), __ATOMIC_RELEASE);
        }
    }
}
// BRIDGE_TABLE: how the memory at `at` is protected, if all `size` bytes are on pages with vtables, and how it is from now on
// if `protect` isn't 0. The Mac's own protection stays open once it was: another thread may be writing.
static uint64_t table_memory(uint64_t at, uint64_t size, uint64_t protect) {
    if (guests(at) || at >> 47 || size > 0x100000) return 0;
    uint64_t from = at & -vm_page_size, end = at + (size ? size : 1), was = 0;
    os_unfair_lock_lock(&tables);
    // Who hooks a method may keep a copy of how its code begins, and asks for that to be writable and as it was again:
    // Streamline does, and gives the method's address on only if both worked. The code is the Mac's, and nothing can be
    // written to it: that is said of all who want to write code that runs, with PAGE_EXECUTE_READWRITE.
    if (protect && size <= 64 && (is_door(at) || table_find(&by_function, at))) {
        uint64_t *there = table_find(&code_said, at);
        was = there ? *there : EXECUTE_READ;
        if (protect == READ_WRITE || protect == EXECUTE_READ) table_put(&code_said, at, protect); else was = 0;
        os_unfair_lock_unlock(&tables);
        return was;
    }
    for (uint64_t page = from; page < end; page += vm_page_size) {
        uint64_t *there = table_find(&table_pages, page);
        if (!there) { was = 0; break; }
        if (page == from) was = *there;
    }
    if (was && protect) {
        if (protect & 0xCC) {
            for (size_t i = 0; i < known_count; i++)
                if (known_tables[i].vtable < ((end + vm_page_size - 1) & -vm_page_size) && known_tables[i].vtable + 8 * known_tables[i].of->method_count > from) remember(known_tables[i].vtable);
            if (!opened(from, (uint32_t)((end - from + 7) / 8))) was = 0;
        }
        see_hooks(from, (end + vm_page_size - 1) & -vm_page_size);
        for (uint64_t page = from; was && page < end; page += vm_page_size) table_put(&table_pages, page, protect);
    }
    os_unfair_lock_unlock(&tables);
    return was;
}

// An engine may put another function into a vtable long after the program knows the table: D3DMetal's bridge does for textures that are
// shared, once the first of them is made. The new one has the types of the method whose place it has. This is for a program that calls
// it through the table, and gives the function's number, plus 1, or 0. `at` is what it called, by an object with this table.
static uint32_t see_patched(uint64_t vtable, uint64_t at) {
    uint32_t number = 0;
    uint64_t method;
    os_unfair_lock_lock(&tables);
    for (size_t i = 0; i < known_count && !number; i++) {
        const Known *k = &known_tables[i];
        if (k->vtable != vtable) continue;
        for (uint32_t m = 0; m < k->of->method_count && !number; m++)
            if (peeked(vtable + 8 * m, &method) && method == at) number = add_reached((void *)at, k->of->methods[m].types, k->of->methods[m].refs, k->scope, k->of->name, k->of->methods[m].name);
    }
    os_unfair_lock_unlock(&tables);
    return number;
}
// Doors for the methods of a table that have none. `tables` is held. For a table that is known this costs a look at each method.
static void put_doors(uint64_t vtable, const mbi_interface *of, Scope *scope) {
    for (uint32_t i = 0; i < of->method_count; i++) {
        const mbi_function *m = &of->methods[i];
        void **slot = &((void **)vtable)[i], *function = (void *)method_before(vtable, i, (uint64_t)*slot);
        if (is_door((uint64_t)function) || guests((uint64_t)function)) continue;
        uint32_t number = add_reached(function, m->types, m->refs, scope, of->name, m->name);
        uint64_t stub = DOORED && number ? arm_stub(number - 1) : 0;
        // A setter or a draw, which the program calls again and again, has some code before it.
        uint8_t *room = stub ? calls_room(native(number - 1)) : NULL;
        if (room) { arm_stub_at(room + calls_before_stub(room, native(number - 1), number - 1), number - 1); stub = (uint64_t)room; }
        if (stub && *slot == function) __atomic_store_n(slot, (void *)door((uint64_t)function, (uint64_t)function, stub), __ATOMIC_RELEASE);
    }
}

#ifdef MAST_IOS
// The program has ended, and an engine's tables stay for the next one: what it put there leads nowhere now.
void mast_ios_forget_hooks(void) {
    for (size_t i = 0; i < known_count; i++) {
        uint64_t vtable = known_tables[i].vtable, *before = table_find(&table_before, vtable), now;
        for (uint32_t k = 0; before && k < known_tables[i].of->method_count && k < TABLE_MOST; k++) {
            uint64_t was = ((uint64_t *)*before)[k];
            if (was && peeked(vtable + 8 * k, &now) && guests(now)) __atomic_store_n((uint64_t *)vtable + k, was, __ATOMIC_RELEASE);
        }
    }
}
#endif

// The object that a function gave has this interface: its methods can be called from now on. A guest's object that
// comes back has a vtable of the guest's, which needs nothing.
static void see_object(uint64_t object, const mbi_interface *of, Scope *scope) {
    if (!object || object & 7 || !of || guests(object)) return;
    uint64_t vtable = *(uint64_t *)object;
    if (guests(vtable)) return;
    uint64_t key = pair(vtable, (uint64_t)of);
    if (DOORED) { stubs_ahead(); calls_ahead(); }
    os_unfair_lock_lock(&tables);
    int new = !table_find(&by_vtable, key);
    if (new) {
        scope = scope_home(of, scope);
        if (DOORED) opened(vtable, of->method_count);
        put_doors(vtable, of, scope);
        table_put(&by_vtable, key, 1);
        know_table(vtable, of, scope);
        // An interface may be described more than once, by two bridges or by copies in one: see_newer looks for the one that came first.
        const mbi_interface *first = interface_of(of->iid, as_windows(of));
        if (first && first != of) table_put(&by_vtable, pair(vtable, (uint64_t)first), 1);
    } else if (DOORED) {
        // What the engine has put there since is the bare function, which this program can't call.
        put_doors(vtable, of, scope_home(of, scope));
    }
    os_unfair_lock_unlock(&tables);
    // Nothing tells later that the program calls a method of a newer interface, see see_newer: it is looked up now.
    if (new && DOORED) see_newer_ones(object, vtable, of->method_count);
}
// An object of the guest's goes to native code: its methods' types are known when native code calls them.
static int same_types(const Types *a, const Types *b) { return a == b || !strcmp(a->text, b->text); }
// Linkers make one function of all whose code is the same, those that do nothing above all: then its address doesn't say what it is given.
static void put_guest(uint64_t function, const Types *types) {
    uint64_t *there = table_find(&by_guest, function);
    if (there && !same_types((const Types *)*there, types)) table_put(&guest_shared, function, 1);
    table_put(&by_guest, function, (uint64_t)types);
}
static void put_method(uint64_t vtable, uint64_t function, const Types *types) {
    uint64_t key = pair(vtable, function), *there = table_find(&by_method, key);
    if (!there) table_put(&by_method, key, (uint64_t)types);
    else if (!same_types((const Types *)(*there & ~1ull), types)) *there |= 1;
}
static void see_guest_object(uint64_t object, const mbi_interface *of, Scope *scope) {
    if (!object || object & 7 || !of || !guests(object) || !(page_of(object) & PAGE_READ)) return;
    uint64_t vtable = *(uint64_t *)object;
    if (vtable & 7 || !guests(vtable) || !(page_of(vtable) & PAGE_READ) || !(page_of(vtable + 8 * of->method_count - 1) & PAGE_READ)) return;
    uint64_t key = pair(vtable, (uint64_t)of), doors[256];
    uint32_t count = DOORED ? of->method_count < 256 ? of->method_count : 256 : 0, some = 0;
    // A vtable that was made while the program runs may stand where another was, and has other functions then: `now` is made of all of
    // them. With doors one of the functions stands there itself.
    uint64_t now = 1, new = 0;
    if (count) for (uint32_t i = 0; i < count && !new; i++) new = ((uint64_t *)vtable)[i] && !is_door(((uint64_t *)vtable)[i]);
    else for (uint32_t i = 0; i < of->method_count; i++) now = (now ^ ((uint64_t *)vtable)[i]) * 0x9E3779B97F4A7C15ull;
    os_unfair_lock_lock(&tables);
    uint64_t *there = table_find(&by_vtable, key);
    if (!there || new || *there != now) {
        scope = scope_home(of, scope);
        for (uint32_t i = 0; i < of->method_count; i++) {
            const Types *types = types_of(of->methods[i].types, of->methods[i].refs, scope);
            uint64_t function = ((uint64_t *)vtable)[i];
            if (types && function && !is_door(function)) { put_guest(function, types); put_method(vtable, function, types); }
            if (i < count) doors[i] = function && !is_door(function) ? door(function, (uint64_t)mast_guest_entry, function) : 0;
        }
        some = count;
        table_put(&by_vtable, key, now);
    }
    os_unfair_lock_unlock(&tables);
    for (uint32_t i = 0; i < some; i++) if (doors[i]) mast_bridge_asks(ASK_PUT, vtable + 8 * i, doors[i], 0, 0);
}
void bridge_see_function(uint64_t function, const char *text, const void *const *refs, Scope *scope) {
    function = bridge_door_out(function);
    if (!function || !text || !guests(function)) return;
    os_unfair_lock_lock(&tables);
    // A function that a program makes while it runs may stand where another was, which had other types.
    uint64_t *there = table_find(&by_guest, function);
    if (!there || ((const Types *)*there)->text != text) {
        const Types *types = types_of(text, refs, scope);
        if (types) put_guest(function, types);
    }
    os_unfair_lock_unlock(&tables);
}

#ifdef MAST_IOS
// On the Mac native code gets the address in the program of a function or an object, its call there is a fault, and that is where Mast goes on.
// iOS ends an app that jumps to memory it can't run, before any handler. So native code gets an address of the app's own code: for a
// function a door, and for an object a face, which has the object and a vtable of doors. What is behind either is the program's.
#define FACE(at) mast_ios_face_of(at)
#define BEHIND(at) mast_ios_behind(at)
static void behind_there(uint64_t *at) { if (at && *at) { uint64_t v = BEHIND(*at); if (v != *at) *at = v; } }
static void face_there(uint64_t *at) { if (at && *at) { uint64_t v = FACE(*at); if (v != *at) *at = v; } }
#else
#define FACE(at) (at)
#define BEHIND(at) (at)
#define behind_there(at) ((void)0)
#endif

// From the guest to native code.

// Where an argument of an ARM64 program is. Its convention gives them the registers that the Mac's does, and only the stack
// differs, which begins above the frame that host/arm.s makes.
static inline const uint64_t *arm_place(uint64_t t, const Argument *a) {
    return a->where == 2 ? (const uint64_t *)(FIELD(t, RSP) + FRAME_BELOW + a->far) : &FIELD(t, a->where == 1 ? A_V + 16 * a->at : A_X + 8 * a->at);
}
static inline __attribute__((always_inline)) uint64_t slot_of(uint64_t t, const Types *types, const uint64_t *stack, int i) {
    // With integers alone all of them stand in one row there too.
    if (__builtin_expect(bridge_arm, 0) && !types->plain) return *arm_place(t, &types->a[i]);
    switch (i) {
    case 0: return FIELD(t, R10);   // the stub moved rcx there, since syscall takes rcx
    case 1: return FIELD(t, RDX);
    case 2: return FIELD(t, R8);
    case 3: return FIELD(t, R9);
    }
    return stack[i - 4];
}

#if defined(__x86_64__)
// The functions in structures that a 64-bit program gives a bridge are doors while the function runs, and what the bridge copies from
// there stays one. The program's own memory has what it had afterwards.
typedef struct { uint64_t *place[64], door[64], had[64]; int count; } Lent;
static void lend_object(void *of, uint64_t object, const mbi_interface *is, Scope *scope) { (void)of; see_guest_object(object, is, scope); }
static void lend_function(void *of, uint64_t *place, const char *types, Scope *scope) {
    Lent *l = of;
    uint64_t had, door;
    memcpy(&had, place, 8);
    if (!guests(had) || l->count == 64) return;
    bridge_see_function(had, types, NULL, scope);
    door = door_in(had);
    l->place[l->count] = place;
    l->door[l->count] = door;
    l->had[l->count++] = had;
    mast_bridge_asks(ASK_PUT, (uint64_t)place, door, 0, 0);
}
static void lend_doors(Lent *l, uint64_t t, const Types *types, const uint64_t *stack) {
    Seen seen = { lend_object, lend_function, l };
    for (int i = 0; i < types->count; i++) {
        const Argument *a = &types->a[i];
        uint64_t at = a->kind == '{' && a->structure && a->way != 'o' ? slot_of(t, types, stack, i) : 0, n = 1;
        if (at < 0x10000) continue;
        if (a->counted == '=') n = a->number;
        else if (a->counted && a->number < types->count) {
            n = slot_of(t, types, stack, (int)a->number);
            n = a->counted == '*' ? (uint32_t)n : n < 0x10000 ? 0 : *(const uint32_t *)n;
        }
        for (uint64_t k = 0; k < n && k < 0x10000; k++) structure_walk(a->structure, at + k * structure_size(a->structure, 1), &seen);
    }
}
static void take_doors(const Lent *l) {
    for (int i = l->count - 1; i >= 0; i--) {
        uint64_t now;
        memcpy(&now, l->place[i], 8);
        if (now == l->door[i]) mast_bridge_asks(ASK_PUT, (uint64_t)l->place[i], l->had[i], 0, 0);
    }
}
#endif

int quiet_over;            // no function is known to be quiet any more, see calls_quiet

// The guest called this native function. It gives 0, or the address of an argument on the guest's stack that isn't there.
static inline __attribute__((always_inline)) uint64_t call_native(uint64_t t, Native *n, int locked) {
    const Types *types = n->types;
    const uint64_t *stack = (const uint64_t *)(FIELD(t, RSP) + 0x28);
    if (types->count > 4) {
        uint64_t last = (uint64_t)(stack + types->count - 4) - 1;
        if ((page_of((uint64_t)stack) & (PAGE_READ | PAGE_GUARD)) != PAGE_READ) return (uint64_t)stack;
        if ((page_of(last) & (PAGE_READ | PAGE_GUARD)) != PAGE_READ) return last;
    }
    if (bridge_arm && types->far) {
        uint64_t first = FIELD(t, RSP) + FRAME_BELOW, last = first + types->far - 1;
        if ((page_of(first) & (PAGE_READ | PAGE_GUARD)) != PAGE_READ) return first;
        if ((page_of(last) & (PAGE_READ | PAGE_GUARD)) != PAGE_READ) return last;
    }
    uint64_t registers[16];
    uint64_t room[types->stack / 8 + 2];
    uint8_t *out = (uint8_t *)room;
    if (bridge_arm) {
        for (int i = 0; i < types->count; i++) {
            const Argument *a = &types->a[i];
            uint64_t two[4] = { slot_of(t, types, stack, i) }, *v = two;
            int size = 8;
            switch (a->kind) {
            case 'b': *v = (uint32_t)(int32_t)(int8_t)*v; size = 1; break;
            case 'B': *v = (uint8_t)*v; size = 1; break;
            case 'h': *v = (uint32_t)(int32_t)(int16_t)*v; size = 2; break;
            case 'H': *v = (uint16_t)*v; size = 2; break;
            case 'i': case 'I': case 'f': size = 4; break;
            // A pointer to code that can't be written to is a function's, even if the bridge doesn't say so.
            case 'p': if ((page_of(*v) & (PAGE_EXECUTE | PAGE_WRITE)) != PAGE_EXECUTE) break;  // or go on
            case 'c': *v = door_in(*v); break;
            case 's':
                if (a->size > 16) break;
                size = a->size;
                memcpy(two, arm_place(t, a), size);
                break;
            case 'F': case 'D': {
                int each = a->kind == 'F' ? 4 : 8;
                size = each * a->size;
                if (a->where == 2) memcpy(two, arm_place(t, a), size);
                else for (int k = 0; k < a->size; k++) { registers[8 + a->at + k] = 0; memcpy(&registers[8 + a->at + k], &FIELD(t, A_V + 16 * (a->at + k)), each); }
                if (a->where == 1) continue;
                break;
            }
            }
            if (a->where == 2) { memcpy(out + a->at, two, size); continue; }
            registers[(a->where == 1 ? 8 : 0) + a->at] = *v;
            if (a->where == 3) registers[a->at + 1] = two[1];
        }
#if defined(__x86_64__)
    } else if (types->windows) {
        for (int i = 0; i < types->count; i++) {
            const Argument *a = &types->a[i];
            uint64_t v = a->where == 1 ? FIELD(t, XMM0 + 16 * i) : slot_of(t, types, stack, i);
            if (a->kind == 'c' || (a->kind == 'p' && guests(v) && (page_of(v) & (PAGE_EXECUTE | PAGE_WRITE)) == PAGE_EXECUTE)) v = door_in(v);
            if (a->where == 2) room[a->at / 8] = v; else registers[(a->where == 1 ? 8 : 0) + a->at] = v;
        }
#endif
    } else if (types->plain) {
        for (int i = 0; i < types->count; i++) {
            const Argument *a = &types->a[i];
            uint64_t v = slot_of(t, types, stack, i);
            // The Mac's caller extends what has fewer than 32 bits; Windows' leaves the rest as it was.
            switch (a->kind) {
            case 'b': v = (uint32_t)(int32_t)(int8_t)v; break;
            case 'B': v = (uint8_t)v; break;
            case 'h': v = (uint32_t)(int32_t)(int16_t)v; break;
            case 'H': v = (uint16_t)v; break;
#if defined(__x86_64__)
            case 'p': if (!guests(v) || (page_of(v) & (PAGE_EXECUTE | PAGE_WRITE)) != PAGE_EXECUTE) break;  // or go on
            case 'c': v = door_in(v); break;
#elif !defined(MAST_IOS)
            case 'c': v = bridge_door_in(v); break;
#endif
            }
            if (a->where == 0) { registers[a->at] = v; continue; }
            switch (a->kind) {
            case 'b': case 'B': out[a->at] = (uint8_t)v; break;
            case 'h': case 'H': *(uint16_t *)(out + a->at) = (uint16_t)v; break;
            case 'i': case 'I': *(uint32_t *)(out + a->at) = (uint32_t)v; break;
            default: *(uint64_t *)(out + a->at) = v;
            }
        }
    } else {
        for (int i = 0; i < types->count; i++) {
            const Argument *a = &types->a[i];
            uint64_t v = slot_of(t, types, stack, i);
            uint64_t real = i < 4 ? FIELD(t, XMM0 + 16 * i) : v;
            const void *from = &v;
            int size = 8;
            switch (a->kind) {
            case 'b': v = (uint32_t)(int32_t)(int8_t)v; size = 1; break;
            case 'B': v = (uint8_t)v; size = 1; break;
            case 'h': v = (uint32_t)(int32_t)(int16_t)v; size = 2; break;
            case 'H': v = (uint16_t)v; size = 2; break;
            case 'i': case 'I': size = 4; break;
#if defined(__x86_64__)
            case 'p': if (!guests(v) || (page_of(v) & (PAGE_EXECUTE | PAGE_WRITE)) != PAGE_EXECUTE) break;  // or go on
            case 'c': v = door_in(v); break;
#elif !defined(MAST_IOS)
            case 'c': v = bridge_door_in(v); break;
#endif
            case 'f':
                if (a->where == 1) registers[8 + a->at] = (uint32_t)real; else *(uint32_t *)(out + a->at) = (uint32_t)real;
                continue;
            case 'd':
                if (a->where == 1) registers[8 + a->at] = real; else *(uint64_t *)(out + a->at) = real;
                continue;
            case 's':
                // Of 1, 2, 4 or 8 bytes it is in the register itself, and else its address is.
                if (a->size > 16) {
#if defined(__x86_64__)
                    memcpy(out + a->at, (const void *)v, a->size);
                    continue;
#else
                    break;
#endif
                }
                if (a->size != 1 && a->size != 2 && a->size != 4 && a->size != 8) from = (const void *)v;
                size = a->size;
                if (a->where == 2) { memcpy(out + a->at, from, size); continue; }
                registers[a->at] = 0;
                if (a->where == 3) registers[a->at + 1] = 0;
                memcpy(&registers[a->at], from, size);
                continue;
            case 'F': case 'D': {
                int each = a->kind == 'F' ? 4 : 8, whole = each * a->size;
                if (whole > 8) from = (const void *)v;
                if (a->where == 2) { memcpy(out + a->at, from, whole); continue; }
#if defined(__x86_64__)
                if (whole & 4) registers[8 + a->at + whole / 8] = 0;
                memcpy(&registers[8 + a->at], from, whole);
#else
                for (int k = 0; k < a->size; k++) { registers[8 + a->at + k] = 0; memcpy(&registers[8 + a->at + k], (const char *)from + each * k, each); }
#endif
                continue;
            }
            }
            if (a->where == 0) registers[a->at] = v; else memcpy(out + a->at, &v, size);
        }
    }
    if (locked) mast_runtime_unlock();
    bridge_current = t;
    if (__builtin_expect(n->quiet == QUIET_ENDS, 0)) __atomic_store_n(&quiet_over, 1, __ATOMIC_RELAXED);
    calls_drawn(n, types->count ? slot_of(t, types, stack, 0) : 0);
#if defined(__x86_64__)
    Lent lent;
    lent.count = 0;
    if (types->before) lend_doors(&lent, t, types, stack);
#endif
#ifndef MAST_IOS
    Crossing crossing;
    uint64_t passed[6];
    int matters = calls_matter(n->call);
    if (matters) {
        for (int i = 0; i < 6; i++) passed[i] = i < types->count ? slot_of(t, types, stack, i) : 0;
        calls_begin(&crossing, n, passed);
    }
#endif
    if (types->before)
        for (int i = 0; i < types->count; i++) {
            if (types->a[i].kind == 'O') see_guest_object(slot_of(t, types, stack, i), types->a[i].ref, types->scope);
            else if (types->a[i].kind == 'c') bridge_see_function(slot_of(t, types, stack, i), types->a[i].ref, NULL, types->scope);
#ifdef MAST_IOS
            const Argument *a = &types->a[i];
            if (a->kind != 'O' && a->kind != 'c') continue;
            uint64_t *to = a->where == 0 ? &registers[a->at] : (uint64_t *)(out + a->at);
            *to = a->kind == 'O' ? FACE(*to) : bridge_door_in(*to);
#endif
        }
    // What the function gives in memory, and its address, before the guest's stack can change.
    uint64_t gives[4], given[4], iid[4], arrays[4], lengths[4], few[4][8], *had[4], kept[4];
    const mbi_interface *of[4];
    int count = 0, array_count = 0;
    if (types->after) {
        uint64_t last = 0;
        for (int i = 0; i < types->count; i++) {
            char kind = types->a[i].kind;
            uint64_t v = kind == 'q' || kind == 'o' || kind == 'Q' ? slot_of(t, types, stack, i) : 0;
            if (kind == 'q') last = v;
            else if (kind == '{' && types->a[i].ref && types->a[i].way != 'i' && array_count < 4) {
                const Argument *a = &types->a[i];
                uint64_t by = a->counted == '*' || a->counted == '@' ? slot_of(t, types, stack, a->number) : 0;
                arrays[array_count] = slot_of(t, types, stack, i);
                of[array_count] = a->ref;
                lengths[array_count++] = a->counted == '*' ? (uint32_t)by : a->counted == '=' ? a->number : a->counted == '@' ? (by ? *(uint32_t *)by : 0) : 1;
            }
            else if ((kind == 'o' || kind == 'Q') && v && count < 4) {
                gives[count] = v;
                given[count] = guests(v) && (page_of(v) & PAGE_READ) ? *(uint64_t *)v : 0;
                iid[count++] = (kind == 'o' ? (uint64_t)types->a[i].ref : (uint64_t)(last ? asked_for((const uint8_t *)last, types) : NULL));
                if (kind == 'Q' && last && (iid[count - 1] == (uint64_t)&unknown || iid[count - 1] == (uint64_t)&unknown_windows) && bridge_level >= MBI_LOG_INFO && memcmp((const void *)last, unknown.iid, 16)) {
                    const uint32_t *g = (const uint32_t *)last;
                    bridge_say("%s of %s was asked for an interface that the bridge doesn't describe: %08x-%04x-%04x-%08x%08x",
                        n->name, n->module, g[0], g[1] & 0xFFFF, g[1] >> 16, __builtin_bswap32(g[2]), __builtin_bswap32(g[3]));
                }
            }
        }
    }
    // A function may give fewer objects than there is room for, or none with S_FALSE, which is a success. What the program had there is no
    // object of a bridge's then, and may be nothing at all.
    // How many there is room for says nothing without a list: a program that asks how many there are leaves anything there.
    for (int i = 0; i < array_count; i++) {
        enum { MOST = 0x10000 };
        if (!arrays[i]) lengths[i] = 0;
        uint64_t many = lengths[i] < MOST ? lengths[i] : MOST;
        had[i] = many <= 8 ? few[i] : malloc(8 * many);
        for (kept[i] = 0; had[i] && kept[i] < many; kept[i]++) {
            uint64_t at = arrays[i] + 8 * kept[i];
            if (!guests(at) || !(page_of(at) & PAGE_READ)) break;
            had[i][kept[i]] = *(uint64_t *)at;
        }
    }
    int side = mast_ec_to(EC_OUTSIDE);
#if defined(__x86_64__)
    if (types->windows) mast_windows_invoke(n->function, registers, room, types->stack); else
#endif
    mast_native_invoke(n->function, registers, room, types->stack);
    mast_ec_back(side);
    uint64_t result = registers[0];
#ifndef MAST_IOS
    if (matters) calls_end(&crossing, passed);
#endif
#if defined(__x86_64__)
    if (lent.count) take_doors(&lent);
#endif
    if (DOORED && doors_in) {
        result = door_out(result);
        for (int i = 0; i < types->count; i++) {
            uint64_t *to = types->a[i].kind == 'p' || (types->a[i].kind == '{' && types->a[i].way != 'i') ? (uint64_t *)slot_of(t, types, stack, i) : NULL;
            if (to && !((uint64_t)to & 7) && guests((uint64_t)to) && (page_of((uint64_t)to) & (PAGE_READ | PAGE_WRITE)) == (PAGE_READ | PAGE_WRITE) && is_door(*to)) *to = door_out(*to);
        }
    } else if (doors_in) result = door_out(result);     // and what is in memory is found out when the program calls it, see fetch
    switch (types->result) {
    case 'b': result = (uint32_t)(int32_t)(int8_t)result; break;
    case 'B': result = (uint8_t)result; break;
    case 'h': result = (uint32_t)(int32_t)(int16_t)result; break;
    case 'H': result = (uint16_t)result; break;
    case 'i': case 'I': result = (uint32_t)result; break;
    }
    if (types->after) {
        if (types->result == 'O') { result = BEHIND(result); see_object(result, types->result_ref, types->scope); }
        // An HRESULT that is a failure says that nothing was given.
        if (types->result != 'i' || (int32_t)result >= 0) {
            for (int i = 0; i < count; i++) behind_there((uint64_t *)gives[i]);
            for (int i = 0; i < count; i++) {
                uint64_t object = *(uint64_t *)gives[i];
                if (types->result == 'i' && (int32_t)result > 0 && object == given[i] && !is_object(object)) continue;
                if (iid[i]) see_object(object, (const mbi_interface *)iid[i], types->scope);
            }
            for (int i = 0; i < array_count; i++)
                for (uint64_t k = 0; k < lengths[i]; k++) {
                    behind_there(&((uint64_t *)arrays[i])[k]);
                    uint64_t object = ((uint64_t *)arrays[i])[k];
                    // The same object may have come once more, or another where it was.
                    if (k >= kept[i] || object != had[i][k] || is_object(object)) see_object(object, of[i], types->scope);
                }
        }
        for (int i = 0; i < array_count; i++) if (had[i] != few[i]) free(had[i]);
    }
    if (locked) mast_runtime_lock();
    if (types->result == 'f') { FIELD(t, XMM0) = (uint32_t)registers[8]; FIELD(t, XMM0 + 8) = 0; }
    else if (types->result == 'd') { FIELD(t, XMM0) = registers[8]; FIELD(t, XMM0 + 8) = 0; }
    else FIELD(t, RAX) = result;
    return 0;
}
#ifndef MAST_IOS
// The same for a function with a few numbers and pointers that go from register to register, as most methods of Direct3D are. The runtime's
// lock isn't held. Not 0 if it has something that call_native has to look at.
static inline __attribute__((always_inline)) uint64_t call_direct(uint64_t t, Native *n) {
    const Types *types = n->types;
    uint64_t v[8] = { FIELD(t, R10), FIELD(t, RDX), FIELD(t, R8), FIELD(t, R9), 0, 0, 0, 0 };
    if (types->count > 4) {
        const uint64_t *stack = (const uint64_t *)(FIELD(t, RSP) + 0x28);
        uint64_t last = (uint64_t)(stack + types->count - 4) - 1;
        if ((page_of((uint64_t)stack) & (PAGE_READ | PAGE_GUARD)) != PAGE_READ || (page_of(last) & (PAGE_READ | PAGE_GUARD)) != PAGE_READ) return 1;
        for (int i = 4; i < types->count; i++) v[i] = stack[i - 4];
    }
#if defined(__x86_64__)
    // What may be a function of the program's gets a door, and a door that comes back is taken away.
    if (doors_in) return 1;
    for (int i = 0; i < types->count; i++) if (guests(v[i]) && (page_of(v[i]) & (PAGE_EXECUTE | PAGE_WRITE)) == PAGE_EXECUTE) return 1;
#endif
    // Objects are the bridge's own nearly always. What stands for one of the program's needs more, also in a list.
    if (types->before) for (int i = 0; i < types->count; i++) {
        const Argument *a = &types->a[i];
        if (a->kind == 'O' && guests(v[i])) return 1;
        if (!a->structure || !v[i]) continue;
        uint32_t many = (uint32_t)v[a->number];
        if (many > 128) return 1;
        for (uint32_t k = 0; k < many; k++) if (guests(((uint64_t *)v[i])[k])) return 1;
    }
    bridge_current = t;
    if (__builtin_expect(n->quiet == QUIET_ENDS, 0)) __atomic_store_n(&quiet_over, 1, __ATOMIC_RELAXED);
    calls_drawn(n, v[0]);
    Crossing crossing;
    int matters = calls_matter(n->call);
    if (matters) calls_begin(&crossing, n, v);
    // The switch and back takes longer than all else here. It is there for calls of the program's functions, which a quiet function makes none
    // of. If one did, ARM64EC code would run without its TEB until it calls something, see on_fault.
    int quiet = mast_ec_here && n->quiet == QUIET && !__atomic_load_n(&quiet_over, __ATOMIC_RELAXED), side = quiet ? 0 : mast_ec_to(EC_OUTSIDE);
    uint64_t result = ((uint64_t (*)(uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t))n->function)(v[0], v[1], v[2], v[3], v[4], v[5], v[6], v[7]);
    if (!quiet) mast_ec_back(side);
    if (matters) calls_end(&crossing, v);
    if (doors_in) result = door_out(result);
    FIELD(t, RAX) = types->result == 'i' || types->result == 'I' ? (uint32_t)result : result;
    return 0;
}
#endif
// The function of this number. The runtime's lock is held as this begins and as it ends.
uint64_t mast_native(uint64_t t, uint32_t number) {
    Native *n = native(number);
    if (!n) { FIELD(t, RAX) = 0; return 0; }
    if (__builtin_expect(mast_tape, 0)) mast_tape_engine(n->name);
    if (__builtin_expect(bridge_narrow, 0)) return mast_native_narrow(t, n, 1);
    return call_native(t, n, 1);
}
// The same without the lock, for mast_direct: all that a call needs is the thread's own, the tables', which have a lock, or a
// native that never changes once it has a number. Not 0 if `mast_native` is to do it, and nothing was done.
uint64_t mast_native_free(uint64_t t, uint32_t number) {
    Native *n = native(number);
    if (!n) return 1;
    if (__builtin_expect(bridge_narrow, 0)) return mast_native_narrow(t, n, 0);
#ifndef MAST_IOS
    if (n->types->direct && !call_direct(t, n)) return 0;
#endif
    return call_native(t, n, 0);
}

static void stub_at(uint8_t *at, uint32_t number) {
    uint32_t value = number | NATIVE_BIT;
    memcpy(at, "\x4c\x8b\xd1\xb8", 4);
    memcpy(at + 4, &value, 4);
    memcpy(at + 8, INTO, 8);
}
// The guest's stub of a native function: mov r10, rcx; mov eax, number; syscall; ret. The runtime's lock is held.
static uint64_t stub_of(uint64_t t, uint32_t number) {
    static uint64_t block, used;
    Native *n = native(number);
    if (!n) return 0;
    if (DOORED) {
        mast_runtime_unlock();
        stubs_ahead();
        mast_runtime_lock();
        return arm_stub(number);
    }
    if (n->stub) return n->stub;
#ifndef MAST_IOS
    if (n->call >= CALL_SETS) {
        mast_runtime_unlock();
        calls_ahead();
        mast_runtime_lock();
        if (n->stub) return n->stub;
        uint8_t *room = calls_room(n);
        if (room) { stub_at(room + calls_before_stub(room, n, number), number); n->stub = (uint64_t)room; return n->stub; }
    }
#endif
    if (!block || used == 0x10000) {
        block = mast_bridge_ask(t, ASK_STUBS, 0, 0, 0, 0);
        used = 0;
        if (!block) return 0;
    }
    uint8_t *at = (uint8_t *)(block + used);
    stub_at(at, number);
    used += 16;
    n->stub = (uint64_t)at;
    __atomic_store_n(&n->back, n->stub + 10, __ATOMIC_RELEASE);
    return n->stub;
}
#if defined(__arm64__) && !defined(MAST_IOS)
// The same for ARM64EC code, which has a native function's own address from a vtable, and knows no translated code that stands for it: where
// the system call of its stub returns to, and its number. 0 if no call came there yet, which `fetch` finds out about, and for a setter or a draw
// of Direct3D 11: what stands before the stub of one often saves the call, and that is x86-64 code.
// A function keeps its number for good, and so a place in `met` is right for its function, whoever wrote it.
uint64_t mast_native_at(uint64_t function, uint32_t *number) {
    enum { PLACES = 4096 };
    static uint32_t met[PLACES];
    uint32_t *place = &met[(function >> 2 ^ function >> 14) & (PLACES - 1)], known = __atomic_load_n(place, __ATOMIC_ACQUIRE);
    Native *n = known ? native(known - 1) : NULL;
    if (!n || (uint64_t)n->function != function) {
        if (!function || function >> 47 || guests(function)) return 0;
        os_unfair_lock_lock(&tables);
        uint64_t *there = table_find(&by_function, function);
        known = there ? (uint32_t)*there : 0;
        os_unfair_lock_unlock(&tables);
        if (!known) return 0;
        n = native(known - 1);
        __atomic_store_n(place, known, __ATOMIC_RELEASE);
    }
    *number = known - 1 | NATIVE_BIT;
    return __atomic_load_n(&n->back, __ATOMIC_ACQUIRE);
}
// Whether a function may take the short way, with what call_direct would see to as EC_SHORT_, plus 1 << 31. A quiet function calls nothing of the
// program's and changes nothing of a Direct3D 11 context.
uint32_t mast_native_short(uint32_t number) {
    const Native *n = native(number & ~NATIVE_BIT);
    if (!n || !n->types->direct || n->quiet != QUIET || n->types->count > 8) return 0;
    uint32_t how = 1u << 31 | (n->types->count > 4 ? EC_SHORT_STACK : 0) | (n->types->result == 'i' || n->types->result == 'I' ? EC_SHORT_WORD : 0);
    for (int i = 0; i < n->types->count; i++) {
        if (n->types->a[i].structure) return 0;
        if (n->types->a[i].kind == 'O') { if (i != 1) return 0; how |= EC_SHORT_OBJECT; }
    }
    return how;
}
#endif

// Whether `newer` has all the methods of `of`, the same ones first, and more.
static int extends(const mbi_interface *newer, const mbi_interface *of) {
    if (newer->method_count <= of->method_count || as_windows(newer) != as_windows(of)) return 0;
    for (uint32_t i = 0; i < of->method_count; i++) if (strcmp(newer->methods[i].name, of->methods[i].name)) return 0;
    return 1;
}
// Reads eight bytes of native memory, or says that they aren't there.
static int peeked(uint64_t at, uint64_t *to) {
    mach_vm_size_t n = 0;
    return !(at & 7) && at >> 47 == 0 && !guests(at) && mach_vm_read_overwrite(mach_task_self(), at, 8, (mach_vm_address_t)to, &n) == KERN_SUCCESS && n == 8;
}
// A program may call a method of a newer interface on an object that it knows by an older one without asking for the newer:
// on Windows both are the same object. The object, the first argument, says itself whether they are here too.
static int see_newer(uint64_t t, uint64_t at) {
    uint64_t object = FIELD(t, RCX), vtable, method;
    if (bridge_narrow || !object || !peeked(object, &vtable)) return 0;
    uint32_t slot = 0;
    os_unfair_lock_lock(&tables);
    uint64_t *written = table_find(&table_before, vtable), *before = written ? (uint64_t *)*written : NULL;
    os_unfair_lock_unlock(&tables);
    while (slot < 256 && peeked(vtable + 8 * slot, &method) && method != at && !(before && before[slot] == at)) slot++;
    if (slot == 256 || (method != at && !(before && before[slot] == at))) return 0;
    // Of what is known as IUnknown alone, as a source of Media Foundation's resolver is, that is nearly every interface there is.
    const mbi_interface **newer = NULL;
    size_t count = 0;
    os_unfair_lock_lock(&tables);
    newer = malloc((interface_room + 1) * sizeof *newer);
    const mbi_interface *known[32];
    int all = 0;
    for (size_t i = 0; i < interface_room && all < 32; i++) if (interfaces[i] && table_find(&by_vtable, pair(vtable, (uint64_t)interfaces[i]))) known[all++] = interfaces[i];
    for (size_t k = 0; newer && k < interface_room; k++) {
        if (!interfaces[k] || interfaces[k]->method_count <= slot) continue;
        for (int i = 0; i < all; i++) if (extends(interfaces[k], known[i])) { newer[count++] = interfaces[k]; break; }
    }
    os_unfair_lock_unlock(&tables);
    int seen = 0;
    mast_runtime_unlock();
    int side = mast_ec_to(EC_OUTSIDE);
    for (size_t i = 0; i < count && !seen; i++) {
        void *it = NULL;
        // IUnknown's: QueryInterface 0 and Release 2.
        if (((int32_t (*)(uint64_t, const uint8_t *, void **))((void **)vtable)[0])(object, newer[i]->iid, &it) < 0 || !it) continue;
        if ((uint64_t)it == object) { see_object(object, newer[i], NULL); seen = 1; }
        ((uint32_t (*)(void *))(*(void ***)it)[2])(it);
    }
    mast_ec_back(side);
    free(newer);
    mast_runtime_lock();
    return seen;
}

// Whether a native object has an interface, and as itself.
static int is_itself(uint64_t object, const mbi_interface *of) {
    void *it = NULL, **vtable = *(void ***)object;
#if defined(__x86_64__)
    if (as_windows(of)) {
        if (((int32_t (__attribute__((ms_abi)) *)(uint64_t, const uint8_t *, void **))vtable[0])(object, of->iid, &it) < 0 || !it) return 0;
        ((uint32_t (__attribute__((ms_abi)) *)(void *))(*(void ***)it)[2])(it);
        return (uint64_t)it == object;
    }
#endif
    if (((int32_t (*)(uint64_t, const uint8_t *, void **))vtable[0])(object, of->iid, &it) < 0 || !it) return 0;
    ((uint32_t (*)(void *))(*(void ***)it)[2])(it);
    return (uint64_t)it == object;
}

// The same for an ARM64 program, as soon as an object is known: all newer interfaces that it has as itself.
static void see_newer_ones(uint64_t object, uint64_t vtable, uint32_t count) {
    enum { MOST = 32 };
    const mbi_interface *newer[MOST], *of = NULL;
    int found = 0;
    os_unfair_lock_lock(&tables);
    for (size_t i = 0; i < interface_room && !of; i++)
        if (interfaces[i] && interfaces[i]->method_count == count && table_find(&by_vtable, pair(vtable, (uint64_t)interfaces[i]))) of = interfaces[i];
    for (size_t k = 0; of && count > 3 && k < interface_room && found < MOST; k++)
        if (interfaces[k] && extends(interfaces[k], of) && !table_find(&by_vtable, pair(vtable, (uint64_t)interfaces[k]))) newer[found++] = interfaces[k];
    os_unfair_lock_unlock(&tables);
    for (int i = 0; i < found; i++) {
        if (is_itself(object, newer[i])) see_object(object, newer[i], NULL);
    }
}

// For a 32-bit program, whose vtables are Mast's: the interface with the most methods that begins as `of`, has the method `slot`, and
// that the object has as itself.
const mbi_interface *bridge_longer(uint64_t object, const mbi_interface *of, uint32_t slot) {
    os_unfair_lock_lock(&tables);
    const mbi_interface **longer = malloc((interface_count + 1) * sizeof *longer), *found = NULL;
    size_t count = 0;
    for (size_t k = 0; longer && k < interface_room; k++) if (interfaces[k] && interfaces[k]->method_count > slot && extends(interfaces[k], of)) longer[count++] = interfaces[k];
    os_unfair_lock_unlock(&tables);
    for (size_t i = 0; i < count; i++)
        if ((!found || longer[i]->method_count > found->method_count) && is_itself(object, longer[i])) found = longer[i];
    free(longer);
    return found;
}

static uint64_t fetch(uint64_t t, uint64_t at) {
    if (guests(at)) return 0;
    // A function of its own that a bridge gave back as it got it.
    uint64_t own = door_out(at);
    if (own != at) return own;
    if (mast_tape) mast_tape_engine(NULL);
    os_unfair_lock_lock(&tables);
    uint64_t *there = table_find(&by_function, at);
    uint32_t number = there ? (uint32_t)*there : 0;
    os_unfair_lock_unlock(&tables);
    if (number) return stub_of(t, number - 1);
    uint64_t vtable;
    if (!bridge_narrow && FIELD(t, RCX) && peeked(FIELD(t, RCX), &vtable) && (number = see_patched(vtable, at))) return stub_of(t, number - 1);
    if (see_newer(t, at)) {
        os_unfair_lock_lock(&tables);
        there = table_find(&by_function, at);
        number = there ? (uint32_t)*there : 0;
        os_unfair_lock_unlock(&tables);
        if (number) return stub_of(t, number - 1);
    }
    Dl_info info;
    int told = snprintf(bridge_unknown, sizeof bridge_unknown, "%#llx", (unsigned long long)at);
    if (dladdr((void *)at, &info) && info.dli_fname)
        told += snprintf(bridge_unknown + told, sizeof bridge_unknown - told, "  %s + %06llx  %s", info.dli_fname, (unsigned long long)(at - (uint64_t)info.dli_fbase), info.dli_sname ? info.dli_sname : "");
    if (!bridge_narrow) {
        // Whose method it is, as far as the first argument says.
        uint64_t object = FIELD(t, RCX), vtable = 0, method = 0;
        int known = 0, slot = -1, its = object && !(object & 7) && (guests(object) ? (page_of(object) & PAGE_READ) != 0 : peeked(object, &vtable));
        if (its) {
            if (guests(object)) vtable = *(uint64_t *)object;
            for (int i = 0; i < 256 && slot < 0; i++) {
                uint64_t from = vtable + 8 * (uint64_t)i;
                if (guests(from) ? !(page_of(from) & PAGE_READ) : !peeked(from, &method)) break;
                if (guests(from)) method = *(uint64_t *)from;
                if (method == at) slot = i;
            }
            for (size_t i = 0; i < interface_room; i++) if (interfaces[i] && table_find(&by_vtable, pair(vtable, (uint64_t)interfaces[i]))) known++;
        }
        if (told < (int)sizeof bridge_unknown) snprintf(bridge_unknown + told, sizeof bridge_unknown - told, "\n%#llx  %s, with the table %#llx, %s, known for %d interfaces, method %d", (unsigned long long)object, guests(object) ? "the program's object" : "a bridge's object", (unsigned long long)vtable, guests(vtable) ? "the program's" : "a bridge's", known, slot);
        bridge_say("the first argument is %#llx, %s, its table %#llx, %s, which is known for %d interfaces, and this is its method %d", (unsigned long long)object, guests(object) ? "the program's" : "a bridge's",
            (unsigned long long)vtable, guests(vtable) ? "the program's" : "a bridge's", known, slot);
    }
    if (dladdr((void *)at, &info) && info.dli_fname)
        bridge_say("the program calls a function that its bridge doesn't describe: at 0x%llx, by %s, of %s", (unsigned long long)(at - (uint64_t)info.dli_fbase), info.dli_sname ? info.dli_sname : "none with a name", info.dli_fname);
    return 0;
}

static const void *own_image, *main_image;
// Zeros that take no memory before they are written: calloc writes pieces of this size whole.
static void *nothing(size_t size) {
    void *p = mmap(NULL, size, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON, -1, 0);
#ifdef MAST_IOS
    if (p != MAP_FAILED) mast_ios_keep_map(p, size);
#endif
    return p == MAP_FAILED ? calloc(1, size) : p;
}
static void mark(uint64_t at, uint64_t end, uint8_t rights) {
    const uint64_t from __unused = at & ~0xFFFull;
    for (at &= ~0xFFFull; at < end; at += 4096) {
        if (guests(at) || at >> 47) continue;
        if (!bridge_pages[at >> 32]) bridge_pages[at >> 32] = nothing(0x100000);
        uint8_t *p = &bridge_pages[at >> 32][at >> 12 & 0xFFFFF];
        *p = rights ? *p | rights : 0;
    }
#if !defined(__x86_64__)
    // Translated code looks at a table of its own first, which is made from this one. The call wants that and the program's kind.
    static uint8_t like_a_thread[CPU_NARROW + 8];
    FIELD(like_a_thread, CPU_PAGES) = (uint64_t)bridge_pages;
    FIELD(like_a_thread, CPU_NARROW) = (uint64_t)bridge_narrow;
    if (!bridge_arm && end > from) x86_plain((uint64_t *)like_a_thread, from, end - from);
#endif
}

// Whether the guest may use memory of the Mac's: what malloc and Metal gave, stacks, and what images hold. Mast's own
// images aren't it.
static uint64_t touch(uint64_t at, uint64_t write) {
    if (!bridge_pages || guests(at) || at < 0x100000000 || at >> 47) return 0;
    mach_vm_address_t start = at;
    mach_vm_size_t size = 0;
    vm_region_extended_info_data_t what;
    vm_region_basic_info_data_64_t basic;
    mach_msg_type_number_t count = VM_REGION_EXTENDED_INFO_COUNT;
    mach_port_t object;
    if (mach_vm_region(mach_task_self(), &start, &size, VM_REGION_EXTENDED_INFO, (vm_region_info_t)&what, &count, &object) || start > at) return 0;
    count = VM_REGION_BASIC_INFO_COUNT_64;
    if (mach_vm_region(mach_task_self(), &start, &size, VM_REGION_BASIC_INFO_64, (vm_region_info_t)&basic, &count, &object) || start > at) return 0;
    if (!(basic.protection & VM_PROT_READ) || (write && !(basic.protection & VM_PROT_WRITE))) return 0;
    int fine = (what.user_tag >= VM_MEMORY_MALLOC && what.user_tag <= VM_MEMORY_MALLOC_MEDIUM) || what.user_tag == VM_MEMORY_STACK
        || what.user_tag == VM_MEMORY_IOACCELERATOR || what.user_tag == VM_MEMORY_IOSURFACE || what.user_tag == VM_MEMORY_IOKIT;
    if (!fine) {
        Dl_info info;
        fine = dladdr((void *)at, &info) && info.dli_fbase && info.dli_fbase != own_image && info.dli_fbase != main_image;
        // An image's region may run on into another's: only the page itself is known.
        if (fine) { start = at & ~0xFFFull; size = 4096; }
    }
    if (!fine) return 0;
    mark(start, start + size, basic.protection & VM_PROT_WRITE ? PAGE_READ | PAGE_WRITE : PAGE_READ);
    return 1;
}

// From native code to the guest.

static uint64_t attach(void);

// Takes a call of the Mac's convention to a guest function, and puts what it gives into registers[0] and [8].
// registers[16] is where the caller's arguments on the stack are.
void bridge_values(const Types *types, const uint64_t *registers, uint64_t *values, uint64_t (*wholes)[4]) {
    const uint8_t *stack = (const uint8_t *)registers[16];
    if (!types) memcpy(values, registers, 64);
#if defined(__x86_64__)
    if (types && types->windows) {
        // rcx, rdx, r8 and r9 among those of the Mac's convention.
        static const uint8_t place[4] = { 3, 2, 4, 5 };
        for (int i = 0; i < types->count; i++) {
            const Argument *a = &types->a[i];
            values[i] = a->where == 2 ? *(const uint64_t *)(stack + a->at) : registers[a->where == 1 ? 8 + a->at : place[a->at]];
        }
        return;
    }
#endif
    for (int i = 0; types && i < types->count; i++) {
        const Argument *a = &types->a[i];
        const uint8_t *from = a->where == 2 ? stack + a->at : (const uint8_t *)&registers[a->where == 1 ? 8 + a->at : a->at];
        uint64_t v = 0;
        switch (a->kind) {
        case 'b': case 'B': memcpy(&v, from, 1); break;
        case 'h': case 'H': memcpy(&v, from, 2); break;
        case 'i': case 'I': case 'f': memcpy(&v, from, 4); break;
        case 's': case 'F': case 'D': {
            uint64_t *whole = memset(wholes[i], 0, 32);
            int each = a->kind == 'F' ? 4 : 8, size = a->kind == 's' ? a->size : each * a->size;
#if defined(__x86_64__)
            // The caller's own copy, which the function may write to there too.
            if (a->kind == 's' && size > 16) { v = (uint64_t)from; break; }
            if (1) memcpy(whole, from, size);
#else
            if (a->kind == 's' && size > 16) { memcpy(&v, from, 8); break; }
            if (a->kind == 's' || a->where == 2) memcpy(whole, from, size);
#endif
            else for (int k = 0; k < a->size; k++) memcpy((char *)whole + each * k, &registers[8 + a->at + k], each);
            v = size == 1 || size == 2 || size == 4 || size == 8 ? whole[0] : (uint64_t)whole;
            break;
        }
        default: memcpy(&v, from, 8);
        }
        values[i] = v;
    }
}
// Calls a function of an ARM64 program's with the first arguments as they are in registers, x0 to x7 and d0 to d7, and
// `words` more of its stack. The runtime's lock is held.
static uint64_t arm_call(uint64_t t, uint64_t function, const uint64_t *registers, const uint64_t *stack, uint32_t words) {
    uint64_t values[16] = {0};
    if (words > 8) { bridge_say("a bridge called a function of the program's with more than 8 arguments on the stack"); words = 8; }
    memcpy(values, registers, 64);
    memcpy(values + 8, stack, 8 * words);
    for (int i = 0; i < 8; i++) {
        uint64_t at = i < 4 ? XMM0 + 16 * i : A_V + 16 * i;
        FIELD(t, at) = registers[8 + i];
        FIELD(t, at + 8) = 0;
    }
    return mast_bridge_ask(t, ASK_CALL, function, (uint64_t)values, 8 + words, 0);
}
// Whether there is memory at an address that may be no address at all.
static int is_there(uint64_t at) {
    uint64_t word;
    return guests(at) ? (page_of(at) & PAGE_READ) != 0 : peeked(at & ~7ull, &word);
}
static int is_object(uint64_t at) {
    uint64_t vtable;
    return !(at & 7) && (guests(at) || (peeked(at, &vtable) && is_there(vtable)));
}
// Objects that a function of the program's gave: native code calls their methods next. `unsure`: the function may have been called as one with
// other types, whose arguments are anything.
static void see_given(const Types *types, const uint64_t *values, uint64_t result, int unsure) {
    if (!types->after || (types->result == 'i' && (int32_t)result < 0)) return;
    uint64_t last = 0;
    for (int i = 0; i < types->count; i++) {
        char kind = types->a[i].kind;
        if (unsure && strchr("qQo{", kind) && !is_there(values[i])) continue;
        if (kind == 'q') last = values[i];
        else if ((kind == 'o' || (kind == '{' && types->a[i].ref && types->a[i].way != 'i')) && values[i]) see_guest_object(*(uint64_t *)values[i], types->a[i].ref, types->scope);
        else if (kind == 'Q' && values[i] && last) see_guest_object(*(uint64_t *)values[i], asked_for((const uint8_t *)last, types), types->scope);
    }
}
#ifdef MAST_IOS
// How many objects {in:NAME*...}, {out:NAME*...} or {io:NAME*...} of an interface has, for a function of the program's.
static uint64_t objects_in(const Argument *a, const uint64_t *values) {
    return a->counted == '*' ? (uint32_t)values[a->number] : a->counted == '=' ? a->number : a->counted == '@' ? (values[a->number] ? *(uint32_t *)values[a->number] : 0) : 1;
}
static int has_objects(const Argument *a, uint64_t value, int unsure) { return a->kind == '{' && a->ref && value && (!unsure || is_there(value)); }
// What a bridge gives a function of the program's: its own objects and functions as they are, and no faces or doors. Arrays go to `room` for
// the time of the call, as they are the bridge's.
#define ROOM_OF_OBJECTS 64
static void to_program(const Types *types, uint64_t *values, uint64_t *room, int unsure) {
    uint64_t used = 0;
    for (int i = 0; i < types->count; i++) {
        const Argument *a = &types->a[i];
        if (a->kind == 'O' || a->kind == 'c') values[i] = BEHIND(values[i]);
        if (a->kind == 'O' && (!unsure || is_object(values[i]))) see_object(values[i], a->ref, types->scope);
        if (a->way == 'o' || !has_objects(a, values[i], unsure)) continue;
        uint64_t n = objects_in(a, values), *from = (uint64_t *)values[i], *to = a->way == 'b' ? from : room + used;
        if (to != from && n > ROOM_OF_OBJECTS - used) { bridge_say("a bridge gave the program more than %d objects at once", ROOM_OF_OBJECTS); continue; }
        for (uint64_t k = 0; k < n; k++) { to[k] = BEHIND(from[k]); if (!unsure || is_object(to[k])) see_object(to[k], a->ref, types->scope); }
        if (to != from) used += n;
        values[i] = (uint64_t)to;
    }
}
// What the program's function gave: see_given has seen the first of each, and native code gets the faces of all.
static void from_program(const Types *types, const uint64_t *values, uint64_t result, int unsure) {
    if (!types->after || (types->result == 'i' && (int32_t)result < 0)) return;
    for (int i = 0; i < types->count; i++) {
        const Argument *a = &types->a[i];
        if ((a->kind == 'o' || a->kind == 'Q') && (!unsure || is_there(values[i]))) face_there((uint64_t *)values[i]);
        if (a->way == 'i' || !has_objects(a, values[i], unsure)) continue;
        uint64_t n = objects_in(a, values), *at = (uint64_t *)values[i];
        for (uint64_t k = 0; k < n; k++) { see_guest_object(at[k], a->ref, types->scope); face_there(&at[k]); }
    }
}
#endif
static void from_native(uint64_t function, uint64_t *registers) {
    uint64_t t = bridge_current;
    os_unfair_lock_lock(&tables);
    uint64_t *there = table_find(&by_guest, function);
    // One that it hooked a method with, see BRIDGE_TABLE.
    if (!there && known_count && !bridge_narrow) { see_hooks(0, ~0ull); there = table_find(&by_guest, function); }
    const Types *types = there ? (const Types *)*there : NULL;
    int unsure = 0;
    if (there && !bridge_narrow && table_find(&guest_shared, function)) {
        // The object that it is called for says which of them it is.
        uint64_t object = registers[0];
#if defined(__x86_64__)
        if (types->windows) object = registers[3];
#endif
        uint64_t *method = !(object & 7) && guests(object) && page_of(object) & PAGE_READ ? table_find(&by_method, pair(*(uint64_t *)object, function)) : NULL;
        if (method) types = (const Types *)(*method & ~1ull);
        unsure = !method || *method & 1;
    }
    os_unfair_lock_unlock(&tables);
    uint64_t values[MOST_ARGUMENTS], wholes[MOST_ARGUMENTS][4], reals[4];
    int count = types ? types->count : 8;
    bridge_values(types, registers, values, wholes);
    if (bridge_narrow) {
        if (!types) bridge_say("a bridge called a function of the program's without types, at 0x%llx", function);
        Result r = narrow_call((uint32_t)function, types, values);
        registers[0] = r.whole;
        registers[8] = r.real;
        return;
    }
#ifdef MAST_IOS
    uint64_t objects[ROOM_OF_OBJECTS];
    if (types) to_program(types, values, objects, unsure);
#else
    for (int i = 0; types && i < count; i++) if (types->a[i].kind == 'O' && (!unsure || is_object(values[i]))) see_object(values[i], types->a[i].ref, types->scope);
#endif
    if (count > 16) bridge_say("a bridge called a function of the program's with more than 16 arguments");
    for (int i = 0; i < 4 && i < count; i++) reals[i] = values[i];
    uint64_t stack[MOST_ARGUMENTS * 4 + 1] = {0}, result;
    if (bridge_arm)
        for (int i = 0; types && i < count; i++) {
            const Argument *a = &types->a[i];
            if (a->where != 2) { if (a->kind == 'c') registers[a->at] = values[i]; continue; }
            int whole = a->kind == 's' && a->size <= 16 ? a->size : a->kind == 'F' ? 4 * a->size : a->kind == 'D' ? 8 * a->size : 0;
            if (whole) memcpy(&stack[a->far / 8], (const char *)registers[16] + a->at, whole); else stack[a->far / 8] = values[i];
        }
    mast_runtime_lock();
    if (bridge_arm) result = arm_call(t, function, registers, stack, types ? types->far / 8 : 0);
    else {
        for (int i = 0; types && i < 4 && i < count; i++) { FIELD(t, XMM0 + 16 * i) = reals[i]; FIELD(t, XMM0 + 16 * i + 8) = 0; }
        result = mast_bridge_ask(t, ASK_CALL, function, (uint64_t)values, count, 0);
    }
    uint64_t real = FIELD(t, XMM0);
    mast_runtime_unlock();
    bridge_current = t;
    if (types) see_given(types, values, result, unsure);
#ifdef MAST_IOS
    if (types) from_program(types, values, result, unsure);
#endif
    if (types)
        switch (types->result) {
        case 'b': result = (uint32_t)(int32_t)(int8_t)result; break;
        case 'B': result = (uint8_t)result; break;
        case 'h': result = (uint32_t)(int32_t)(int16_t)result; break;
        case 'H': result = (uint16_t)result; break;
        case 'O': see_guest_object(result, types->result_ref, types->scope); result = FACE(result); break;
        }
    registers[0] = result;
    registers[8] = real;
}

typedef struct { uint64_t function, *registers; } Entering;
static __thread void *big_stack;     // of a native thread that has records
static void on_big_stack(void (*function)(void *), void *argument);
#define BIG_STACK 0x2000000
static void entered(void *at) { Entering *e = at; from_native(e->function, e->registers); }

// From mast_guest_entry. A thread of Mast's has a stack that is large enough for the runtime, and any other gets one.
void mast_from_native(uint64_t function, uint64_t *registers) {
    Entering e = { function, registers };
    if (!bridge_enter(entered, &e)) registers[0] = 0;
}
// On a guest's thread, or when this is that stack already, it is a plain call.
static void on_big_stack(void (*function)(void *), void *argument) {
    uint64_t here = (uint64_t)__builtin_frame_address(0);
    int side = mast_ec_to(EC_INSIDE);
    if (!big_stack || (here >= (uint64_t)big_stack && here < (uint64_t)big_stack + BIG_STACK)) function(argument);
    else mast_on_stack((char *)big_stack + BIG_STACK - 64, function, argument);
    mast_ec_back(side);
}

#ifdef MAST_IOS
// The next program is in the same process, where a native thread may still have records of the last one's. None begins as a program ends.
static void forget_last(void);
int bridge_enter(void (*function)(void *), void *argument) {
    if (!mast_ios_visit()) return 0;
    forget_last();
    int there = attach() != 0;
    if (there) on_big_stack(function, argument);
    mast_ios_leave();
    return there;
}
#else
int bridge_enter(void (*function)(void *), void *argument) {
    if (!attach()) return 0;
    on_big_stack(function, argument);
    return 1;
}
#endif

static void begin_thread(void *unused) {
    (void)unused;
    mast_runtime_lock();
    mast_bridge_ask(bridge_current, ASK_THREAD_BEGIN, 0, 0, 0, 0);
    mast_runtime_unlock();
}
static void end_thread(void *unused) {
    (void)unused;
    mast_runtime_lock();
    mast_bridge_ask(bridge_current, ASK_THREAD_END, 0, 0, 0, 0);
    mast_runtime_unlock();
}
// The key's value has both, since the thread's own variables may be gone as the thread ends.
#ifdef MAST_IOS
typedef struct { uint64_t t; void *stack; int program; } Attached;
static void forget_last(void) {
    Attached *a = big_stack ? pthread_getspecific(attached_key) : NULL;
    if (!a || a->program == mast_ios_program()) return;
    pthread_setspecific(attached_key, NULL);
    munmap(a->stack, BIG_STACK);
    free(a);
    big_stack = NULL;
    bridge_current = 0;
}
#else
typedef struct { uint64_t t; void *stack; } Attached;
#endif
static void detached(void *value) {
    Attached *a = value;
    if (!a) return;
    pthread_setspecific(attached_key, NULL);
    bridge_current = a->t;
    big_stack = a->stack;
    // The runtime ends the threads that still wait as the process ends, with pthread_exit from their large stack. That
    // is the stack that this runs on then, and it stays.
    uint64_t here = (uint64_t)__builtin_frame_address(0);
    if (here >= (uint64_t)a->stack && here < (uint64_t)a->stack + BIG_STACK) return;
    mast_ec_back(EC_INSIDE);
#ifdef MAST_IOS
    if (mast_ios_visit()) {
        if (a->program == mast_ios_program()) mast_on_stack((char *)a->stack + BIG_STACK - 64, end_thread, NULL);
        mast_ios_leave();
    }
#else
    mast_on_stack((char *)a->stack + BIG_STACK - 64, end_thread, NULL);
#endif
    munmap(a->stack, BIG_STACK);
    free(a);
    big_stack = NULL;
    bridge_current = 0;
}
// The records of this thread. A native thread gets some, a stack for the runtime, and x86's memory ordering.
static uint64_t attach(void) {
    if (bridge_current) return bridge_current;
    // Marked as a stack: a bridge that is called on it lends the guest what it has there, see touch().
    void *stack = mmap(NULL, BIG_STACK, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON | MAP_NORESERVE, VM_MAKE_TAG(VM_MEMORY_STACK), 0);
    if (stack == MAP_FAILED) return 0;
#if !defined(__x86_64__)
    if (thread_set_x86_64_compat(1)) { munmap(stack, BIG_STACK); bridge_say("a native thread can't have the memory ordering of x86"); return 0; }
#endif
    mast_runtime_lock();
    uint64_t t = mast_bridge_ask(service, ASK_THREAD, 0, 0, 0, 0);
    mast_runtime_unlock();
    if (!t) { munmap(stack, BIG_STACK); return 0; }
    big_stack = stack;
    bridge_current = t;
    Attached *a = malloc(sizeof *a);
    *a = (Attached){ t, stack };
#ifdef MAST_IOS
    a->program = mast_ios_program();
#endif
    pthread_setspecific(attached_key, a);
    on_big_stack(begin_thread, NULL);
    return t;
}

#if !defined(__x86_64__) && !defined(MAST_IOS)    // host/intel/signals.c has the handlers there, and iOS's native code never jumps to the guest's
// Native code jumped to an address of the guest's, whose pages the Mac can't run: it goes on in mast_guest_entry. Any
// other fault ends the process as it would without this.
static struct sigaction before_segv, before_bus;
static void on_fault(int number, siginfo_t *info, void *context) {
    ucontext_t *u = context;
    if (x86_fault(context) || (bridge_arm ? mast_arm_signal(number, info, context) : mast_ec_signal(number, info, context))) return;
    uint64_t pc = arm_thread_state64_get_pc(u->uc_mcontext->__ss);
    // An ARM64 program's function that native code called by its own address runs as native code does, without a TEB. The
    // first stub that it calls can't find its way then, and goes it from here, see _mast_arm_entry.
    if (bridge_arm && guests(pc) && (uint64_t)info->si_addr == TEB_ENTRY && *(uint32_t *)pc == 0xF94F8250) {
        u->uc_mcontext->__ss.__x[16] = pc;
        arm_thread_state64_set_pc_fptr(u->uc_mcontext->__ss, mast_guest_entry);
        return;
    }
#if defined(__arm64__) && !defined(MAST_IOS)
    // The same of an ARM64EC function, on a thread that the Mac had before the process had such code: for others see mast_ec_side. It calls
    // other code by a helper.
    if (pc == (uint64_t)mast_ec_call && (uint64_t)info->si_addr == EC_TEB_THREAD) {
        arm_thread_state64_set_pc_fptr(u->uc_mcontext->__ss, mast_ec_from_native);
        return;
    }
#endif
    // Where a program has ARM64 code it may be such a function itself that wants its TEB, which is no jump.
    if (guests(pc) && (page_of(pc) & PAGE_EXECUTE || mast_ec_at(pc)) && (!(bridge_arm || mast_ec_here) || (uint64_t)info->si_addr == pc)) {
        u->uc_mcontext->__ss.__x[16] = pc;
        arm_thread_state64_set_pc_fptr(u->uc_mcontext->__ss, mast_guest_entry);
        return;
    }
#if defined(__arm64__) && !defined(MAST_IOS)
    if (!guests(pc) && (uint64_t)info->si_addr == pc && mast_ec_bound()) {
        u->uc_mcontext->__ss.__x[16] = pc;
        arm_thread_state64_set_pc_fptr(u->uc_mcontext->__ss, mast_ec_free);
        return;
    }
#endif
    char line[256];
    Dl_info at = {0};
    dladdr((void *)pc, &at);
    // The Linux half's own, whose system calls find out so that an address isn't there.
    const struct sigaction *before = number == SIGBUS ? &before_bus : &before_segv;
    if (before->sa_flags & SA_SIGINFO && at.dli_fname && strstr(at.dli_fname, "/libmast-linux.dylib")) { before->sa_sigaction(number, info, context); return; }
    int n = snprintf(line, sizeof line, "mast: native code used memory that isn't there: address 0x%llx, at %s+0x%llx of %s\n",
                     (uint64_t)info->si_addr, at.dli_sname ? at.dli_sname : "?", at.dli_saddr ? pc - (uint64_t)at.dli_saddr : pc,
                     at.dli_fname ? at.dli_fname : "no image");
    write(2, line, n < (int)sizeof line ? n : (int)sizeof line);
    signal(number, SIG_DFL);
}
#endif

// What Mast provides.

typedef struct { uint64_t t, what, a, b, c, d, result; } Asking;
static void asked(void *at) {
    Asking *q = at;
    int side = mast_ec_to(EC_INSIDE);
    mast_runtime_lock();
    q->result = mast_bridge_ask(q->t, q->what, q->a, q->b, q->c, q->d);
    mast_runtime_unlock();
    mast_ec_back(side);
}
// Whether this thread's own stack is too small for the runtime: the Mac gives a thread half a megabyte.
static int small_stack(void) {
    static __thread int known;
    if (!known) known = pthread_get_stacksize_np(pthread_self()) < 0x400000 ? 2 : 1;
    return known == 2;
}
// A thread without records borrows those of the bridges, and if need be their stack, one at a time.
static uint64_t ask(uint64_t what, uint64_t a, uint64_t b, uint64_t c, uint64_t d) {
    static pthread_mutex_t borrowed = PTHREAD_MUTEX_INITIALIZER;
    static char *stack;
    Asking q = { bridge_current ? bridge_current : service, what, a, b, c, d, 0 };
    if (bridge_current) { on_big_stack(asked, &q); return q.result; }
    if (!small_stack()) { asked(&q); return q.result; }
    uint64_t here = (uint64_t)__builtin_frame_address(0);
    if (stack && here >= (uint64_t)stack && here < (uint64_t)stack + BIG_STACK) { asked(&q); return q.result; }
    pthread_mutex_lock(&borrowed);
    if (!stack) {
        void *new = mmap(NULL, BIG_STACK, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON | MAP_NORESERVE, -1, 0);
        if (new != MAP_FAILED) stack = new;
#ifdef MAST_IOS
        if (stack) mast_ios_keep_map(stack, BIG_STACK);
#endif
    }
    if (stack) mast_on_stack(stack + BIG_STACK - 64, asked, &q); else asked(&q);
    pthread_mutex_unlock(&borrowed);
    return q.result;
}
// For host/bridge-ui.m.
uint64_t mast_bridge_asks(uint64_t what, uint64_t a, uint64_t b, uint64_t c, uint64_t d) { return ask(what, a, b, c, d); }

static mbi_status host_read(mbi_addr from, void *to, size_t size) {
    if (!ask(ASK_READABLE, from, size, 1, 0)) return MBI_NO_ACCESS;
    memcpy(to, (const void *)from, size);
    return MBI_OK;
}
static mbi_status host_write(mbi_addr to, const void *from, size_t size) {
    if (!ask(ASK_READABLE, to, size, 2, 0)) return MBI_NO_ACCESS;
    memcpy((void *)to, from, size);
    return MBI_OK;
}
static void *host_map(mbi_addr at, size_t size, uint32_t access) { return ask(ASK_READABLE, at, size, access & 3, 0) ? (void *)bridge_far(at) : NULL; }
static mbi_status host_expose(const void *at, size_t size, uint32_t access) {
    if (guests((uint64_t)at) || !(access & 3)) return MBI_BAD_ARGUMENT;
    mast_runtime_lock();
    mark((uint64_t)at, (uint64_t)at + size, access & 3);
    mast_runtime_unlock();
    return MBI_OK;
}
static void host_conceal(const void *at, size_t size) {
    mast_runtime_lock();
    mark((uint64_t)at, (uint64_t)at + size, 0);
    mast_runtime_unlock();
}
static mbi_status host_allocate(size_t size, void **out) { *out = (void *)bridge_far(ask(ASK_ALLOCATE, size, 0, 0, 0)); return *out ? MBI_OK : MBI_NO_MEMORY; }
static void host_release(void *at) { ask(ASK_FREE, bridge_near((uint64_t)at), 0, 0, 0); }

// The bridge whose code called one of the services, by where it returns to.
static Bridge *caller(void *back) {
    Dl_info info;
    if (attaching) return attaching;
    if (!dladdr(back, &info)) return NULL;
    for (Bridge *b = bridges; b; b = b->next) if (b->image == info.dli_fbase) return b;
    return NULL;
}
#define CALLERS_SCOPE() scope_of(caller(__builtin_return_address(0)))
static Scope *scope_of(Bridge *b) {
    static Scope none;
    return b ? &b->scope : &none;
}
// The names of an interface's bridge. Several bridges describe IClassFactory and the like, and what one of those gives may be another
// bridge's, whose methods have structures and interfaces that only that one knows. `else_` is for Mast's own.
Scope *scope_home(const mbi_interface *of, Scope *else_) {
    Dl_info info;
    if (of && dladdr(of, &info)) for (Bridge *b = bridges; b; b = b->next) if (b->image == info.dli_fbase) return &b->scope;
    return else_;
}
#define KNOWN(type, name, asks) static type name(Scope *scope, const char *at, size_t length) { \
    type found = asks(scope, at, length); \
    for (Bridge *b = bridges; b && !found; b = b->next) if (&b->scope != scope) found = asks(&b->scope, at, length); \
    return found; }
KNOWN(const mbi_interface *, known_interface, scope_interface)
KNOWN(Structure *, known_structure, structure_named)
KNOWN(uint32_t, known_size, scope_size)
static mbi_status host_add_interfaces(const mbi_interface *of, size_t count) {
    Scope *scope = CALLERS_SCOPE();
    os_unfair_lock_lock(&tables);
    scope_interfaces(scope, of, count);
    for (size_t i = 0; i < count; i++) add_interface(&of[i]);
    os_unfair_lock_unlock(&tables);
    return MBI_OK;
}
static mbi_status host_expose_object(void *object, const mbi_interface *of) {
    object = (void *)BEHIND((uint64_t)object);
    if (!object || !of) return MBI_BAD_ARGUMENT;
    if (!bridge_narrow) see_object((uint64_t)object, of, CALLERS_SCOPE());
    return MBI_OK;
}
static mbi_addr for_program(void *function, const char *types, const void *const *refs, Scope *scope) {
    if (!function) return 0;
    function = (void *)BEHIND((uint64_t)function);
    if (guests((uint64_t)function)) return (uint64_t)function;
    if (bridge_narrow) return narrow_function_out((uint64_t)function, types, refs, scope);
    Dl_info info = {0};
    dladdr(function, &info);
    mast_runtime_lock();
    os_unfair_lock_lock(&tables);
    // A method of an object that the program has.
    if (is_door((uint64_t)function)) { os_unfair_lock_unlock(&tables); mast_runtime_unlock(); return (uint64_t)function; }
    uint32_t number = add_reached(function, types, refs, scope, info.dli_fname ? strrchr(info.dli_fname, '/') + 1 : NULL, info.dli_sname);
    os_unfair_lock_unlock(&tables);
    uint64_t at = number ? stub_of(bridge_current ? bridge_current : service, number - 1) : 0;
    mast_runtime_unlock();
    return at;
}
static mbi_addr host_function_for_program(void *function, const char *types, const void *const *refs) { return for_program(function, types, refs, CALLERS_SCOPE()); }
static const mbi_module *module_of(const Bridge *b, const char *name) {
    for (size_t i = 0; b->table && i < b->table->module_count; i++) if (same_name(b->table->modules[i].name, name)) return &b->table->modules[i];
    return NULL;
}
static mbi_addr host_export_for_program(const char *module, const char *name) {
    for (Bridge *b = bridges; b; b = b->next) {
        const mbi_module *m = module_of(b, module);
        for (size_t i = 0; m && i < m->export_count; i++)
            if (m->exports[i].name && !strcmp(m->exports[i].name, name)) return for_program(m->exports[i].function, m->exports[i].types, m->exports[i].refs, &b->scope);
    }
    return 0;
}
static mbi_status host_describe_program_function(mbi_addr function, const char *text, const void *const *refs) {
    function = door_out(BEHIND(function));
    if (!guests(function)) return MBI_BAD_ARGUMENT;
    Scope *scope = CALLERS_SCOPE();
    os_unfair_lock_lock(&tables);
    const Types *types = types_of(text, refs, scope);
    if (types) put_guest(function, types);
    os_unfair_lock_unlock(&tables);
    return types ? MBI_OK : MBI_BAD_ARGUMENT;
}
typedef struct { uint64_t function; const char *types; const uint64_t *arguments; uint64_t result; Scope *scope; } Calling;
// The types of a text that need not stay, for calls that name it each time.
static const Types *types_of_copy(const char *text, Scope *scope) {
    static Table known;
    uint64_t hash = pair((uint64_t)scope, 14695981039346656037ull);
    for (const char *c = text; *c; c++) hash = (hash ^ (uint8_t)*c) * 1099511628211ull;
    const Types *types;
    os_unfair_lock_lock(&tables);
    for (hash |= 1;; hash += 2) {
        uint64_t *there = table_find(&known, hash);
        types = there ? (const Types *)*there : types_of(strdup(text), NULL, scope);
        if (!there && types) table_put(&known, hash, (uint64_t)types);
        if (!types || (types->scope == scope && !strcmp(types->text, text))) break;
    }
    os_unfair_lock_unlock(&tables);
    return types;
}
static void called(void *at) {
    Calling *c = at;
    if (bridge_narrow) {
        const Types *types = c->types ? types_of_copy(c->types, c->scope) : NULL;
        uint64_t none[8] = {0};
        Result r = narrow_call((uint32_t)c->function, types, types ? c->arguments : none);
        c->result = types && (types->result == 'f' || types->result == 'd') ? r.real : r.whole;
        return;
    }
    uint64_t t = bridge_current, count = 0;
    const char *k = c->types;
    if (k && *k)
        for (k++; *k; k++, count++) {
            if (*k == 's') { while (*k != ';') k++; }
            else if (*k == '{') { while (*k != '}') k++; }
            else if (*k == 'F' || *k == 'D') k++;
        }
    const Types *types = bridge_arm && k ? types_of_copy(c->types, c->scope) : NULL;
    if (types) {
        uint64_t registers[16] = {0}, stack[MOST_ARGUMENTS * 4] = {0};
        for (int i = 0; i < types->count; i++) {
            const Argument *a = &types->a[i];
            uint64_t *to = a->where == 2 ? &stack[a->far / 8] : &registers[(a->where == 1 ? 8 : 0) + a->at];
            if (a->kind == 's' && a->size <= 16 && a->size != 1 && a->size != 2 && a->size != 4 && a->size != 8) memcpy(to, (const void *)c->arguments[i], a->size);
            else if (a->kind == 'F' || a->kind == 'D') {
                int each = a->kind == 'F' ? 4 : 8;
                const char *from = each * a->size > 8 ? (const char *)c->arguments[i] : (const char *)&c->arguments[i];
                if (a->where == 2) memcpy(to, from, each * a->size); else for (int j = 0; j < a->size; j++) memcpy(to + j, from + each * j, each);
            } else *to = c->arguments[i];
        }
        for (int i = 0; i < types->count; i++) if (types->a[i].kind == 'O') see_object(c->arguments[i], types->a[i].ref, types->scope);
        mast_runtime_lock();
        c->result = arm_call(t, door_out(c->function), registers, stack, types->far / 8);
        if (*c->types == 'f' || *c->types == 'd') c->result = FIELD(t, XMM0);
        mast_runtime_unlock();
        bridge_current = t;
        // Others find out as native code calls what isn't described. Here nothing tells.
        see_given(types, c->arguments, c->result, 0);
        if (types->result == 'O') see_guest_object(c->result, types->result_ref, types->scope);
        return;
    }
#ifdef MAST_IOS
    uint64_t values[MOST_ARGUMENTS], objects[ROOM_OF_OBJECTS];
    const Types *given = c->scope && c->types && *c->types ? types_of_copy(c->types, c->scope) : NULL;
    if (given) { memcpy(values, c->arguments, given->count * sizeof *values); to_program(given, values, objects, 0); c->arguments = values; }
#elif defined(__x86_64__)
    const Types *given = c->types && *c->types ? types_of_copy(c->types, c->scope) : NULL;
    for (int i = 0; given && i < given->count; i++) if (given->a[i].kind == 'O') see_object(c->arguments[i], given->a[i].ref, given->scope);
#endif
    mast_runtime_lock();
    for (uint64_t i = 0; i < 4 && i < count; i++) { FIELD(t, XMM0 + 16 * i) = c->arguments[i]; FIELD(t, XMM0 + 16 * i + 8) = 0; }
    c->result = mast_bridge_ask(t, ASK_CALL, c->function, (uint64_t)c->arguments, count, 0);
    if (c->types && (*c->types == 'f' || *c->types == 'd')) c->result = FIELD(t, XMM0);
    mast_runtime_unlock();
    bridge_current = t;
#if defined(__x86_64__) || defined(MAST_IOS)
    // As for an ARM64 program.
    if (given) {
        see_given(given, c->arguments, c->result, 0);
#ifdef MAST_IOS
        from_program(given, c->arguments, c->result, 0);
#endif
        if (given->result == 'O') { see_guest_object(c->result, given->result_ref, given->scope); c->result = FACE(c->result); }
    }
#endif
}
// Whether Mast has to know what the caller means by the names in the types.
#ifdef MAST_IOS
#define NAMED(types) (bridge_narrow || DOORED || (types && *types && (*types == 'O' || strpbrk(types + 1, "{OoQc"))))
#else
#define NAMED(types) (bridge_narrow || DOORED)
#endif
static uint64_t host_call_program(mbi_addr function, const char *types, const uint64_t *arguments) {
    if (types && *types == '%') types++;    // it says how native code is called
    Calling c = { bridge_door_out(BEHIND(function)), types, arguments, 0, NAMED(types) ? CALLERS_SCOPE() : NULL };
    return bridge_enter(called, &c) ? c.result : 0;
}
// For 32-bit programs, where in a 64-bit process nothing has to be done.
static void *host_low(const void *at, size_t size) { return bridge_narrow ? (void *)bridge_far((uint64_t)narrow_low(at, size)) : (void *)at; }
static mbi_status host_add_structures(const mbi_structure *of, size_t count) {
    Scope *scope = CALLERS_SCOPE();
    os_unfair_lock_lock(&tables);
    scope_structures(scope, of, count);
    os_unfair_lock_unlock(&tables);
    return MBI_OK;
}
static mbi_addr host_object_for_program(void *object, const mbi_interface *of) {
    if (bridge_narrow) return narrow_object_out((uint64_t)object, of, CALLERS_SCOPE());
    object = (void *)BEHIND((uint64_t)object);
    see_object((uint64_t)object, of, CALLERS_SCOPE());
    return (uint64_t)object;
}
static void *host_object_from_program(mbi_addr object, const mbi_interface *of) {
    if (bridge_narrow) return (void *)narrow_object_in((uint32_t)object, of, CALLERS_SCOPE());
    if (!of && DOORED) of = &unknown;   // without doors native code would run the program's own functions, and wrongly
    see_guest_object(object, of, CALLERS_SCOPE());
    return (void *)FACE(object);
}
static uint64_t host_handle_for_program(uint64_t handle) { return bridge_narrow ? narrow_handle_out(handle) : handle; }
static uint64_t host_handle_from_program(uint64_t handle) { return bridge_narrow ? narrow_handle_in((uint32_t)handle) : handle; }
static const Structure *structure_for(const char *name, Scope *scope) {
    os_unfair_lock_lock(&tables);
    const Structure *s = structure_named(scope, name, strlen(name));
    os_unfair_lock_unlock(&tables);
    return s;
}
static void *host_structures_from_program(const char *name, mbi_addr at, uint32_t count) {
    if (!bridge_narrow) return (void *)at;
    const Structure *s = structure_for(name, CALLERS_SCOPE());
    return s ? narrow_structures_in(s, at, count) : NULL;
}
static mbi_status host_structures_to_program(const char *name, const void *from, mbi_addr to, uint32_t count) {
    const Structure *s = structure_for(name, CALLERS_SCOPE());
    if (!s) return MBI_NOT_FOUND;
    if (bridge_narrow) narrow_structures_out(s, from, to, count);
    else memmove((void *)to, from, count * structure_size(s, 1));
    return MBI_OK;
}

static mbi_status host_thread_attach(void) { return attach() ? MBI_OK : MBI_FAILED; }
static void host_thread_detach(void) { if (big_stack) detached(pthread_getspecific(attached_key)); }
static uint32_t host_get_last_error(void) { return bridge_current ? (uint32_t)ask(ASK_ERROR, 0, 0, 0, 0) : 0; }
static void host_set_last_error(uint32_t error) { if (bridge_current) ask(ASK_ERROR, 1, error, 0, 0); }

static mbi_status host_object_open(mbi_handle handle, mbi_object **out) {
    *out = (mbi_object *)ask(ASK_OBJECT_OPEN, handle, 0, 0, 0);
    return *out ? MBI_OK : MBI_NOT_FOUND;
}
static mbi_status host_event_create(int manual_reset, int set, mbi_handle *handle, mbi_object **out) {
    uint64_t object = 0, h = ask(ASK_EVENT_NEW, manual_reset != 0, set != 0, (uint64_t)&object, 0);
    if (!h) return MBI_NO_MEMORY;
    if (handle) *handle = h; else ask(ASK_HANDLE_CLOSE, h, 0, 0, 0);
    if (out) *out = (mbi_object *)object; else ask(ASK_OBJECT_CLOSE, object, 0, 0, 0);
    return MBI_OK;
}
static mbi_status host_semaphore_create(uint32_t count, uint32_t most, mbi_handle *handle, mbi_object **out) {
    uint64_t object = 0, h = ask(ASK_SEMAPHORE_NEW, count, most, (uint64_t)&object, 0);
    if (!h) return MBI_NO_MEMORY;
    if (handle) *handle = h; else ask(ASK_HANDLE_CLOSE, h, 0, 0, 0);
    if (out) *out = (mbi_object *)object; else ask(ASK_OBJECT_CLOSE, object, 0, 0, 0);
    return MBI_OK;
}
static mbi_status host_object_handle(mbi_object *object, mbi_handle *out) { *out = ask(ASK_HANDLE_NEW, (uint64_t)object, 0, 0, 0); return *out ? MBI_OK : MBI_NO_MEMORY; }
static uint64_t host_input_device(const mbi_input_device *d) { return ask(ASK_INPUT_DEVICE, (uint64_t)d, 0, 0, 0); }
static void host_input_device_gone(uint64_t handle) { ask(ASK_INPUT_GONE, handle, 0, 0, 0); }
static int host_input_report(uint64_t handle, const void *report, size_t size) { return (int)ask(ASK_INPUT_REPORT, handle, (uint64_t)report, size, 0); }
static void host_event_set(mbi_object *object) { ask(ASK_SET, (uint64_t)object, 1, 0, 0); }
static void host_event_reset(mbi_object *object) { ask(ASK_SET, (uint64_t)object, 0, 0, 0); }
static mbi_status host_semaphore_release(mbi_object *object, uint32_t count) { return ask(ASK_RELEASE, (uint64_t)object, count, 0, 0) ? MBI_OK : MBI_FAILED; }
typedef struct { uint64_t object, milliseconds, result; } Waiting;
static void waited(void *at) { Waiting *w = at; w->result = ask(ASK_WAIT, w->object, w->milliseconds, 0, 0); }
static mbi_status host_object_wait(mbi_object *object, uint32_t milliseconds) {
    // A thread sleeps by its own records.
    if (!attach()) return MBI_FAILED;
    Waiting w = { (uint64_t)object, milliseconds, 0 };
    on_big_stack(waited, &w);
    return w.result == 258 ? MBI_TIMEOUT : MBI_OK;
}
static void host_object_close(mbi_object *object) { if (object) ask(ASK_OBJECT_CLOSE, (uint64_t)object, 0, 0, 0); }
static mbi_status host_handle_close(mbi_handle handle) { return ask(ASK_HANDLE_CLOSE, handle, 0, 0, 0) ? MBI_OK : MBI_NOT_FOUND; }

static size_t host_program_path(char *to, size_t room) { return ask(ASK_PROGRAM, (uint64_t)to, room, 0, 0); }
static size_t host_program_name(char *to, size_t room) {
    char path[1024];
    if (!host_program_path(path, sizeof path)) return 0;
    const char *slash = strrchr(path, '/');
    return strlcpy(to, slash ? slash + 1 : path, room) + 1;
}
static size_t host_setting(const char *name, char *to, size_t room) {
    Bridge *b = caller(__builtin_return_address(0));
    return b ? ask(ASK_SETTING, (uint64_t)b->name, (uint64_t)name, (uint64_t)to, room) : 0;
}
static size_t host_mac_path(const uint16_t *path, char *to, size_t room) { return ask(ASK_PATH, (uint64_t)path, (uint64_t)to, room, 0); }
// The DLL may have to be loaded, and its start is the program's own code: that needs a thread's own records, not borrowed ones.
static mbi_addr host_program_export(const char *module, const char *name) { attach(); return ask(ASK_EXPORT, (uint64_t)module, (uint64_t)name, 0, 0); }
// Engines have Metal keep its own cache of a program in com.apple.metal, in the program's folder. Metal packs an archive of
// pipelines there with a helper process, which can only write to the Mac's own disk: with the caches on another, no archive
// was ever kept, and thousands of pipelines were compiled again at every start. The folder is a link then to one in the
// user's cache folder, and the archives themselves stay where the caches are.
static void metal_folder(const char *folder, const char *program) {
    static pthread_mutex_t one = PTHREAD_MUTEX_INITIALIZER;
    char own[1024], link[2048], old[2100];
    struct stat a, b, l;
    size_t n = confstr(_CS_DARWIN_USER_CACHE_DIR, own, sizeof own);
    if (!n || n > sizeof own - 512 || stat(folder, &a) || stat(own, &b) || a.st_dev == b.st_dev) return;
    snprintf(link, sizeof link, "%s/com.apple.metal", folder);
    strlcat(own, "Mast/", sizeof own);
    mkdir(own, 0755);
    strlcat(own, program, sizeof own);
    mkdir(own, 0755);
    pthread_mutex_lock(&one);
    if (!lstat(link, &l) && !S_ISLNK(l.st_mode)) {
        // The folder of an earlier Mast: what is in it is only a cache.
        snprintf(old, sizeof old, "%s-old", link);
        rename(link, old);
    }
    if (symlink(own, link) && errno != EEXIST) fprintf(stderr, "mast: Metal's cache stays on this disk: %s\n", strerror(errno));
    pthread_mutex_unlock(&one);
}
// ~/Library/Caches/Mast/Bridges/<program>, where a sandboxed host has its container's.
static size_t host_cache_folder(char *to, size_t room) {
    char path[2048], name[512];
    const char *home = getenv("HOME"), *given = getenv("MAST_CACHES");
    if (!host_program_name(name, sizeof name)) return 0;
    if (given) snprintf(path, sizeof path, "%s/Bridges", given);
    else snprintf(path, sizeof path, "%s/Library/Caches/Mast/Bridges", home ? home : "/tmp");
    strlcat(path, "/", sizeof path);
    strlcat(path, name, sizeof path);
    for (char *p = path + 1; *p; p++) if (*p == '/') { *p = 0; mkdir(path, 0755); *p = '/'; }
    mkdir(path, 0755);
    if (room) metal_folder(path, name);
    return strlcpy(to, path, room) + 1;
}
// Where the files are that show as bridges' DLLs in System32, for all programs: a folder for each library as it is now.
static int file_folder(const Bridge *b, char *to, size_t room) {
    char library[1400];
    struct stat is;
    const char *home = getenv("HOME"), *given = getenv("MAST_CACHES");
    snprintf(library, sizeof library, "%s/%s", b->folder, b->library);
    if (stat(library, &is)) return 0;
    int n = snprintf(to, room, "%s%s/Bridges/.files/%s-%llx-%llx-%d/", given ? given : home ? home : "/tmp", given ? "" : "/Library/Caches/Mast",
                     b->name, (unsigned long long)is.st_mtimespec.tv_sec, (unsigned long long)is.st_size, narrow_image() ? 32 : 64);
    return n > 1 && (size_t)n < room && to[0] == '/';
}
static int host_log_wanted(mbi_log_level at) { return (int)at <= bridge_level; }
static void host_log(mbi_log_level at, const char *message) {
    if (!host_log_wanted(at)) return;
    Bridge *b = caller(__builtin_return_address(0));
    bridge_say("%s: %s", b ? b->name : "a bridge", message);
}

static void start(void) {
#ifdef MAST_IOS
    attached_key = mast_ios_visitors_key(detached);
#else
    pthread_key_create(&attached_key, detached);
#endif
    Dl_info info;
    if (dladdr((void *)&start, &info)) own_image = info.dli_fbase;
    void *main = dlsym(RTLD_MAIN_ONLY, "_mh_execute_header");
    main_image = main;
    const char *wanted = getenv("MAST_BRIDGE_LOG");
    if (wanted && *wanted) bridge_level = atoi(wanted);
#if !defined(__x86_64__) && !defined(MAST_IOS)
    struct sigaction act = { .sa_sigaction = on_fault, .sa_flags = SA_SIGINFO | SA_ONSTACK };
    // A signal that wants the thread to stop waits until this is over, or it would find Mast's own code where the program's was.
    sigfillset(&act.sa_mask);
    sigaction(SIGSEGV, &act, &before_segv);
    sigaction(SIGBUS, &act, &before_bus);
#endif
    services = (mbi_host){
        MBI_ABI_VERSION, sizeof(mbi_host), host_read, host_write, host_map, host_expose, host_conceal, host_allocate, host_release,
        host_add_interfaces, host_expose_object, host_function_for_program, host_export_for_program, host_describe_program_function,
        host_call_program, host_thread_attach, host_thread_detach, host_get_last_error, host_set_last_error,
        host_object_open, host_event_create, host_semaphore_create, host_event_set, host_event_reset, host_semaphore_release,
        host_object_wait, host_object_close, host_handle_close,
        .cache_folder = host_cache_folder, .program_path = host_program_path, .program_name = host_program_name,
        .setting = host_setting, .mac_path = host_mac_path, .program_export = host_program_export, .log = host_log, .log_wanted = host_log_wanted,
        .object_handle = host_object_handle, .input_device = host_input_device, .input_device_gone = host_input_device_gone, .input_report = host_input_report,
        .narrow = (uint32_t)bridge_narrow, .low = host_low, .add_structures = host_add_structures,
        .object_for_program = host_object_for_program, .object_from_program = host_object_from_program,
        .handle_for_program = host_handle_for_program, .handle_from_program = host_handle_from_program,
        .structures_from_program = host_structures_from_program, .structures_to_program = host_structures_to_program,
    };
    mast_bridge_ui(&services);
}

// What a game really got, for the app that its engine was chosen in: app/CORE.md has the file's format, and
// `environment` in runtime/src/choices.rt says where it is. It is written anew under another name and renamed.
static char *problems;
static void tell_game(const Bridge *b);
static void tell_problem(const char *what, const char *why) {
    if (!getenv("MAST_GAME")) return;
    char *more = NULL;
    if (asprintf(&more, "%sproblem %s: %s\n", problems ? problems : "", what, why) < 0) return;
    for (char *c = more + (problems ? strlen(problems) : 0); c[0] && c[1]; c++) if (*c == '\n' || *c == '\r') *c = ' ';
    free(problems);
    problems = more;
    tell_game(NULL);
}
static int is_graphics(const char *d) {
    if (!strncasecmp(d, "d3dcompiler", 11) || !strncasecmp(d, "d3dx", 4)) return 0;
    return !strncasecmp(d, "d3d", 3) || same_name(d, "dxgi.dll") || same_name(d, "vulkan-1.dll") || same_name(d, "opengl32.dll");
}
static int draws(const Bridge *b) {
    if (b->own) return 1;
    for (int i = 0; i < b->dll_count; i++) if (is_graphics(b->dlls[i])) return 1;
    return 0;
}
static const char *drew;            // the engine whose graphics the game loaded first; another may be there because the first one wraps it
static void tell_game(const Bridge *b) {
    static const char *const families[] = { "MULLION_", "DXVK_", "VKD3D_", "MVK_CONFIG_", "METALSHARP_", "WINEMETALGL_", "METALCL_", "D3DM_", "MTL_HUD_" };
    const char *to = getenv("MAST_GAME"), *program = getenv("MAST_GAME_PROGRAM"), *asked = getenv("MAST_BRIDGES");
    if (!to || !program || !(drew || (b && draws(b)))) return;
    if (drew && b) return;
    if (!drew) drew = b->name;
    char new[1400];
    snprintf(new, sizeof new, "%s.%d", to, getpid());
    FILE *f = fopen(new, "w");
    if (!f) return;
    struct proc_bsdinfo own;
    time_t began = proc_pidinfo(getpid(), PROC_PIDTBSDINFO, 0, &own, sizeof own) == sizeof own ? (time_t)own.pbi_start_tvsec : time(NULL);
    fprintf(f, "last-game 1\nprogram %s\nstarted %lld\n", program, (long long)began);
    if (asked && *asked) fprintf(f, "asked %s\n", asked);
    // The person's options have the words here that they have in choices.conf, but for the program's own variables: one can be a secret.
    for (char **e = *_NSGetEnviron(); *e; e++) {
        static const char *const words[] = { "WINDOWS", "CORES", "PRIORITY", "SCREEN", "DISPLAY", "RETINA", "LOG", "OVERRIDE", "ARGUMENTS", "RULE" };
        for (size_t i = 0; !strncmp(*e, "MAST_GAME_", 10) && i < sizeof words / sizeof *words; i++) {
            size_t n = strlen(words[i]);
            if (strncmp(*e + 10, words[i], n) || (*e)[10 + n] != '=') continue;
            for (const char *c = words[i]; *c; c++) fputc(tolower(*c), f);
            fprintf(f, " %s\n", *e + 11 + n);
        }
    }
    fprintf(f, "got %s\n%s", drew, problems ? problems : "");
    for (char **e = *_NSGetEnviron(); *e; e++)
        for (size_t i = 0; i < sizeof families / sizeof *families; i++)
            if (!strncmp(*e, families[i], strlen(families[i])) && !strpbrk(*e, "\r\n")) { fprintf(f, "set %s\n", *e); break; }
    if (fclose(f) || rename(new, to)) unlink(new);
}

// Loads a bridge, without the runtime's lock.
static int load(Bridge *b) {
    static pthread_once_t started = PTHREAD_ONCE_INIT;
    pthread_once(&started, start);
    if (b->state) return b->state == 1;
    b->state = 3;
    char path[1400];
    if (!strncasecmp(b->name, "D3DMetal", 8)) {
        // Apple's framework keeps its shaders in a folder with the process's name, which would be the same one for all games.
        size_t n = host_program_path(path, sizeof path);
        const char *name = n && n < sizeof path ? strrchr(path, '/') : NULL;
        if (name && name[1]) setprogname(strdup(name + 1));
    }
    snprintf(path, sizeof path, "%s/%s", b->folder, b->library);
    const char *why = NULL;
    void *handle = dlopen(path, RTLD_NOW | RTLD_LOCAL);
    mbi_bridge_entry_function entry = handle ? (mbi_bridge_entry_function)dlsym(handle, "mbi_bridge_entry") : NULL;
    if (!handle) why = dlerror();
    else if (!entry) why = "it has no mbi_bridge_entry";
    else {
        Dl_info info;
        if (dladdr((void *)entry, &info)) b->image = info.dli_fbase;
        b->table = entry();
        if (!b->table || b->table->abi_version != MBI_ABI_VERSION) why = "it is for another version of Mast's bridge interface";
        else {
            attaching = b;
            host_add_interfaces(b->table->interfaces, b->table->interface_count);
            if (b->table->size >= offsetof(mbi_bridge, structure_count) + sizeof b->table->structure_count) host_add_structures(b->table->structures, b->table->structure_count);
            mbi_status s = b->table->process_attach ? b->table->process_attach(&services) : MBI_OK;
            attaching = NULL;
            if (s != MBI_OK) why = "it says that it can't work here";
        }
    }
    b->state = why ? 2 : 1;
    if (why) { bridge_say("the bridge %s isn't used: %s", b->name, why); tell_problem(b->name, why); b->table = NULL; }
    else if (bridge_level >= MBI_LOG_INFO) bridge_say("bridge %s %s", b->name, b->table->version ? b->table->version : "");
    if (!why) tell_game(b);
    return !why;
}

// A bridge's table, without starting the bridge: it is there from the beginning.
static const mbi_bridge *table_of(Bridge *b) {
    if (b->table) return b->table;
    char path[1400];
    snprintf(path, sizeof path, "%s/%s", b->folder, b->library);
    void *handle = dlopen(path, RTLD_NOW | RTLD_LOCAL);
    mbi_bridge_entry_function entry = handle ? (mbi_bridge_entry_function)dlsym(handle, "mbi_bridge_entry") : NULL;
    const mbi_bridge *table = entry ? entry() : NULL;
    return table && table->abi_version == MBI_ABI_VERSION ? table : NULL;
}

// Whether the bridge that has a DLL exports this, without starting the bridge: its table is there from the beginning.
static int exports(const char *dll, const char *name) {
    for (Bridge *b = bridges; b; b = b->next) {
        if (!bridge_has(b, dll)) continue;
        if (b->own) return 1;
        const mbi_bridge *table = table_of(b);
        if (!table) continue;
        for (size_t m = 0; m < table->module_count; m++) {
            const mbi_module *in = &table->modules[m];
            if (!same_name(in->name, dll)) continue;
            for (size_t i = 0; i < in->export_count; i++) {
                const mbi_export *e = &in->exports[i];
                if (name[0] == '#' ? e->ordinal && e->ordinal == (uint32_t)atoi(name + 1) : e->name && !strcmp(e->name, name)) return 1;
            }
            return 0;
        }
    }
    return 0;
}

// The image of a bridge's DLL: PE32+, or PE32 for a 32-bit program, with the exports, a stub of 16 bytes for each, and
// nothing that runs when it is loaded.
static size_t aligned(size_t n, size_t unit) { return (n + unit - 1) & ~(unit - 1); }
static void put16(uint8_t *at, uint16_t v) { memcpy(at, &v, 2); }
static void put32(uint8_t *at, uint32_t v) { memcpy(at, &v, 4); }
static void put64(uint8_t *at, uint64_t v) { memcpy(at, &v, 8); }
typedef struct { const mbi_export *of; uint32_t rva, ordinal; } Row;
static int by_name(const void *a, const void *b) {
    const char *x = ((const Row *)a)->of->name, *y = ((const Row *)b)->of->name;
    return !x ? !!y : !y ? -1 : strcmp(x, y);
}
// The version resource, so that programs which read a DLL's version find one.
static size_t version_resource(uint8_t *out, uint32_t rva, const mbi_module *m) {
    unsigned v[4] = { 10, 0, 19041, 1 };
    if (m->version) sscanf(m->version, "%u.%u.%u.%u", &v[0], &v[1], &v[2], &v[3]);
    // Three levels of folders, each with one entry: the type 16, the name 1, the language 0x409.
    static const uint32_t names[3] = { 16, 1, 0x409 };
    for (int i = 0; i < 3; i++) {
        put16(out + 24 * i + 14, 1);
        put32(out + 24 * i + 16, names[i]);
        put32(out + 24 * i + 20, i < 2 ? 0x80000000 | (24 * (i + 1)) : 72);
    }
    uint8_t *b = out + 88;
    static const char key[] = "VS_VERSION_INFO";
    size_t head = aligned(6 + 2 * sizeof key, 4), size = head + 52;
    put16(b, size);
    put16(b + 2, 52);
    for (size_t i = 0; i < sizeof key; i++) put16(b + 6 + 2 * i, key[i]);
    uint8_t *f = b + head;
    put32(f, 0xFEEF04BD);
    put32(f + 4, 0x10000);
    put32(f + 8, v[0] << 16 | v[1]);
    put32(f + 12, v[2] << 16 | v[3]);
    put32(f + 16, v[0] << 16 | v[1]);
    put32(f + 20, v[2] << 16 | v[3]);
    put32(f + 24, 0x3F);
    put32(f + 32, 0x40004);
    put32(f + 36, 2);
    put32(out + 72, rva + 88);
    put32(out + 76, size);
    return 88 + size;
}
static int forwards(const mbi_export *x) { return !x->function && x->types && x->types[0] == '='; }
// Without a scope it is for a file that programs only look at: its functions do nothing.
static uint8_t *image(const mbi_module *m, Scope *scope, size_t *size) {
    size_t n = m->export_count, names = 0, letters = strlen(m->name) + 1;
    Row *rows = calloc(n + 1, sizeof *rows);
    uint32_t most = 0;
    for (size_t i = 0; i < n; i++) {
        rows[i].of = &m->exports[i];
        rows[i].rva = 0x1000 + 16 * i;
        rows[i].ordinal = m->exports[i].ordinal;
        if (rows[i].ordinal > most) most = rows[i].ordinal;
        if (m->exports[i].name) { names++; letters += strlen(m->exports[i].name) + 1; }
        if (forwards(&m->exports[i])) letters += strlen(m->exports[i].types);
    }
    qsort(rows, n, sizeof *rows, by_name);
    // From 3000, where Windows has none: a number that the bridge doesn't give must not lead to another function.
    uint8_t *taken = calloc(1, most + n + 3002);
    for (size_t i = 0; i < n; i++) taken[rows[i].ordinal] = 1;
    uint32_t next = 3000;
    for (size_t i = 0; i < n; i++) if (!rows[i].ordinal) { while (taken[next]) next++; taken[next] = 1; rows[i].ordinal = next; if (next > most) most = next; }
    free(taken);
    size_t text = aligned(16 * n + 1, 4096), at = 0x1000 + text, table = 40 + 4 * (size_t)most + 6 * names, exports = table + letters;
    size_t resources = at + aligned(exports, 4096), whole = resources + 4096;
    uint8_t *b = calloc(1, whole);
    memcpy(b, "MZ", 2);
    put32(b + 60, 64);
    memcpy(b + 64, "PE\0\0", 4);
    uint8_t *h = b + 68;
    // What both kinds have is at the same places up to the stack's sizes, but for the base.
    size_t optional = narrow_image() ? 224 : 240;
    put16(h, narrow_image() ? 0x14C : bridge_arm ? 0xAA64 : 0x8664); put16(h + 2, 3); put16(h + 16, optional); put16(h + 18, narrow_image() ? 0x2102 : 0x2022);
    uint8_t *o = h + 20, *directories = o + optional - 128;
    put16(o, narrow_image() ? 0x10B : 0x20B); o[2] = 14; put32(o + 4, text); put32(o + 20, 0x1000);
    // A place of its own for each image is found when it is loaded.
    if (narrow_image()) put32(o + 28, 0x10000000); else put64(o + 24, 0x180000000);
    put32(o + 32, 4096); put32(o + 36, 512);
    put16(o + 40, 10); put16(o + 44, 10); put16(o + 48, narrow_image() ? 6 : 10);
    put32(o + 56, whole); put32(o + 60, 1024); put16(o + 68, 3); put16(o + 70, narrow_image() ? 0x140 : 0x160);
    static const uint32_t stacks[4] = { 0x40000, 0x1000, 0x100000, 0x1000 };
    for (int i = 0; i < 4; i++) { if (narrow_image()) put32(o + 72 + 4 * i, stacks[i]); else put64(o + 72 + 8 * i, stacks[i]); }
    put32(directories - 4, 16);
    put32(directories, at); put32(directories + 4, exports);
    uint8_t *e = b + at;
    os_unfair_lock_lock(&tables);
    for (size_t i = 0; i < n; i++) {
        const mbi_export *x = &m->exports[i];
        if (forwards(x)) continue;
        if (!scope) { if (bridge_arm) put32(b + 0x1000 + 16 * i, 0xD65F03C0); else b[0x1000 + 16 * i] = 0xC3; continue; }
        const Types *types = types_of(x->types, x->refs, scope);
        uint32_t number = x->function ? bridge_native(x->function, types, m->name, x->name, 0) : 0;
        uint8_t *stub = b + 0x1000 + 16 * i;
        if (narrow_image()) { narrow_stub(stub, number ? number - 1 : 0x3FFFFFFF, types); continue; }
        if (bridge_arm) { arm_stub_at(stub, number ? number - 1 : 0x3FFFFFFF); continue; }
        uint32_t value = (number ? number - 1 : 0x3FFFFFFF) | NATIVE_BIT;
        memcpy(stub, "\x4c\x8b\xd1\xb8", 4);
        memcpy(stub + 4, &value, 4);
        memcpy(stub + 8, INTO, 8);
    }
    os_unfair_lock_unlock(&tables);
    put32(e + 16, 1); put32(e + 20, most); put32(e + 24, names);
    put32(e + 28, at + 40); put32(e + 32, at + 40 + 4 * most); put32(e + 36, at + 40 + 4 * most + 4 * names);
    size_t s = table;
    put32(e + 12, at + s);
    strcpy((char *)e + s, m->name);
    s += strlen(m->name) + 1;
    for (size_t i = 0; i < n; i++) {
        // An address in the export directory itself is that of the name of another DLL's function.
        if (forwards(rows[i].of)) {
            rows[i].rva = at + s;
            strcpy((char *)e + s, rows[i].of->types + 1);
            s += strlen(rows[i].of->types);
        }
        put32(e + 40 + 4 * (rows[i].ordinal - 1), rows[i].rva);
        if (!rows[i].of->name) continue;
        put32(e + 40 + 4 * most + 4 * i, at + s);
        put16(e + 40 + 4 * most + 4 * names + 2 * i, rows[i].ordinal - 1);
        strcpy((char *)e + s, rows[i].of->name);
        s += strlen(rows[i].of->name) + 1;
    }
    size_t rsrc = version_resource(b + resources, resources, m);
    put32(directories + 16, resources); put32(directories + 20, rsrc);
    // The file has each section where the image has it.
    struct { const char *name; uint32_t size, rva, flags; } sections[3] = {
        { ".text", 16 * n, 0x1000, 0x60000020 }, { ".rdata", exports, at, 0x40000040 }, { ".rsrc", rsrc, resources, 0x40000040 } };
    uint8_t *q = o + optional;
    for (int i = 0; i < 3; i++, q += 40) {
        memcpy(q, sections[i].name, strlen(sections[i].name));
        put32(q + 8, sections[i].size ? sections[i].size : 1); put32(q + 12, sections[i].rva);
        put32(q + 16, aligned(sections[i].size ? sections[i].size : 1, 512)); put32(q + 20, sections[i].rva); put32(q + 36, sections[i].flags);
    }
    free(rows);
    *size = whole;
    return b;
}

// Whether a bridge may give a DLL: one with a `with` line only if the program's leader comes from the same bridge. The
// leader's bridge is found here as if the program loaded it now, so that it doesn't matter which it loads first.
static int allowed(Bridge *b, const char *dll) {
    for (With *w = b->with; w; w = w->next) {
        if (!same_name(w->follower, dll)) continue;
        Bridge *first = bridges;
        while (first && !(bridge_has(first, w->leader) && (first->own || load(first)))) first = first->next;
        if (first != b) return 0;
    }
    return 1;
}

// The descriptor of a DLL's image, in a file without a name, or -1.
static int image_file(const char *dll, uint64_t asker, int *own) {
    int file = -1;
    pthread_mutex_lock(&loading);
    for (Bridge *b = next_with(NULL, dll, asker); b && file < 0; b = next_with(b, dll, asker)) {
        if (b->own) {
            char path[1400];
            if (!program_file(b, dll, path, sizeof path) || (file = open(path, O_RDONLY | O_CLOEXEC)) < 0) continue;
            *own = b->own;
            if (is_graphics(dll) && !b->state) { b->state = 1; tell_game(b); }
            continue;
        }
        if (!allowed(b, dll) || !load(b)) continue;
        const mbi_module *m = module_of(b, dll);
        if (!m) { bridge_say("the bridge %s says that it has %s, and hasn't", b->name, dll); continue; }
        char path[1400];
        if (program_file(b, dll, path, sizeof path) && (file = open(path, O_RDONLY | O_CLOEXEC)) >= 0) continue;
        size_t size;
        uint8_t *bytes = image(m, &b->scope, &size);
        const char *folder = getenv("TMPDIR");
        snprintf(path, sizeof path, "%s/mast-bridge-XXXXXX", folder ? folder : "/tmp");
        file = mkstemp(path);
        if (file >= 0) {
            unlink(path);
            if (write(file, bytes, size) != (ssize_t)size) { close(file); file = -1; }
        }
        if (file < 0) bridge_say("the image of %s can't be written: %s", dll, strerror(errno));
        free(bytes);
    }
    pthread_mutex_unlock(&loading);
    return file;
}

// A DLL's file, for programs that look for it in System32 before they load it, as NVIDIA's NGX does, or read its
// version there. It is made once, and no bridge is started for it.
static const char *shown_file(const char *dll) {
    static __thread char path[2200];
    for (Bridge *b = bridges; b; b = b->next) {
        if (!bridge_has(b, dll)) continue;
        int other = 0;
        for (With *w = b->with; w; w = w->next) {
            if (!same_name(w->follower, dll)) continue;
            Bridge *first = bridges;
            while (first && !bridge_has(first, w->leader)) first = first->next;
            other |= first != b;
        }
        if (other) continue;
        if (program_file(b, dll, path, sizeof path)) return path;
        if (!file_folder(b, path, sizeof path - 200)) continue;
        size_t n = strlen(path);
        for (const char *p = dll; *p && n < sizeof path - 64; p++) path[n++] = *p >= 'A' && *p <= 'Z' ? *p + 32 : *p;
        path[n] = 0;
        if (!access(path, F_OK)) return path;
        const mbi_bridge *table = table_of(b);
        for (size_t i = 0; table && i < table->module_count; i++) {
            if (!same_name(table->modules[i].name, dll)) continue;
            size_t size;
            uint8_t *bytes = image(&table->modules[i], NULL, &size);
            for (char *p = path + 1; *p; p++) if (*p == '/') { *p = 0; mkdir(path, 0755); *p = '/'; }
            char made[2300];
            snprintf(made, sizeof made, "%s.XXXXXX", path);
            int file = mkstemp(made), good = file >= 0 && write(file, bytes, size) == (ssize_t)size && !fchmod(file, 0644);
            if (file >= 0) close(file);
            good = good && !rename(made, path);
            if (file >= 0 && !good) unlink(made);
            free(bytes);
            return good ? path : NULL;
        }
    }
    return NULL;
}

extern uint64_t mast_bridge_window_event(uint64_t thread, uint64_t window, uint64_t event);
// host/remote.m
extern uint64_t mast_remote_show(uint64_t thread, uint64_t window, uint64_t number);
extern void mast_remote_serve(const char *name);
uint64_t mast_bridge(uint64_t t, uint64_t what, uint64_t a, uint64_t b, uint64_t c, uint64_t d, uint64_t e, uint64_t f) {
    (void)c; (void)d; (void)e; (void)f;
    // The records of bridges' own threads don't have it. The process says it, not what the thread runs now: a 64-bit program can have some
    // 32-bit code, as AION 2's protection does.
    if (t && FIELD(t, THREAD_PROCESS) && FIELD(FIELD(t, THREAD_PROCESS), PROCESS_NARROW)) bridge_narrow = 1;
    // Not of an x86-64 program with ARM64EC code, ARM_MIXED: to its functions it is as any other for x86-64.
    if (t && FIELD(t, THREAD_ARM) == 1) bridge_arm = 1;
    switch (what) {
    case BRIDGE_HAS:
        pthread_once(&scanned, scan);
        for (Bridge *x = next_with(NULL, (const char *)a, b); x; x = NULL) return x->shipped ? 1 : x->own ? 3 : 2;
        return 0;
    case BRIDGE_IMAGE: {
        if (!bridge_pages) {
            bridge_pages = (uint8_t **)FIELD(t, CPU_PAGES);
            service = mast_bridge_ask(t, ASK_THREAD, 1, 0, 0, 0);
        }
        char *name = strdup((const char *)a);
        uint64_t before = bridge_current;
        mast_runtime_unlock();
        bridge_current = t;
        int own = 0, file = image_file(name, b, &own);
        bridge_current = before;
        mast_runtime_lock();
        free(name);
        return (uint64_t)(file + 1) | (uint64_t)own << 32;
    }
    case BRIDGE_FETCH: return native_count ? fetch(t, a) : 0;
    case BRIDGE_TOUCH: return touch(a, b);
    case BRIDGE_TABLE: return table_memory(a, b >> 32, (uint32_t)b);
    case BRIDGE_NAME: {
        Native *n = native((uint32_t)a & 0x3FFFFFFF);
        return (uint64_t)(n && n->name ? n->name : "a native function");
    }
    case BRIDGE_WINDOW: return mast_bridge_window_event(t, a, b);
    case BRIDGE_REMOTE: return mast_remote_show(t, a, b);
    case BRIDGE_SERVE: mast_remote_serve((const char *)a); return 0;
    case BRIDGE_END:
        mast_runtime_unlock();
        for (Bridge *x = bridges; x; x = x->next) if (x->state == 1 && x->table && x->table->process_detach) x->table->process_detach();
        mast_runtime_lock();
        return 0;
    case BRIDGE_LIST: {
        pthread_once(&scanned, scan);
        for (Bridge *x = bridges; x; x = x->next) if (a ? bridge_has(x, (const char *)a) : b-- == 0) return (uint64_t)x->name;
        return 0;
    }
    case BRIDGE_TOGETHER:
        pthread_once(&scanned, scan);
        together = strdup((const char *)a);
        return 0;
    case BRIDGE_FILE: {
        pthread_once(&scanned, scan);
        of_system32 = b != 0;
        const char *path = shown_file((const char *)a);
        of_system32 = 0;
        // As it really is: the runtime opens it below the Mac's root and follows no link out of there, and the folder of caches may be
        // behind one, on another disk.
        static __thread char real[PATH_MAX];
        return (uint64_t)(path && realpath(path, real) ? real : path);
    }
    case BRIDGE_FILES: {
        size_t size = 0;
        pthread_once(&scanned, scan);
        of_system32 = b >> 32 != 0;
        b &= 0xFFFFFFFF;
        for (Bridge *x = bridges; x; x = x->next) {
            if (x->state == 2) continue;
            int all = !narrow_image() || x->narrow;
            for (int i = 0; i < (all ? x->dll_count : x->narrow_count); i++) {
                const char *dll = all ? x->dlls[i] : x->narrow_dlls[i];
                size_t n = strlen(dll) + 1;
                if (size + n <= b) memcpy((char *)a + size, dll, n);
                size += n;
            }
        }
        of_system32 = 0;
        return size;
    }
    case BRIDGE_EXPORT:
        pthread_once(&scanned, scan);
        return exports((const char *)a, (const char *)b);
    }
    return 0;
}
