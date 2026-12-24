// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// Keeps the translation cache (runtime/src/translations.rt) within its limit: 1 GB, or as many MB as
// MAST_TRANSLATIONS_LIMIT says.
//
// An image has KEY-vN, KEY-vN-busy, and its notes KEY-v0-used, which are the same for all versions of the translator and are
// counted apart, as they are small and make the translation again. Translations of other versions go first, and then what was
// used longest ago. What was used since this process started stays: that is the program's own, since the translator looks at
// each image that it has. A program whose translations don't all fit would else lose at every start what it needs at the next:
// then nothing more is written.

#include <compression.h>
#include <dirent.h>
#include <fcntl.h>
#include <libproc.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <unistd.h>

enum { HASH = 64, ROOM = 96, MOST_NAME = 176 };
struct image { char name[ROOM]; uint64_t size, used; int current; };

// The length of KEY-vN at the start of a file's name, 0 if it isn't one of the cache's.
static size_t key(const char *name) {
    size_t n = strspn(name, "0123456789abcdef");
    if (n != HASH || name[n] != '-' || name[n + 1] != 'v') return 0;
    size_t digits = strspn(name + n + 2, "0123456789");
    return digits && n + 2 + digits < ROOM ? n + 2 + digits : 0;
}
static int by_name(const void *a, const void *b) { return strcmp(((const struct image *)a)->name, ((const struct image *)b)->name); }
static int by_worth(const void *a, const void *b) {
    const struct image *x = a, *y = b;
    if (x->current != y->current) return x->current - y->current;
    return x->used < y->used ? -1 : x->used > y->used;
}
static uint64_t limit(void) {
    const char *said = getenv("MAST_TRANSLATIONS_LIMIT");
    uint64_t mb = said && *said ? strtoull(said, NULL, 10) : 1024;
    return (mb < 1 << 20 ? mb : 1 << 20) << 20;
}

static uint64_t began(void) {
    struct proc_bsdinfo info;
    return proc_pidinfo(getpid(), PROC_PIDTBSDINFO, 0, &info, sizeof info) == sizeof info ? info.pbi_start_tvsec : 0;
}

