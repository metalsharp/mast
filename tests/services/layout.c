// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// Prints the interfaces of a bridge as lines of C++ that layout.cpp compares with those of mingw-w64's headers. Runs on the Mac.
#include "../../include/mbi.h"
#include <dlfcn.h>
#include <stdio.h>
#include <string.h>
int main(int count, char **names) {
    void *library = count == 2 ? dlopen(names[1], RTLD_NOW) : NULL;
    mbi_bridge_entry_function entry = library ? (mbi_bridge_entry_function)dlsym(library, "mbi_bridge_entry") : NULL;
    if (!entry) { fprintf(stderr, "no bridge: %s\n", dlerror()); return 1; }
    const mbi_bridge *b = entry();
    for (size_t i = 0; i < b->interface_count; i++) {
        const mbi_interface *of = &b->interfaces[i];
        printf("BEGIN(%s, \"", of->name);
        for (int k = 0; k < 16; k++) printf("%02x", of->iid[k]);
        printf("\", %u)\n", of->method_count);
        for (uint32_t m = 0; m < of->method_count; m++) printf("METHOD(%s, %s, %u, \"%s\")\n", of->name, of->methods[m].name, m, of->methods[m].types);
        printf("END(%s)\n", of->name);
    }
    return 0;
}
