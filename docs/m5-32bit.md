<sub>[Mast](../README.md) / [Docs](../README.md#docs) / 32-bit programs</sub>

# 32-bit programs

**How 32-bit x86 programs run on Mast's one 64-bit API.** 32-bit x86 moved from M6 to M5 on 2026-12-21, by the owner's decision: installers are 32-bit, Steam's among them,
and so are many games. This is the design. What is built and tested stands at the end.

| At a glance | |
| --- | --- |
| **State** | Built, but for a game: **no real 32-bit game has run yet** |
| **A process** | Is 32-bit or 64-bit for its whole life |
| **The API** | The same functions as for 64-bit programs, with a description of what differs |
| **Runs** | Steam and its installer, and the redistributables that it runs before games |
| **Doesn't** | D3DMetal, DLSS, ray tracing |

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="../assets/docs/narrow-space-dark.svg">
  <img src="../assets/docs/narrow-space-light.svg" width="100%" alt="Where things lie in a 32-bit process. Below 4 GB is what the program can reach: its image and DLLs, heaps, stacks, 32-bit thread and process blocks, stand-ins for objects, and windows onto native memory. Above 4 GB is what it never sees: the runtime's own memory, the 64-bit blocks, converted structures, the bridges and their objects. The limit is 0x7FFE0000, or 0xFFFF0000 for a program marked large address aware.">
</picture>

**On this page:** [The process](#the-process) · [The boundary](#the-boundary) · [Calls into the guest](#calls-into-the-guest) · [Bridges](#bridges) · [What a bridge has to add](#what-a-bridge-has-to-add) · [Exceptions](#exceptions) · [Order of work](#order-of-work) · [What is built and tested](#what-is-built-and-tested)

## The process

A process is 32-bit or 64-bit for its whole life, by its program's image (machine 0x14C). The process field `NARROW`
is 1 in a 32-bit one, and `s.narrow()` asks for it.

- **Addresses.** The low 4 GB belong to the guest already. In a narrow process everything the guest can get lies
  below 0x7FFE0000, or below 0xFFFF0000 when the program is marked large address aware. Memory of the runtime's own
  (`keep`, `scratch`) stays above, and the guest never sees an address of it.
- **Two TEBs and PEBs**, as under WoW64. The 64-bit ones are the runtime's, in the layout all code in `runtime/src`
  uses. The 32-bit ones are the guest's, at FS:[0]. What both have is carried over at the boundary: the last error on
  the way in and out, TLS slots by the functions that own them.
- **System DLLs.** `C:\Windows\SysWOW64` has 32-bit stub images made from the same table. In a narrow process
  `System32` in a path means `SysWOW64`, `Sysnative` means `System32`, and
  `Wow64DisableWow64FsRedirection` turns that off for a thread.
- **Registry.** `HKLM\Software` and the class roots lead to `Wow6432Node`, unless `KEY_WOW64_64KEY` asks otherwise.
- **What it is told.** `IsWow64Process` says yes; `GetSystemInfo` says x86 and `GetNativeSystemInfo` x64;
  `PROCESSOR_ARCHITECTURE` is x86, `PROCESSOR_ARCHITEW6432` AMD64, `ProgramFiles` is `C:\Program Files (x86)`.

## The boundary

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="../assets/docs/narrow-call-dark.svg">
  <img src="../assets/docs/narrow-call-light.svg" width="100%" alt="A 32-bit call into the 64-bit API. The program pushes its arguments in slots of 4 bytes. The stub does mov eax, number and syscall. narrow.rt reads the slots by the function's description. Structures with pointers in them are copied to the 64-bit layout. The function is the same one that 64-bit programs call. Then the structures are copied back, and the result goes to eax, edx:eax or st(0). A u32, ptr, handle and size take one slot, a u64 and f64 two.">
</picture>

The API stays one: 64-bit Rattle. A 32-bit stub enters it with an ordinary export number.

    8B FF 55 8B EC 5D    mov edi, edi / push ebp / mov ebp, esp / pop ebp
    B8 imm32             mov eax, number
    0F 05                syscall, in 32-bit mode Mast's own escape
    C2 imm16 or C3       ret n for stdcall, ret for cdecl

`runtime/src/narrow.rt` takes the call. For each export there is a description, made by `tools/signatures.py` from the
row's types and from `signatures/narrow`:

| Kind | On the guest's stack | What the function gets |
| --- | --- | --- |
| `u8` to `u32`, `bool`, `status` | one slot | zero-extended; `i32` sign-extended |
| `u64`, `i64`, `f64` | two slots | the value |
| `ptr`, `str`, `wstr` | one slot | zero-extended: the same address |
| `handle` | one slot | sign-extended, and a token turned back into the handle that it stands for |
| `size`: a `u64` that is SIZE_T, WPARAM, LPARAM, LRESULT, UINT_PTR | one slot | zero-extended; `long` for the signed ones |
| `in:NAME`, `out:NAME`, `io:NAME` | one slot | the address of a copy of the structure in the 64-bit layout |

Results go the other way: EAX, EDX:EAX for 64 bits, ST(0) for real numbers. A handle that needs more than 32 bits,
because it is an address of the runtime's, gets a token.

**Structures.** Only those that hold a pointer, a handle or a size differ between the two. `signatures/structures` has
them, written from Microsoft's documentation, one line each:

    NAME FIELD:KIND[*COUNT] …

A kind is one of the above, `u8`…`u64`, `f32`, `f64`, another structure's name, `bytes*N`, `self` for a field that holds the
structure's own size, `wide` for one that holds a size in the 64-bit layout, `ptr>NAME` for a pointer to one that is converted as
well and `ptr>NAME*FIELD` for an array whose count another field holds. Both layouts follow from the natural alignment
of the fields. The copies live in the thread's window, a piece of guest memory above 4 GB that is a stack, so `s.r64`
and the rest read them as they read anything.

**What stays in the guest's memory** and is used by both sides later (CRITICAL_SECTION, SRWLOCK, CONDITION_VARIABLE,
INIT_ONCE, SLIST_HEADER, OVERLAPPED, WSAOVERLAPPED, FILE) can't be copied. The functions that own it ask `s.narrow()`,
or go by the address: `s.part(at, wide, narrow)` is a field of an object at `at`, `s.word(at)` a word's size, `s.rp` and `s.wp` read
and write one. So the same function serves the guest's memory and the runtime's own copies above 4 GB.

**Functions of their own.** Where a description isn't enough, `NAME = own` in `signatures/narrow` sends the call to
`narrow_KIND.rt` with the raw slots: varargs, functions that take registers (`_ftol2`, `_CIsin`, `__chkstk`), exceptions.

## Calls into the guest

All go through `Guest::call`. In a narrow process it pushes 32-bit slots, and takes ESP back from the run's record, so
it doesn't matter whether the callee cleans up. An argument that is a structure's address is lent first with
`narrow::lend`, which makes the 32-bit copy on the guest's stack and takes changes back afterwards.

**Messages.** wParam and lParam of a message always travel in the guest's own layout, in queues and calls alike. Mast's
own window procedures turn a structure into the 64-bit layout when they take a message, and back into the guest's when they
send one. `signatures/messages` says which message has which structure, by window class where the numbers overlap.

**COM.** Objects of Mast's have vtables of 32-bit stubs with 4-byte entries in a narrow process, from the same
descriptions of methods. An interface of the guest's is called through `Guest::call`.

## Bridges

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="../assets/docs/narrow-objects-dark.svg">
  <img src="../assets/docs/narrow-objects-light.svg" width="100%" alt="Two stand-ins for objects between program and bridge. A proxy, when the program calls a native object: the program has a 32-bit pointer to 16 bytes below 4 GB with a table of 32-bit stubs, and the native object's method is looked up at each call. A face, when native code calls an object of the program's: the bridge has a 64-bit pointer to a table of 64-bit thunks, one for all interfaces, and the program's object's table is read at each call. There is one stand-in for each address, so comparing pointers works as on Windows.">
</picture>

A bridge is one arm64 library for both kinds of process. `bridge.conf` says with `narrow yes`, or `narrow` and names of
DLLs, that 32-bit programs can use it; without such a line it is skipped for them. All conversion is in C on the host's
side, driven by the types that `mbi.h` has for every function and method: `host/bridge-structures.c` has the layouts of
structures, `host/bridge-narrow.c` the calls. The runtime takes no part but to give memory and to run the guest.

**Images.** The bridge's DLL is a PE32 image whose exports are the stubs above. Their numbers have bit 30, as in a 64-bit
process, so `host/dispatch.s` sends them to `mast_native`, which hands them on to `mast_native_narrow`. `ret n` follows from
the types. Names have no decoration: those of the system's DLLs have none.

**Arguments.** One slot for each letter, two for `l`, `L` and `d`, a structure by value rounded up to 4 bytes. New letters say
what `L` and `p` can't: `z Z` for LPARAM and SIZE_T, `k` for handles, `S W` for text, `{in:NAME*2}` for structures and arrays,
of interfaces too, `_` for __cdecl. Results go to EAX, EDX:EAX or ST(0).

**Structures.** `mbi_structure` describes them in the format of `signatures/structures`, with kinds for what bridges have:
objects, functions, chains (Vulkan's `pNext`). The host works out both layouts when one is first used and compares the
64-bit size with the bridge's `sizeof`, so a wrong description is found at once. Copies for a call are on the native stack.
A structure with the same layout in both processes is passed as it is.

**Objects.** Two kinds of stand-ins, both without a state of their own:

- A *proxy* is what the program gets for a native object: 16 bytes below 4 GB with a 32-bit vtable of stubs, one vtable for
  each interface. A stub's number says the interface and the method; the function is read from the object's vtable at each
  call.
- A *face* is what native code gets for an object of the program's: its 64-bit vtable is one table of thunks for all
  interfaces, in `host/native.s`, whose number is the method's. The program's vtable is read at each call.

There is one proxy for each native address, whatever interfaces it is asked for, since programs compare pointers of base and
derived interfaces: `GetTexture` gives an IDirect3DBaseTexture9 that must equal the IDirect3DTexture9. When the same address
is given as an interface that has more methods, and the same ones first, the proxy's vtable becomes that one's; if the two
have nothing to do with each other, the address belongs to a new object, and the vtable becomes the new one's. So
QueryInterface keeps identity because the native one does, and nothing has to know when an object dies: a proxy that is left
over is right again for the next object at the address. They are never freed, since D3D11 has objects that live on
after the program's last Release. The cost is 16 bytes for each address that ever held an object. Faces are the same the
other way around, and a face that comes back to the program is its own object again.

**Memory.** Native memory that the program gets a pointer to is mapped a second time below 4 GB, with `mach_vm_remap`. That
works for memory of malloc and of Metal, the GPU's writes are seen, and it takes some 5 µs once. This is better than to ask
every bridge for memory below 4 GB from the start, which `allocate` still gives. A window is found again by the address, and is
right only if the kernel's object behind that address is still the same: the window itself keeps the object, so its number
can't be another's. Windows whose memory is gone from its first place are taken away when new ones are made. Bridges use
`low` with a size to map no more than a program needs, as address space is scarce. A pointer that is left as it is in a
result or a structure gets a window of its region, of 16 MB at most.

**Handles.** Those of Windows fit into 32 bits. An address of the bridge's own that the program only keeps gets a token, as
the runtime's handles do: 12 above a multiple of 16 from 0x5000000C on, which is no address of an object and no handle.

**Calls into the program.** `mast_run_guest` with a frame of 32-bit slots by the types. An address that the program can't
reach is copied to its stack if a description or `q`, `S` or `W` says how large it is, and else gets a window. The program's
functions that native code calls directly are found by the fault, as in a 64-bit process.

### What a bridge has to add

`include/mbi.h` has the exact words, `include/mbi.hpp` the same for C++, and `tests/bridge/echo.m` with `narrow.c` an example of
each. 64-bit programs notice nothing of all this.

1. **`narrow yes`** in `bridge.conf`, last, when the rest is done, or `narrow d3d9.dll …` for some of the DLLs. 32-bit programs
   know NVAPI as `nvapi.dll`: that is one more `dll` line and one more module with the same functions.
2. **Numbers of a pointer's size.** SIZE_T, UINT_PTR and Vulkan's size_t are `Z`, LPARAM and LONG_PTR `z`. An `L` left there
   takes two slots of the stack, and every argument after it is wrong. With mbi.hpp, `size_t` and `intptr_t` do it by
   themselves. Numbers of 64 bits in both, such as GPU addresses, VkDeviceSize and Vulkan's non-dispatchable handles, stay
   `L`: they are never `p` or `k`.
3. **Handles.** HANDLE, HWND and the bridge's own opaque pointers (VkDevice, cl_mem, GpImage *) are `k`. As a `p`, an address
   of the bridge's would become a window of its memory.
4. **Structures** with a pointer, an object, a handle or a SIZE_T in them get an `mbi_structure`, and the functions
   `{in:NAME}`, `{out:NAME}` or `{io:NAME}` in place of `p`; `out` only where the function reads nothing of it. Structures that are
   reached through them need one too. One of numbers only stays `p`, with 64-bit numbers too, since Windows aligns them to 8
   in both. A description whose size isn't `sizeof` isn't used, and Mast says so on stderr. Generate them where the bridge
   generates its tables; Vulkan's come from vk.xml, with `chain` for `pNext` and the value of `sType` as the tag.
5. **Arrays** of objects, pointers or handles, such as `ID3D11Buffer *const *`: `{in:ID3D11Buffer*2}`, and
   `{out:ID3D11Buffer*2}` where the function gives objects. As `p` they would be read as 64-bit pointers.
6. **By value.** A structure with a SIZE_T, such as D3D12_CPU_DESCRIPTOR_HANDLE, is `{by:NAME}`. Its value has to fit into 32
   bits, so a bridge that makes them from addresses needs numbers of its own when `host->narrow` is set. A method that gives a
   structure by a hidden pointer takes that as `{out:NAME}`.
7. **Memory for the program**, from Map, Lock, vkMapMemory and GetBuffer: `host->low(at, size)` maps just that much below 4 GB.
   Without it, a pointer in an `{out:…}` structure or a `p` result is mapped too, with up to 16 MB around it. A pointer that the
   program gives back, as to clEnqueueUnmapMemObject, is the low one: compare it with what `low` gave. Each such pointer
   costs about 1 µs, for Mast asks the kernel whether the memory is still the same, so a bridge whose program maps
   thousands of times a frame should have the buffers' memory from `allocate`, which is below 4 GB from the start.
8. **`_`** before the types of __cdecl functions: X3DAudio, CreateFX of XAPOFX, NVAPI and NGX. Everything else is __stdcall. The
   types of callbacks say it too.
9. **Callbacks** need types: `c` with a text in `refs`, or `call:TYPES` in a structure. Without them a function of the program's
   gets eight slots of 32 bits, which is right for few. Such a text has no `refs`, so it names its interfaces:
   `{by:IThing}` for an `O`, `{out:IThing}` for an `o`. A plain `O` there gives the program an object with only IUnknown's
   three methods, and its next call crashes; Mast warns of it. mbi.hpp does this by itself.
10. **By hand**, where no type can say it: the stream of CreatePipelineState, CheckFeatureSupport, GetPrivateData with an
    interface, a `void *` whose meaning a flag gives. Test `host->narrow` and use `structures_from_program`,
    `object_for_program`, `handle_for_program` and their counterparts.
11. **Between bridges.** What `program_export` gives is the program's 32-bit stub. A bridge that uses another one loads its
    library with dlopen and calls it natively.

The host has these functions only if its `size` covers them: `host->size > offsetof(mbi_host, narrow)`.

## Exceptions

x86 has no tables: a function links a record into the list at FS:[0]. `narrow_exception.rt` builds CONTEXT and
EXCEPTION_RECORD in the 32-bit layout, calls the handlers from the newest on, and unwinds with `RtlUnwind`. The runtime
of C and C++ for x86 (`_except_handler3` and `4`, `__CxxFrameHandler3`, `_CxxThrowException`, `_setjmp3`) follows from the
published behaviour.

## Order of work

1. The CPU's 32-bit mode; the stub images; the loader; the boundary with plain types: a console program runs.
2. Structures, messages and exceptions: a window with controls, then Steam's installer.
3. The C runtimes, COM and RPC: `steamservice.exe` and programs of Visual C++.
4. Bridges: a 32-bit Direct3D 9 and 11 program, then a 32-bit game.

## What is built and tested

As of 22 December 2026. Steps 1 to 3 are done, and step 4 but for the game: **no real 32-bit game has run yet.**

| What | How it was tested |
| --- | --- |
| The processor's 32-bit mode, x87 and MMX in the translator | `cpu/test/narrow.c`, `flat.c`, `low.h` |
| The boundary, structures, messages, exceptions, shared sections, handles, the security, loader, display and drawing functions | `tests/narrow/both.sh`: the same source as a 64-bit and a 32-bit program, with the same output |
| Visual C++'s runtimes, C++ exceptions and classes | `tests/narrow/cxx.sh`, `crt.sh` |
| COM, automation, RPC | `BITS=32 bash tests/ole/run.sh` |
| Mast's own bridges: audio, input, net, drawing, gdiplus | `BITS=32` with each one's `run.sh` |
| Mullion, DXVK, MetalVulkan, WineMetalGL, MetalCL | the engines' own harnesses in `src/`, with 32-bit builds of their programs |
| Steam's installer, to Finish; `steamservice.exe` | by hand, with a scripted mouse |

A process of one kind starts, waits for and shares objects with one of the other. Not there, or not known:

- D3DMetal is for 64-bit programs only, and so are NGX (DLSS) and ray tracing in the other engines.
- Host functions for real numbers don't follow a rounding mode that a 32-bit program set in MXCSR.
- `_expand` never makes a block smaller, and it isn't settled which of msvcrt's functions call the handler of invalid
  arguments.
- 1782 functions aren't in mingw-w64's headers, so `tests/narrow/run.sh` can't compare them.
- Type libraries aren't read in 32-bit programs. Direct input's force feedback there is untested.

---

← [M5](m5.md) · [Docs](../README.md#docs) · [Blood](blood.md) →
