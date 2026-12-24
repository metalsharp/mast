// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// A window of one process with a picture of another's, vertical bars, while small windows come and go as Steam's cards do.
#include <windows.h>
#include <d3d11.h>
#include <dxgi1_2.h>
#include <stdio.h>
static LRESULT CALLBACK proc(HWND w,UINT m,WPARAM a,LPARAM b){ return DefWindowProcA(w,m,a,b); }
static ID3D11Device*d; static ID3D11DeviceContext*c; static IDXGIFactory2*f;
typedef struct { HWND w; IDXGISwapChain1*s; ID3D11Texture2D*bars; int W,H; } View;
static void open_view(View*v,HWND w,int W,int H){ v->w=w; v->W=W; v->H=H; DXGI_SWAP_CHAIN_DESC1 p={0}; p.Width=W; p.Height=H; p.Format=DXGI_FORMAT_B8G8R8A8_UNORM; p.SampleDesc.Count=1; p.BufferUsage=DXGI_USAGE_RENDER_TARGET_OUTPUT; p.BufferCount=2; p.SwapEffect=DXGI_SWAP_EFFECT_FLIP_SEQUENTIAL;
 HRESULT h=IDXGIFactory2_CreateSwapChainForHwnd(f,(IUnknown*)d,w,&p,0,0,&v->s); if(FAILED(h)){printf("swapchain %lx\n",h);v->s=0;return;}
 UINT*b=malloc(4*W*H); for(int y=0;y<H;y++)for(int x=0;x<W;x++)b[y*W+x]=(x/8)&1?0xFFFFFFFF:0xFF000000|(x*200/W)<<8; D3D11_TEXTURE2D_DESC t={W,H,1,1,DXGI_FORMAT_B8G8R8A8_UNORM,{1,0},D3D11_USAGE_DEFAULT,D3D11_BIND_SHADER_RESOURCE,0,0}; D3D11_SUBRESOURCE_DATA i={b,4*W,0}; ID3D11Device_CreateTexture2D(d,&t,&i,&v->bars); free(b); }
static void show(View*v){ if(!v->s)return; ID3D11Texture2D*b; IDXGISwapChain1_GetBuffer(v->s,0,&IID_ID3D11Texture2D,(void**)&b); ID3D11DeviceContext_CopyResource(c,(ID3D11Resource*)b,(ID3D11Resource*)v->bars); ID3D11Texture2D_Release(b); IDXGISwapChain1_Present(v->s,0,0); }
static void close_view(View*v){ if(v->s)IDXGISwapChain1_Release(v->s); if(v->bars)ID3D11Texture2D_Release(v->bars); v->s=0; v->bars=0; }
#define CARDS 6
static int draws(HWND main,DWORD end){ D3D11CreateDevice(0,D3D_DRIVER_TYPE_HARDWARE,0,0,0,0,D3D11_SDK_VERSION,&d,0,&c); IDXGIDevice*x; IDXGIAdapter*a; ID3D11Device_QueryInterface(d,&IID_IDXGIDevice,(void**)&x); IDXGIDevice_GetAdapter(x,&a); IDXGIAdapter_GetParent(a,&IID_IDXGIFactory2,(void**)&f);
 View m={0},k[CARDS]={{0}}; open_view(&m,main,1182,669); int turn=0; HWND was[CARDS]={0};
 while(GetTickCount()<end){ show(&m); for(int i=0;i<CARDS;i++){ char n[32]; sprintf(n,"card%d",i); HWND w=FindWindowA("card",n); if(w!=was[i]){ close_view(&k[i]); was[i]=w; if(w){RECT r; GetClientRect(w,&r); if(r.right>0&&r.bottom>0) open_view(&k[i],w,r.right,r.bottom);} } show(&k[i]); } Sleep(4); turn++; }
 printf("drew %d\n",turn); return 0; }
int main(int n,char**v){ setvbuf(stdout,0,_IONBF,0); if(n>2) return draws((HWND)(ULONG_PTR)strtoull(v[1],0,16),strtoul(v[2],0,10));
 WNDCLASSA k={0}; k.lpfnWndProc=proc; k.lpszClassName="main"; RegisterClassA(&k); k.lpszClassName="card"; RegisterClassA(&k);
 HWND w=CreateWindowExA(0,"main","bars",WS_POPUP|WS_VISIBLE,60,60,1182,669,0,0,0,0); DWORD end=GetTickCount()+15000; char q[400],me[260]; GetModuleFileNameA(0,me,260); sprintf(q,"\"%s\" %llx %lu",me,(unsigned long long)(ULONG_PTR)w,end); STARTUPINFOA s={sizeof s}; PROCESS_INFORMATION p; CreateProcessA(0,q,0,0,1,0,0,0,&s,&p);
 HWND card[CARDS]={0}; DWORD next=GetTickCount()+3000; int i=0,made=0; while(GetTickCount()<end){ MSG m; while(PeekMessageA(&m,0,0,0,1)){TranslateMessage(&m);DispatchMessageA(&m);} if((int)(GetTickCount()-next)>0){ next+=25; if(card[i])DestroyWindow(card[i]); char t[32]; sprintf(t,"card%d",i); int W=1152+(made*37)%96,H=120+(made*53)%500; card[i]=CreateWindowExA(WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE,"card",t,WS_POPUP|WS_VISIBLE,1300,60+i*20,W,H,w,0,0,0); made++; i=(i+1)%CARDS; } MsgWaitForMultipleObjects(0,0,0,5,QS_ALLINPUT); }
 printf("cards %d\n",made); WaitForSingleObject(p.hProcess,5000); return 0; }
