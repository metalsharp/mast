// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// mbi.h: the Mast Bridge Interface. A bridge is a native arm64 library that implements DLLs of Windows, such as
// d3d11.dll, for programs that Mast runs. It includes this header and nothing else of Mast's.
//
// A bridge is a folder in Mast.framework's Bridges folder:
//
//     Bridges/<name>/bridge.conf     which DLLs it has, see below
//     Bridges/<name>/<library>       the library, which exports mbi_bridge_entry
//     Bridges/<name>/LICENSE         its licence, and whatever else it needs
//
// bridge.conf is lines of text; `#` begins a comment.
//
//     library libexample.dylib
//     dll d3d11.dll dxgi.dll         DLLs that this bridge implements. The line may come more than once.
//     order 50                       which bridge is tried first for a DLL: the lowest. 50 if there is no such line.
//     with dxgi.dll nvapi64.dll      the DLLs after the first come from this bridge only if the first one does too, for
//                                    DLLs that belong together where several bridges have them
//     shipped yes                    a DLL of the name beside the program is used before the bridge's
//     program nvngx.dll              for this DLL 64-bit programs get a file of Windows' own kind, Programs/nvngx.dll in the
//                                    bridge's folder, which shows in System32 with its signature and runs translated
//     narrow yes                     32-bit programs can use the bridge too, see "32-bit programs" below
//     narrow d3d9.dll nvapi.dll      they can use these DLLs of it. One that no `dll` line has is only for them
//
// Nothing of a bridge is loaded until a program loads one of its DLLs. If process_attach fails, the next bridge that
// has the DLL is tried.
//
// Calls. Mast makes each DLL's image from the bridge's exports. When the program calls one, Mast takes the arguments
// from where Windows' x64 convention has them and calls the native function in the Mac's arm64 convention, on the
// same thread, as the function's types say. Structures are passed by the address that the program gave, so a
// structure must have the layout that it has on x64 Windows: `long` has 32 bits there and wchar_t 16.
//
// COM. The program uses the bridge's objects directly: it reads the vtable, and when it calls a method, Mast finds
// the method's types and calls it as above. For that Mast must know which interface an object has, so the types say
// where a function gives an interface. No two methods with different types may share an address: link a bridge with
// -Wl,-no_deduplicate.
//
// Memory. The program can read and write memory that a bridge allocates with malloc or that Metal allocates, and read
// the constants of the bridge's images. Other memory needs `expose`.
//
// Callbacks. Native code may call functions and methods of the program as if they were native, on any thread. Mast
// sees the call and runs the program's code. Where the types say what is called ('c' and 'O' below), the call is made
// with its types; elsewhere it may have up to eight integers and pointers as arguments, and give one.
//
// Threads. When a thread of the program's calls, the function runs on that thread's native stack, of at least 32 MB, not
// on the program's own. A thread that the bridge makes may call the program without preparation: Mast makes it a thread
// of the program's at its first call, with a stack of the same size for its calls, until it ends.
//
// 32-bit programs. A process is 32-bit or 64-bit for its whole life, and `narrow` of mbi_host says which. The bridge is
// the same library for both: its code, its objects and its structures always have the 64-bit layout, and Mast converts at
// the crossing, by the types. In a 32-bit process everything that the program can reach lies below 4 GB and everything
// of the bridge's above, so the program never sees an address of the bridge's:
//
//   - An object of the bridge's is a small object below 4 GB to the program, which stands for it: the same one each time.
//     An object of the program's is an object with a 64-bit vtable to the bridge.
//   - A pointer to data goes to the bridge as it is. What it leads to must be the same in both layouts, so a structure
//     with a pointer, a handle, an object or a SIZE_T in it needs a description: see mbi_structure and `{` below.
//   - An address of the bridge's memory that the program gets, as the result of a function or in a structure, becomes a
//     second one below 4 GB for the same memory. The program must not use it after the memory is gone. That costs address
//     space, of which there is little: `low` does it for just the part that the program may use.
//   - A SIZE_T is 'Z' and not 'L', a HANDLE 'k' or 'p'.
//
// The structures here only ever grow at their end. `size` says how much of a structure its maker knew.
#pragma once
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define MBI_ABI_VERSION 1

