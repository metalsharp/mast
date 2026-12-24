/* Copyright 2026 MetalSharp
   SPDX-License-Identifier: AGPL-3.0-only

   installed.dll: stands for a DLL that an installer puts over one of Mast's. It says whether its own start-up code ran. */
#include <windows.h>
static int started;
BOOL WINAPI DllMain(HINSTANCE h, DWORD why, void *more) { if (why == DLL_PROCESS_ATTACH) started = 1; return TRUE; }
__declspec(dllexport) int mast_test_started(void) { return started; }
