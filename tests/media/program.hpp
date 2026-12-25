// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// What the parts of tests/media's program share. The clips are clips.swift's and clips.py's.
#pragma once
#undef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <cguid.h>
#include <dshow.h>
#include <dvdmedia.h>
#include <mmreg.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <mftransform.h>
#include <mferror.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <algorithm>
#include <vector>

// Those that the compiler's headers don't have.
struct IWMResamplerProps_ : IUnknown { STDMETHOD(SetHalfFilterLength)(LONG) = 0; STDMETHOD(SetUserChannelMtx)(float *) = 0; };
extern "C" HRESULT WINAPI MFCreateMFByteStreamOnStream(IStream *, IMFByteStream **);

extern int failures;
void fail(const char *what, long line, long r);
#define OK(call) do { HRESULT r_ = (call); if (FAILED(r_)) { fail(#call, __LINE__, r_); return; } } while (0)
#define TRY(call) do { HRESULT r_ = (call); if (FAILED(r_)) fail(#call, __LINE__, r_); } while (0)
#define IS(call, value) do { HRESULT r_ = (HRESULT)(call); if (r_ != (HRESULT)(value)) fail(#call " is " #value, __LINE__, r_); } while (0)
#define CHECK(what) do { if (!(what)) fail(#what, __LINE__, 0); } while (0)
#undef NEAR
#define NEAR(value, wanted, by) do { double v_ = (value), w_ = (wanted); if (!(fabs(v_ - w_) <= (by))) { char t_[200]; snprintf(t_, sizeof t_, "%s is %g, not %g", #value, v_, w_); fail(t_, __LINE__, 0); } } while (0)

const LONGLONG SECOND = 10000000;
// Of pictures with the first line first.
struct Color { int r, g, b; };
bool is_color(Color c, int r, int g, int b, int by = 14);
Color rgb_at(const BYTE *p, int stride, int x, int y);
Color nv12_at(const BYTE *p, int stride, int height, int x, int y);
// Whether a picture is number `n` of the clip, from its colors, which `at` gives.
template <class F> bool clip_picture(int n, F at, int w = 320, int h = 240) {
    int s = n / 30, gray = 8 * (n % 30);
    Color a = at(w / 4, h / 4), b = at(w * 3 / 4, h / 4), c = at(w / 4, h * 3 / 4), d = at(w * 3 / 4, h * 3 / 4);
    bool good = is_color(a, s == 0 ? 255 : 0, s == 1 ? 255 : 0, s == 2 ? 255 : 0) && is_color(b, 255, 255, 255) && is_color(c, gray, gray, gray, 5) && is_color(d, 0, 0, 0);
    if (!good) printf("  picture %d: %d,%d,%d  %d,%d,%d  %d,%d,%d  %d,%d,%d\n", n, a.r, a.g, a.b, b.r, b.g, b.b, c.r, c.g, c.b, d.r, d.g, d.b);
    return good;
}
// How strong a frequency is in samples: the amplitude of its sine.
double strength(const float *s, size_t frames, int channels, int channel, double rate, double hz);
struct Counted : IUnknown {     // an object that only counts
    LONG count = 1;
    STDMETHODIMP QueryInterface(REFIID iid, void **to) override { *to = NULL; if (iid != IID_IUnknown) return E_NOINTERFACE; *to = this; AddRef(); return S_OK; }
    STDMETHODIMP_(ULONG) AddRef() override { return InterlockedIncrement(&count); }
    STDMETHODIMP_(ULONG) Release() override { return InterlockedDecrement(&count); }
};
template <class I, const IID *id> struct Own : I {
    LONG count = 1;
    STDMETHODIMP QueryInterface(REFIID iid, void **to) override { *to = NULL; if (iid != IID_IUnknown && iid != *id) return E_NOINTERFACE; *to = this; this->AddRef(); return S_OK; }
    STDMETHODIMP_(ULONG) AddRef() override { return InterlockedIncrement(&count); }
    STDMETHODIMP_(ULONG) Release() override { return InterlockedDecrement(&count); }
};
// A window that shows what is drawn into it, a while of messages, and what color is where.
HWND a_window(int width, int height);
void pump(DWORD ms);
Color pixel(HWND w, int x, int y);
void session_part(), grab_part(), sink_part(), texture_part(), engine_part(), play_part(), graph_part(), windowless_part(), grabber_part(), custom_part(), devices_part(), show_sound_part(), play_sound_part();
IMFMediaType *type_of(REFGUID major, REFGUID sub);
