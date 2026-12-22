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
// The structures here only ever grow at their end. `size` says how much of a structure its maker knew.
#pragma once
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define MBI_ABI_VERSION 1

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
    void *function;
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
    void *(*window_layer)(mbi_hwnd window);
    mbi_status (*layer_configure)(mbi_hwnd window, const mbi_layer_config *config);
    mbi_status (*window_events)(mbi_hwnd window, mbi_window_callback callback, void *context);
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
} mbi_bridge;

// The one function that a bridge's library exports for Mast.
const mbi_bridge *mbi_bridge_entry(void);
typedef const mbi_bridge *(*mbi_bridge_entry_function)(void);

#ifdef __cplusplus
}
#endif