// What was added to a structure that a bridge fills: a bridge from before it needn't name it.
#ifdef __cplusplus
#define MBI_ELSE(value) = value
#else
#define MBI_ELSE(value)
#endif

typedef int32_t mbi_status;
enum {
    MBI_OK = 0,
    MBI_FAILED = -1,
    MBI_BAD_ARGUMENT = -2,
    MBI_NO_ACCESS = -3,       // memory that isn't there or can't be used so
    MBI_NOT_FOUND = -4,
    MBI_NO_MEMORY = -5,
    MBI_TIMEOUT = 1,
};

// Types of a function: a letter for what it gives and then one for each argument, `this` first for a method.
//
//     v                nothing
//     b B  h H  i I    integers of 8, 16 and 32 bits, signed and not
//     l L              integers of 64 bits
//     f d              float and double
//     p                a pointer to data, or any other 64 bits
//     s<n>;            a structure of n bytes by value
//     F<n> D<n>        a structure of n (1 to 4) floats or doubles by value
//     o                a pointer to where the function puts an interface; `refs` has the mbi_interface
//     O                an interface, or as what a function gives, an interface; `refs` has the mbi_interface
//     q                a pointer to an IID
//     Q                a pointer to where the function puts an interface of the last `q`'s IID
//     c                a function of the program's; `refs` has its types as text, or NULL
//     z Z              integers of a pointer's size, signed and not: LPARAM, SSIZE_T; SIZE_T, UINT_PTR
//     k                a handle: one of the program's, or an address of the bridge's own that the program only keeps and
//                      gives back, such as a GpImage *
//     S W              text that ends with a zero, of 8 or 16 bits for each character
//     {in:NAME}        a pointer to a structure that the bridge describes, which the function reads,
//     {out:NAME}       fills,
//     {io:NAME}        or both. NAME may also be an interface's name, for a pointer to a pointer to an object, or a kind
//                      of mbi_structure's: {out:ptr} is a void **, {in:handle} a const HANDLE *
//     {in:NAME*2}      an array, with as many as the argument number 2 says. The first is 0, for a method its object
//     {out:NAME*@2}    with as many as the 32-bit number that argument 2 points to says. After the call it says how many
//                      there are
//     {in:NAME*=4}     with 4
//     {by:NAME}        a structure that the bridge describes, by value; with an interface's name an 'O' of it, for the
//                      types of callbacks, which are text and have no `refs`: {out:NAME} is their 'o'
//
// A `_` before all of them says that the function has C's calling convention, __cdecl, in a 32-bit program. Without it
// it is __stdcall, which nearly everything is.
//
// A `%` before all of them says that the bridge's own code has x64 Windows' convention for this function instead of the
// Mac's, as Apple's D3DMetal does. It only means something in the build for Rosetta 2.
//
// In a 64-bit process z and Z are as l and L, and k, S, W and {…} as p, but for {out:NAME*…} of an interface: Mast
// learns of the objects there as from an 'o'. A version of Mast whose mbi_host ends before `narrow` doesn't know these.
//
// `refs` has one entry for each o, O and c, in their order, what the function gives first. An entry may be NULL.
typedef struct mbi_function {
    const char *name;
    const char *types;
    const void *const *refs;
} mbi_function;

typedef struct mbi_interface {
    uint8_t iid[16];                // as in memory on Windows
    const char *name;
    const mbi_function *methods;    // the whole vtable's, those of what it inherits first
    uint32_t method_count;
} mbi_interface;

typedef struct mbi_export {
    const char *name;               // NULL for one that has only an ordinal
    void *function;                 // NULL with types such as "=other.Name": the program gets that function of other.dll
    const char *types;
    const void *const *refs;
    uint32_t ordinal;               // 0: Mast picks one
} mbi_export;

typedef struct mbi_module {
    const char *name;               // such as "d3d11.dll"
    const mbi_export *exports;
    size_t export_count;
    const char *version;            // such as "10.0.19041.1", or NULL
} mbi_module;

