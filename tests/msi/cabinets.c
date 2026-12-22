// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// cabinet.dll's FDI with a cabinet that make.py writes (MSZIP, LZX and stored), and the Restart Manager.
#include <windows.h>
#include <fdi.h>
#include <restartmanager.h>
#include <fcntl.h>
#include <io.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static unsigned sum, count;
static char wrote[64];
static int stop;

static void *__cdecl take(ULONG n) { return malloc(n); }
static void __cdecl give(void *p) { free(p); }
static INT_PTR __cdecl open_it(char *n, int flags, int mode) { return _open(n, flags, mode); }
static UINT __cdecl read_it(INT_PTR f, void *p, UINT n) { return _read((int)f, p, n); }
static UINT __cdecl write_it(INT_PTR f, void *p, UINT n) {
  for (UINT i = 0; i < n; i++) sum = sum * 31 + ((unsigned char *)p)[i];
  count += n;
  return _write((int)f, p, n);
}
static int __cdecl close_it(INT_PTR f) { return _close((int)f); }
static long __cdecl seek_it(INT_PTR f, long to, int how) { return _lseek((int)f, to, how); }

static INT_PTR __cdecl told(FDINOTIFICATIONTYPE kind, PFDINOTIFICATION n) {
  if (strcmp(n->pv, "mine")) printf("  the user's value is wrong\n");
  switch (kind) {
  case fdintCABINET_INFO:
    printf("  cabinet: next '%s' disk '%s' set %u number %u\n", n->psz1, n->psz2, n->setID, n->iCabinet);
    return 0;
  case fdintCOPY_FILE:
    printf("  %s: %ld bytes, date %04x time %04x attributes %x folder %u\n", n->psz1, n->cb, n->date, n->time, n->attribs, n->iFolder);
    if (stop) return -1;
    if (!strcmp(n->psz1, "long")) return 0;
    snprintf(wrote, sizeof wrote, "C:\\%s.out", n->psz1);
    sum = count = 0;
    return _open(wrote, _O_BINARY | _O_CREAT | _O_WRONLY | _O_TRUNC, 0600);
  case fdintCLOSE_FILE_INFO:
    printf("  %s is done: %u bytes, %08x\n", n->psz1, count, sum);
    _close((int)n->hf);
    return 1;
  default: printf("  something else: %d\n", kind); return 0;
  }
}

int main(void) {
  char path[MAX_PATH], self[MAX_PATH];
  ERF e = {9, 9, 9};
  FDICABINETINFO info;
  GetModuleFileNameA(0, self, sizeof self);
  strcpy(path, self);
  *(strrchr(path, '\\') + 1) = 0;
  HFDI h = FDICreate(take, give, open_it, read_it, write_it, close_it, seek_it, cpuUNKNOWN, &e);
  printf("context %d, error %d %d %d\n", h != 0, e.erfOper, e.erfType, e.fError);
  char file[MAX_PATH + 16];
  snprintf(file, sizeof file, "%stwo.cab", path);
  INT_PTR f = open_it(file, _O_RDONLY | _O_BINARY, 0);
  int is = FDIIsCabinet(h, f, &info);
  printf("a cabinet: %d, folders %u files %u set %u number %u, more %d %d %d\n", is, info.cFolders, info.cFiles, info.setID, info.iCabinet, info.fReserve, info.hasprev, info.hasnext);
  close_it(f);
  f = open_it(self, _O_RDONLY | _O_BINARY, 0);
  is = FDIIsCabinet(h, f, &info);
  printf("a program: %d, error %d\n", is, e.erfOper);
  close_it(f);
  int ok = FDICopy(h, "two.cab", path, 0, told, 0, "mine");
  printf("copied: %d, error %d %d\n", ok, e.erfOper, e.fError);
  stop = 1;
  ok = FDICopy(h, "two.cab", path, 0, told, 0, "mine");
  printf("stopped: %d, error %d %d\n", ok, e.erfOper, e.fError);
  ok = FDICopy(h, "nothing.cab", path, 0, told, 0, "mine");
  printf("no file: %d, error %d %d\n", ok, e.erfOper, e.fError);
  printf("destroyed: %d\n", FDIDestroy(h));

  DWORD session = 99, reasons = 99;
  WCHAR key[CCH_RM_SESSION_KEY + 1] = {0};
  UINT needed = 9, room = 0;
  LPCWSTR files[] = {L"C:\\hello.out"};
  DWORD got = RmStartSession(&session, 0, key);
  printf("session: %lu, key of %d\n", got, (int)wcslen(key));
  printf("register: %lu\n", RmRegisterResources(session, 1, files, 0, 0, 0, 0));
  got = RmGetList(session, &needed, &room, 0, &reasons);
  printf("list: %lu, needed %u, reasons %lu\n", got, needed, reasons);
  printf("end: %lu\n", RmEndSession(session));
  printf("end again: %d\n", RmEndSession(session) != 0);
  return 0;
}
