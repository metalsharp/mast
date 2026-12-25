// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// What host/bridge.c, host/bridge-ui.m, host/native.s and `runtime/src/bridge.rt` share.
#pragma once

// The runtime asks: mast_bridge(thread, what, a, b, c, d, e, f). It holds the runtime's lock.
#define BRIDGE_HAS 1          // a: a DLL's name, a C string: 0 no bridge has it, 1 one has, 2 and comes before the program's, 3 and also before one that the program names with its folder. b: see BRIDGE_IMAGE
#define BRIDGE_IMAGE 2        // a: the name. b: the number of the person's own engine whose DLL asks, or 0, and 0x100 if it asks for the one after its own. The descriptor of the DLL's image, plus 1, or 0, and in the upper half the number of the person's own engine that gave it. It lets the lock go meanwhile.
#define BRIDGE_FETCH 3        // a: an address that the guest jumped to: where the guest's stub of that function is, or 0
#define BRIDGE_TOUCH 4        // a: an address that the guest read (b 0) or wrote (b 1): 1 if it may now
#define BRIDGE_NAME 5         // a: the number of a native function: its name, a C string
#define BRIDGE_WINDOW 6       // a: a window, b: an mbi_window_event
#define BRIDGE_END 7          // the process ends
#define BRIDGE_LIST 8         // a: a DLL's name: the name of the bridge that has it; or 0, and b: a number from 0: a bridge's name
#define BRIDGE_REMOTE 10      // a: a window in one of this process's, b: the number of the frames that it shows, or 0
#define BRIDGE_SERVE 11       // a: the name that this process takes others' frames by, a C string
#define BRIDGE_FILE 12        // a: a DLL's name: the path of a file that shows as it in the system's folder, a C string, or 0; b: 1 for a 64-bit program's DLL in any process
#define BRIDGE_FILES 13       // a: where the names of all DLLs go that this process can have from bridges, b: room, and 1 << 32 for those of 64-bit programs in any process: their size
#define BRIDGE_TOGETHER 14    // a: a DLL's name: from now on the DLLs of bridges without it come from those with it, where these have them
#define BRIDGE_TABLE 15       // a: an address, b: a size << 32 | a protection of Windows', or 0 to look only: how memory with vtables of bridges' was protected, or 0 if it is none
#define BRIDGE_EXPORT 9       // a: a DLL's name, b: a function's, or #N: whether its bridge has it, for `mast check`

// The C side asks the runtime: mast_bridge_ask(thread, what, a, b, c, d), with the runtime's lock held.
#define ASK_STUBS 1           // 64 KB of the guest's memory that it can run
#define ASK_CALL 2            // a: a guest function, b: its 64-bit arguments, c: how many. What it gave
#define ASK_THREAD 3          // the records of a new thread for a native thread, or 0
#define ASK_THREAD_BEGIN 4    // on that thread, as it begins
#define ASK_THREAD_END 5      // and as it ends
#define ASK_READABLE 6        // a: where, b: size, c: 1 read, 2 write: whether the guest may
#define ASK_OBJECT_OPEN 7     // a: a handle: the object, with a reference, or 0
#define ASK_OBJECT_CLOSE 8    // a: the object
#define ASK_EVENT_NEW 9       // a: whether it stays set, b: whether it is set, c: where the object goes: the handle
#define ASK_SEMAPHORE_NEW 10  // a: the count, b: the most, c: where the object goes: the handle
#define ASK_SET 11            // a: an event, b: 1 or 0
#define ASK_RELEASE 12        // a: a semaphore, b: by how many: 1 if it could
#define ASK_WAIT 13           // a: an object, b: milliseconds: 0 when it came, 258 when the time passed
#define ASK_HANDLE_CLOSE 14   // a: a handle
#define ASK_ERROR 15          // GetLastError; with a 1, SetLastError(b)
#define ASK_WINDOW 16         // a: a window, b: where numbers go, see ASK_WINDOW_ below: 1 if there is such a window
#define ASK_LAYER 17          // a: a window: from now on the runtime tells of its changes
#define ASK_ALLOCATE 18       // a: a size: memory of the guest's
#define ASK_FREE 19           // a: that memory
#define ASK_RESIZE 20         // a: a window, b: width, c: height, of the client area
#define ASK_PATH 21           // a: a path of the guest's, UTF-16, b: where the Mac's goes, c: room: its size, or 0
#define ASK_SETTING 22        // a: the bridge's name, b: the setting's name, c: where it goes, d: room: its size, or 0
#define ASK_PROGRAM 23        // a: where the program's path on the Mac goes, b: room: its size
#define ASK_HANDLE_NEW 25     // a: an object: a new handle for it, or 0
#define ASK_EXPORT 24         // a: a DLL's name, b: a function's, C strings: the function's address, or 0

#define ASK_INPUT_DEVICE 26   // a: an mbi_input_device: its handle for raw input
#define ASK_INPUT_GONE 27     // a: that handle
#define ASK_FULL 29           // a: a window, b: whether it fills the screen, c: the mode, width | height << 32, or 0 for the one there is
#define ASK_SCREEN 30         // the size of the program's screen, width | height << 32
#define ASK_INPUT_REPORT 28   // a: that handle, b: a report, c: its size: 1 if the program wants them

#define ASK_REMOTE 31         // a: a window in one of another process, b: where the name goes that that one takes frames by
#define ASK_PUT 33            // a: where in the guest's memory, b: 64 bits, which go there even if the guest may only read it
#define ASK_REMOTE_LAYER 32   // a: that window, b: the number that its frames have, or 0
#define REMOTE_NAME 64

// ASK_WINDOW's numbers.
#define WINDOW_SLOT 0         // the top-level window's slot in host/ui.m
#define WINDOW_X 1            // the client area in the top-level window's surface
#define WINDOW_Y 2
#define WINDOW_WIDTH 3
#define WINDOW_HEIGHT 4
#define WINDOW_SCREEN_X 5
#define WINDOW_SCREEN_Y 6
#define WINDOW_VISIBLE 7
#define WINDOW_ACTIVE 8
#define WINDOW_TOP 9          // whether it is a top-level window
#define WINDOW_OUTER_X 10
#define WINDOW_OUTER_Y 11
#define WINDOW_OUTER_WIDTH 12
#define WINDOW_OUTER_HEIGHT 13
#define WINDOW_FOREIGN 14     // whether that is another process's
#define WINDOW_NUMBERS 15

// A stub's number has this bit, and the bit of Mast's own exports clear.
#define NATIVE_BIT 0x40000000