// A structure that isn't the same in 32-bit and 64-bit programs. `fields` has them all in order, with spaces between:
//
//     NAME:KIND            and the kinds are
//     u8 u16 u32 i8 i16 i32 u64 i64 f32 f64
//     size long            integers of a pointer's size: SIZE_T, UINT_PTR; LPARAM
//     ptr                  a pointer to data that is the same in both. One to the bridge's memory is as described above
//     str wstr             a pointer to text that ends with a zero
//     handle               as 'k' above
//     object:INTERFACE     a pointer to an object
//     call:TYPES           a function of the program's, with its types as above
//     OTHER                another structure that is described, itself
//     ptr>OTHER            a pointer to one. `ptr>OTHER*FIELD` to as many as the field of that name says, and
//                          `ptr>OTHER*=4` to 4. OTHER may also be a kind, or `object:INTERFACE`: for arrays of them
//     chain                a pointer to a structure whose first field, a u32, is the `tag` of its description, as in
//                          Vulkan. One that no description has the tag of is left out: its second field is a chain too
//     self                 a u32 that holds the structure's own size. `self:size` a SIZE_T that does
//     bytes*16             anything else that is the same in both: so many bytes, not aligned
//     KIND*4               four of any of these
//     union:A@FIELD=1,2|B@FIELD=3|C
//                          a union, whose member is of kind A if the field FIELD, which must come before or after it in
//                          the same structure, is 1 or 2, and so on. `&4` instead of `=4`: if it has that bit. The last
//                          may have no condition
//     pack=4               as #pragma pack does
//
// Fields are aligned as compilers for Windows do it.
typedef struct mbi_structure {
    const char *name;
    const char *fields;
    uint32_t size;                  // sizeof, in the bridge. If the fields come to another, Mast says so and doesn't use it
    uint32_t tag;                   // for `chain`
} mbi_structure;

typedef uint64_t mbi_addr;          // an address in the program; every one is also an address in the process
typedef uint64_t mbi_handle;        // a HANDLE
typedef uint64_t mbi_hwnd;

enum { MBI_READ = 1, MBI_WRITE = 2 };

// An object that threads wait for, which a HANDLE of the program's led to.
typedef struct mbi_object mbi_object;

typedef struct mbi_window {
    uint32_t size;                  // set by the bridge: sizeof(mbi_window)
    int32_t width, height;          // the client area, in the program's pixels
    int32_t screen_x, screen_y;     // where its corner is on the program's screen
    uint32_t visible;               // whether the program shows it and it isn't minimized
    uint32_t active;                // whether it, or the window that it is in, has the keyboard
    uint32_t full_screen;           // whether `window_full_screen` is on for it
    uint32_t occluded;              // whether none of it can be seen on the Mac's screen
    uint32_t top_level;
    double backing_scale;           // the Mac's pixels to one of the program's
    int32_t outer_x, outer_y, outer_width, outer_height;    // with its frame, on the program's screen: GetWindowRect's
    uint32_t display;               // the display that most of it is on, as mbi_display's `id`; 0 if it is on none
} mbi_window;

typedef struct mbi_display_mode {
    uint32_t width, height;
    uint32_t refresh_numerator, refresh_denominator;
} mbi_display_mode;

typedef struct mbi_display {
    uint32_t size;                  // set by the bridge: sizeof(mbi_display)
    uint32_t id;                    // the CGDirectDisplayID
    uint16_t name[32];              // the device's name, "\\.\DISPLAY1", UTF-16
    mbi_handle monitor;             // the HMONITOR
    int32_t x, y, width, height;    // where it is on the program's screen, in the program's pixels
    mbi_display_mode mode;          // the mode it has now
    uint32_t mode_count;
    float sdr_nits, max_nits, max_full_nits, min_nits;
    float headroom;                 // how much brighter than SDR white it can get now: 1 without HDR
    uint32_t hdr;                   // whether it can show HDR at all
    float red[2], green[2], blue[2], white[2];  // its primaries, CIE xy
    uint32_t variable_refresh;      // whether its refresh rate follows what is shown
} mbi_display;

typedef enum mbi_window_event {
    MBI_WINDOW_RESIZED = 1,         // or moved to a display with another scale
    MBI_WINDOW_SHOWN,
    MBI_WINDOW_HIDDEN,
    MBI_WINDOW_ACTIVATED,
    MBI_WINDOW_DEACTIVATED,
    MBI_WINDOW_DESTROYED,           // its layer is gone after this; the last event
    MBI_WINDOW_OCCLUSION,           // `occluded` changed
    MBI_WINDOW_DISPLAY,             // it is on another display, or its display's mode, brightness or HDR changed
} mbi_window_event;
typedef void (*mbi_window_callback)(void *context, mbi_hwnd window, mbi_window_event event);

