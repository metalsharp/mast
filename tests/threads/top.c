// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// A thread made suspended, whose maker moves its stack pointer down by all of the size it asked for and writes there, as God of War
// Ragnarok does: that memory is committed, with no guard page in it.
#include <windows.h>
#include <stdio.h>
#include <string.h>
static volatile LONG ok; static char *data;
static DWORD WINAPI th(void*p){ ok = data[0]==7 && data[65535]==9; return 5; }
int main(void){ int bad=0; for(SIZE_T n=0x10000;n<=0x40000;n*=2){ ok=0; HANDLE t=CreateThread(0,n+0x200,th,0,CREATE_SUSPENDED,0); CONTEXT c; c.ContextFlags=CONTEXT_FULL; if(!GetThreadContext(t,&c)) bad++; 
#ifdef _WIN64
 c.Rsp-=n; data=(char*)c.Rsp; 
#else
 c.Esp-=n; data=(char*)c.Esp;
#endif
 MEMORY_BASIC_INFORMATION m; VirtualQuery(data,&m,sizeof m); printf("%zx: %lx\n",(size_t)n,m.Protect); if(m.Protect!=PAGE_READWRITE){bad++;continue;} memset(data,7,n-64); data[65535]=9; 
#ifdef _WIN64
 c.Rsp-=0x400;
#else
 c.Esp-=0x400;
#endif
 if(!SetThreadContext(t,&c)) bad++; ResumeThread(t); WaitForSingleObject(t,5000); if(!ok) bad++; }
 printf("%d bad\n",bad); return bad; }