// Makes room for `need` bytes more for the image `mine`. Gives whether there is room. The caller holds the folder's lock.
uint64_t mast_translations_room(uint64_t folder, const char *mine, uint64_t need) {
    size_t length = key(mine);
    if (!length) return 0;
    const char *version = mine + HASH;
    int own = openat((int)folder, ".", O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    DIR *d = own < 0 ? NULL : fdopendir(own);
    if (!d) { if (own >= 0) close(own); return 0; }
    struct image *all = NULL;
    size_t count = 0, most = 0;
    uint64_t total = 0, start = began();
    for (struct dirent *e; (e = readdir(d));) {
        size_t n = key(e->d_name);
        struct stat s;
        if (!n || fstatat((int)folder, e->d_name, &s, AT_SYMLINK_NOFOLLOW) || !S_ISREG(s.st_mode)) continue;
        // Half a file, of a process that ended while it wrote: no one writes while the lock is held.
        if (e->d_name[n] == '.') { unlinkat((int)folder, e->d_name, 0); continue; }
        if (count == most) {
            struct image *more = realloc(all, (most = most ? 2 * most : 1024) * sizeof *all);
            if (!more) { free(all); closedir(d); return 0; }
            all = more;
        }
        struct image *i = all + count++;
        memset(i, 0, sizeof *i);
        memcpy(i->name, e->d_name, n);
        i->size = (uint64_t)s.st_blocks * 512;
        i->used = (uint64_t)s.st_mtimespec.tv_sec;
        i->current = !strcmp(i->name + HASH, version) || !strcmp(i->name + HASH, "-v0");
        total += i->size;
    }
    closedir(d);
    // The files of an image become one entry.
    qsort(all, count, sizeof *all, by_name);
    size_t images = 0;
    for (size_t i = 0; i < count; i++) {
        if (images && !strcmp(all[images - 1].name, all[i].name)) {
            all[images - 1].size += all[i].size;
            if (all[i].used > all[images - 1].used) all[images - 1].used = all[i].used;
        } else all[images++] = all[i];
    }
    qsort(all, images, sizeof *all, by_worth);
    // A sixteenth is left for what running programs note meanwhile.
    uint64_t top = limit(), room = top - top / 16;
    for (size_t i = 0; i < images && total + need > room; i++) {
        if (!strncmp(all[i].name, mine, HASH) || (all[i].current && all[i].used >= start)) continue;
        char name[MOST_NAME];
        static const char *const ends[] = { "", "-used", "-busy" };
        for (size_t k = 0; k < 3; k++) { snprintf(name, sizeof name, "%s%s", all[i].name, ends[k]); unlinkat((int)folder, name, 0); }
        total -= all[i].size;
    }
    free(all);
    return total + need <= room;
}

// The blocks of a translation are packed in pieces of whole blocks, see PIECE in cpu/src/jit.rt. Machine code gets to a bit more than
// a quarter of its size.
enum { PIECE = 0x10000 };
static uint64_t unpack(uint8_t *to, uint64_t size, const uint8_t *from, uint64_t packed) {
    // The working memory is one for all: the caller has the translator's lock.
    static uint8_t *work;
    if (!work && !(work = malloc(compression_decode_scratch_buffer_size(COMPRESSION_LZFSE)))) return 0;
    return compression_decode_buffer(to, size, from, packed, work, COMPRESSION_LZFSE);
}
extern uint64_t (*x86_unpacker)(uint8_t *, uint64_t, const uint8_t *, uint64_t);
__attribute__((constructor)) static void set(void) { x86_unpacker = unpack; }

// Packs what x86_ahead wrote, `size` bytes at `at`, in its place, and gives its new size. What doesn't get smaller stays as it was.
uint64_t mast_translations_pack(uint8_t *at, uint64_t size) {
    uint64_t *head = (uint64_t *)at, count = head[3], index = head[4], bytes = head[5];
    if (!count || head[6] || index + bytes != size) return size;
    const uint32_t (*table)[8] = (void *)(at + 64);
    const uint32_t *order = (const uint32_t *)(at + 64 + 32 * count);
    uint8_t *blocks = at + index, *to = malloc(bytes + bytes / 1024 + PIECE), *work = malloc(compression_encode_scratch_buffer_size(COMPRESSION_LZFSE));
    uint32_t (*list)[4] = malloc((bytes / (PIECE / 2) + 2) * sizeof *list);
    uint64_t pieces = 0, out = 0, first = 0, i = 0;
    while (to && work && list && i < count) {
        // As many whole blocks as fit. Where one begins the last one ends.
        uint64_t end = first;
        while (i < count) {
            uint64_t next = i + 1 < count ? (uint64_t)table[order[i + 1]][2] << 4 : bytes;
            if (next - first > PIECE) break;
            end = next, i++;
        }
        if (end == first) break;
        uint64_t raw = end - first, n = compression_encode_buffer(to + out, raw - 1, blocks + first, raw, work, COMPRESSION_LZFSE);
        if (!n) memcpy(to + out, blocks + first, n = raw);
        list[pieces][0] = (uint32_t)(first >> 4), list[pieces][1] = (uint32_t)raw, list[pieces][2] = (uint32_t)(out >> 4), list[pieces][3] = (uint32_t)n;
        pieces++, first = end;
        out += n;
        while (out & 15) to[out++] = 0;
    }
    // A block that is larger than a piece leaves all as it was.
    if (first == bytes && out + 16 * pieces < bytes) {
        memcpy(blocks, list, 16 * pieces);
        memcpy(blocks + 16 * pieces, to, out);
        head[4] = index + 16 * pieces, head[5] = out, head[6] = pieces;
        size = head[4] + head[5];
    }
    free(to), free(work), free(list);
    return size;
}
