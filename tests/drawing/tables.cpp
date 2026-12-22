// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// tables LIBRARY: a bridge's interfaces as text, for tables.py: a line for each, and one for each of its methods with
// its place in the table and its types.
#include "../../include/mbi.h"
#include <cstdio>
#include <dlfcn.h>
#include <initializer_list>

int main(int count, char **arguments) {
    void *library = count > 1 ? dlopen(arguments[1], RTLD_NOW) : nullptr;
    auto entry = library ? reinterpret_cast<mbi_bridge_entry_function>(dlsym(library, "mbi_bridge_entry")) : nullptr;
    if (!entry) { fprintf(stderr, "%s\n", dlerror()); return 1; }
    const mbi_bridge *b = entry();
    for (size_t i = 0; i < b->interface_count; i++) {
        const mbi_interface &f = b->interfaces[i];
        printf("interface %s ", f.name);
        for (int k : { 3, 2, 1, 0, -1, 5, 4, -1, 7, 6, -1, 8, 9, -1, 10, 11, 12, 13, 14, 15 }) if (k < 0) printf("-"); else printf("%02x", f.iid[k]);
        printf("\n");
        for (uint32_t k = 0; k < f.method_count; k++) printf("method %s %u %s\n", f.methods[k].name, k, f.methods[k].types);
    }
    for (size_t i = 0; i < b->module_count; i++) for (size_t k = 0; k < b->modules[i].export_count; k++) printf("export %s %s\n", b->modules[i].name, b->modules[i].exports[k].name);
}