// What a layer shows, for `layer_configure`.
typedef enum mbi_color_space {
    MBI_COLOR_SRGB = 0,             // SDR
    MBI_COLOR_SCRGB_LINEAR = 1,     // 16-bit floats, linear, 1.0 is 80 nits
    MBI_COLOR_HDR10_PQ = 2,         // BT.2020 primaries, PQ
    MBI_COLOR_BT2020 = 3,           // BT.2020 primaries, SDR
    MBI_COLOR_SRGB_LINEAR = 4,      // SDR, linear
} mbi_color_space;

// What the keyboard and the mouse did while one of the program's windows had them, before any of Windows' rules about
// messages: for DirectInput and its like.
typedef enum mbi_input_kind {
    MBI_INPUT_KEY = 1,
    MBI_INPUT_MOVE,                 // x and y: how far, as the mouse counts it, without the pointer's acceleration
    MBI_INPUT_BUTTON,               // code: 0 left, 1 right, 2 middle, then the others
    MBI_INPUT_WHEEL,                // x and y: 120 for each notch, to the right and away from the person
} mbi_input_kind;
typedef struct mbi_input {
    uint32_t size;
    mbi_input_kind kind;
    uint32_t code;                  // of a key: its scan code, with 0x100 for one with the prefix E0
    uint32_t down;                  // 1 pressed, 0 let go
    int32_t x, y;
    uint64_t time;                  // QueryPerformanceCounter's, in units of 100 ns
} mbi_input;
// Called in order on a thread that must not wait: it can't call the program's code or the runtime.
typedef void (*mbi_input_callback)(void *context, const mbi_input *input);

typedef struct mbi_input_device {
    uint32_t size;
    uint32_t vendor, product, version;
    uint16_t usage_page, usage;
    uint32_t preparsed_size;
    const char *path;               // of its interface, as CreateFile takes it, UTF-8
    const void *preparsed;          // what hid.dll's HidP_ functions take
} mbi_input_device;

typedef struct mbi_layer_config {
    uint32_t size;                  // set by the bridge: sizeof(mbi_layer_config)
    uint32_t drawable_width, drawable_height;
    uint32_t pixel_format;          // an MTLPixelFormat
    mbi_color_space color_space;
    uint32_t tearing;               // 1: show a drawable at once rather than with the display
    uint32_t drawable_count;        // 2 or 3
    uint32_t opaque;
    float max_nits;                 // of the content, for HDR10, or 0
} mbi_layer_config;

typedef enum mbi_log_level { MBI_LOG_ERROR = 1, MBI_LOG_WARNING, MBI_LOG_INFO, MBI_LOG_TRACE } mbi_log_level;

