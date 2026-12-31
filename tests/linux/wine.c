// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// wine.c: what Mast's Linux engine tells a Linux program it is: Wine's variables, Wine's version functions (by name in the
// program and in libwine.so.1, also named ntdll.so), and a library with Wine in its name in the maps. Windows programs
// are not part of this: theirs is Mast's Windows runtime.
#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static int bad;
static int check(const char *what, int good) { printf("%s %s\n", good ? "ok " : "BAD", what); fflush(stdout); bad |= !good; return good; }

int main(void) {
    const char *prefix = getenv("WINEPREFIX"), *loader = getenv("WINELOADER"), *server = getenv("WINESERVER"), *arch = getenv("WINEARCH");
    struct stat s;
    check("WINEPREFIX is a folder", prefix && *prefix && !stat(prefix, &s) && S_ISDIR(s.st_mode));
    check("WINELOADER can be run", loader && *loader && !access(loader, X_OK));
    check("WINESERVER can be run", server && *server && !access(server, X_OK));
    check("WINEARCH is win64", arch && !strcmp(arch, "win64"));

    const char *(*version)(void) = (const char *(*)(void))dlsym(RTLD_DEFAULT, "wine_get_version");
    const char *(*build)(void) = (const char *(*)(void))dlsym(RTLD_DEFAULT, "wine_get_build_id");
    void (*host)(const char **, const char **) = (void (*)(const char **, const char **))dlsym(RTLD_DEFAULT, "wine_get_host_version");
    const char *v = version ? version() : NULL, *b = build ? build() : NULL, *sysname = NULL, *release = NULL;
    if (host) host(&sysname, &release);
    check("wine_get_version says a version", v && *v);
    check("wine_get_build_id says what it is", b && *b);
    check("wine_get_host_version says the host", sysname && *sysname && release && *release);
    printf("wine %s (%s) on %s %s\n", v ? v : "-", b ? b : "-", sysname ? sysname : "-", release ? release : "-");

    void *lib = dlopen("ntdll.so", RTLD_NOW);
    const char *(*lib_version)(void) = lib ? (const char *(*)(void))dlsym(lib, "wine_get_version") : NULL;
    check("ntdll.so is a Wine library with wine_get_version", lib && lib_version && lib_version() && v && !strcmp(lib_version(), v));

    int wine_in_maps = 0;
    FILE *maps = fopen("/proc/self/maps", "r");
    for (char line[512]; maps && fgets(line, sizeof line, maps);) if (strstr(line, "libwine.so.1")) wine_in_maps = 1;
    if (maps) fclose(maps);
    check("libwine.so.1 is in /proc/self/maps", wine_in_maps);

    printf("%s\n", bad ? "FAILED" : "wine ok");
    return bad;
}