// What Mast provides. Every function can be called on any thread, and none while the bridge holds a lock that a
// window callback of its own needs.
typedef struct mbi_host {
    uint32_t abi_version;
    uint32_t size;

    // Memory of the program's, checked: whether the program itself could read or write it.
    mbi_status (*read)(mbi_addr from, void *to, size_t size);
    mbi_status (*write)(mbi_addr to, const void *from, size_t size);
    void *(*map)(mbi_addr at, size_t size, uint32_t access);
    // Lets the program use memory that Mast doesn't recognize, and takes that back before the memory goes.
    // Whole pages of 4 KB are meant.
    mbi_status (*expose)(const void *at, size_t size, uint32_t access);
    void (*conceal)(const void *at, size_t size);
    // Memory of the program's own, as VirtualAlloc gives.
    mbi_status (*allocate)(size_t size, void **out);
    void (*release)(void *at);

    // Functions and objects.
    // Interfaces beyond those that the bridge's table has.
    mbi_status (*add_interfaces)(const mbi_interface *interfaces, size_t count);
    // Tells which interface an object has, where no types say it.
    mbi_status (*expose_object)(void *object, const mbi_interface *interface);
    // The address by which the program can call a native function, for functions such as vkGetInstanceProcAddr.
    mbi_addr (*function_for_program)(void *function, const char *types, const void *const *refs);
    // The same of an export: by the DLL's name and the export's.
    mbi_addr (*export_for_program)(const char *module, const char *name);
    // Says what types a function of the program's has that native code will call.
    mbi_status (*describe_program_function)(mbi_addr function, const char *types, const void *const *refs);
    // Calls a function of the program's. `arguments` has 64 bits for each; a float is in the low 32.
    uint64_t (*call_program)(mbi_addr function, const char *types, const uint64_t *arguments);
    // Native threads are taken in at their first call of the program's code; this does it earlier.
    mbi_status (*thread_attach)(void);
    void (*thread_detach)(void);
    uint32_t (*get_last_error)(void);
    void (*set_last_error)(uint32_t error);

    // Handles. An mbi_object keeps its object until object_close, also after the program closed the handle.
    mbi_status (*object_open)(mbi_handle handle, mbi_object **out);
    mbi_status (*event_create)(int manual_reset, int set, mbi_handle *handle, mbi_object **out);
    mbi_status (*semaphore_create)(uint32_t count, uint32_t most, mbi_handle *handle, mbi_object **out);
    void (*event_set)(mbi_object *object);
    void (*event_reset)(mbi_object *object);
    mbi_status (*semaphore_release)(mbi_object *object, uint32_t count);
    mbi_status (*object_wait)(mbi_object *object, uint32_t milliseconds);  // 0xFFFFFFFF: as long as it takes
    void (*object_close)(mbi_object *object);
    mbi_status (*handle_close)(mbi_handle handle);

    // Windows.
    mbi_status (*window_info)(mbi_hwnd window, mbi_window *out);
    // The window's CAMetalLayer, which Mast makes at the first call, sizes with the window and shows above what the
    // program draws with GDI. It stays until the window goes, and is retained for the caller. NULL if there is no
    // such window.
    //
    // A layer has three drawables at most, and one that was taken is held until its frame has been replaced on the display. So
    // give the GPU a frame's work first, then take the drawable, and commit what draws on it before the next one is taken,
    // also when frames come in pairs. The GPU's queues wait for each other, so nobody has to wait for the work before that. A
    // bridge that takes a drawable and only then starts long work gets 96 frames a second at 144 Hz and 40 at 60 Hz, or
    // fewer, and one that takes two at once after the work gets 30 to 40 at 60 Hz.
    void *(*window_layer)(mbi_hwnd window);
    mbi_status (*layer_configure)(mbi_hwnd window, const mbi_layer_config *config);
    mbi_status (*window_events)(mbi_hwnd window, mbi_window_callback callback, void *context);
    // No event comes after this returns, so `context` may go then. It waits for one that is on its way, but in a callback itself.
    void (*window_events_end)(mbi_hwnd window, mbi_window_callback callback, void *context);
    // Gives the window the whole of the program's screen, without a frame, or puts it back. With a mode, the program's
    // screen has that size until then; with NULL, the size that it has. Mast does it as the Mac does full screen: the
    // display's own mode doesn't change, and what is drawn is scaled to it. The window's thread gets the messages that
    // it gets on Windows, WM_DISPLAYCHANGE and WM_SIZE among them, before this returns.
    mbi_status (*window_full_screen)(mbi_hwnd window, int on, const mbi_display_mode *mode);
    mbi_status (*window_resize)(mbi_hwnd window, uint32_t width, uint32_t height);
    // Waits for the display's next refresh, and gives its time in nanoseconds of mach_absolute_time's clock.
    mbi_status (*wait_for_refresh)(mbi_hwnd window, uint64_t *time);

    // Displays, by number from 0. display_info gives MBI_NOT_FOUND after the last.
    mbi_status (*display_info)(uint32_t number, mbi_display *out);
    mbi_status (*display_mode)(uint32_t number, uint32_t mode, mbi_display_mode *out);

    // The program.
    // A folder of the bridge's own for this program's caches, which exists: its size with the final 0, whether or
    // not it fits.
    size_t (*cache_folder)(char *to, size_t room);
    size_t (*program_path)(char *to, size_t room);      // the .exe, a path of the Mac's
    size_t (*program_name)(char *to, size_t room);      // such as "game.exe"
    // What the person or the program's profile set for this bridge, or 0 if nothing is set.
    size_t (*setting)(const char *name, char *to, size_t room);
    // Turns a path of the program's, UTF-16 and zero-ended, into one of the Mac's.
    size_t (*mac_path)(const uint16_t *path, char *to, size_t room);
    // A function that one of the program's or the system's DLLs exports, as LoadLibrary and GetProcAddress give it, or
    // 0: for `call_program`. Memory that the program frees with CoTaskMemFree comes from CoTaskMemAlloc so.
    mbi_addr (*program_export)(const char *module, const char *name);

    void (*log)(mbi_log_level level, const char *message);
    int (*log_wanted)(mbi_log_level level);

    // A new handle of the program's for an object.
    mbi_status (*object_handle)(mbi_object *object, mbi_handle *out);
    // Waits for the next refresh of a display, by its number, as wait_for_refresh does for a window's.
    mbi_status (*display_wait)(uint32_t number, uint64_t *time);
    mbi_status (*input_events)(mbi_input_callback callback, void *context);
    void (*input_events_end)(mbi_input_callback callback, void *context);
    // A device other than the mouse and the keyboard, for user32's raw input: its handle there, then its reports, each
    // with the report's number first, 0 if it has none.
    uint64_t (*input_device)(const mbi_input_device *device);
    void (*input_device_gone)(uint64_t handle);
    int (*input_report)(uint64_t handle, const void *report, size_t size);
    // What the program has for itself alone, as DirectInput's exclusive devices: 1 the mouse, 2 the keyboard. Its windows
    // get no messages of those until this is called with 0.
    void (*input_exclusive)(uint32_t devices);

    // 32-bit programs, see above. All of this works in a 64-bit process too, where nothing is converted.
    uint32_t narrow;                // 1 in a 32-bit process, before process_attach already
    // The address by which the program can use `size` bytes of the bridge's memory, at `at`: `at` itself if the program
    // reaches that. Else the same memory below 4 GB, found again at each call, and there for as long as the bridge has the
    // memory. NULL if there is no room. `allocate` gives memory that is below 4 GB from the start, at a multiple of
    // 64 KB, which Metal can make buffers of without a copy.
    void *(*low)(const void *at, size_t size);
    // Descriptions beyond those that the bridge's table has.
    mbi_status (*add_structures)(const mbi_structure *structures, size_t count);
    // For what no types can say. What the program gets for an object of either side, and the other way.
    mbi_addr (*object_for_program)(void *object, const mbi_interface *of);
    void *(*object_from_program)(mbi_addr object, const mbi_interface *of);
    uint64_t (*handle_for_program)(uint64_t handle);
    uint64_t (*handle_from_program)(uint64_t handle);
    // `count` structures of the program's as the bridge has them, until the function that the program called returns, and
    // NULL outside of one. In a 64-bit process that is `at` itself.
    void *(*structures_from_program)(const char *name, mbi_addr at, uint32_t count);
    mbi_status (*structures_to_program)(const char *name, const void *from, mbi_addr to, uint32_t count);

    // A layer for frames that DirectComposition puts into a window: a number that window_info, window_layer, layer_configure and
    // window_events take as they take a window. It has the size that layer_configure last gave. 0 if there is none. The program's dcomp.dll
    // finds it as private data of the swap chain, 8 bytes under {7B1F3A52-4D1E-4C0B-9A61-4D6173744443}.
    mbi_hwnd (*composition_surface)(uint32_t width, uint32_t height);
    void (*composition_surface_end)(mbi_hwnd surface);
} mbi_host;

// What the bridge provides.
typedef struct mbi_bridge {
    uint32_t abi_version;           // MBI_ABI_VERSION
    uint32_t size;                  // sizeof(mbi_bridge)
    const char *name, *version, *license;
    const mbi_module *modules;
    size_t module_count;
    const mbi_interface *interfaces;
    size_t interface_count;
    // Called once, before any other function of the bridge's. What isn't MBI_OK keeps the bridge from being used.
    mbi_status (*process_attach)(const mbi_host *host);
    // Called as the process ends, when no more code of the program's runs; may be NULL.
    void (*process_detach)(void);
    const mbi_structure *structures MBI_ELSE(nullptr);
    size_t structure_count MBI_ELSE(0);
} mbi_bridge;

// The one function that a bridge's library exports for Mast.
const mbi_bridge *mbi_bridge_entry(void);
typedef const mbi_bridge *(*mbi_bridge_entry_function)(void);

#ifdef __cplusplus
}
#endif
