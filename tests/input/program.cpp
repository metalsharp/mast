// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// tests/input/program.cpp: controllers, the keyboard, the mouse and HID devices through each of Windows' ways to them.
// The controllers are files that this program writes, see bridges/input/pads.mm and hid.cpp, and the keyboard and the
// mouse are the script of run.sh.
#define DIRECTINPUT_VERSION 0x0800
#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <initguid.h>
#include <dinput.h>
#include <xinput.h>
#include <hidsdi.h>
#include <hidpi.h>
#include <setupapi.h>
#include <cfgmgr32.h>
#include <stdio.h>
#include <stdlib.h>
#include <string>
#include <vector>

static int failures;
static std::string pads, hid;
static void fail(const char *what, int line, long r) { printf("  line %d: %s: %lx\n", line, what, r); failures++; }
#define CHECK(x) do { if (!(x)) fail(#x, __LINE__, GetLastError()); } while (0)
#define OK(x) do { HRESULT r_ = (x); if (FAILED(r_)) fail(#x, __LINE__, r_); } while (0)
#define IS(x, v) do { long r_ = (long)(x), v_ = (long)(v); if (r_ != v_) { printf("  line %d: %s is %lx, not %lx\n", __LINE__, #x, r_, v_); failures++; } } while (0)

// Replaces a file in one step, as it is read while it is written.
static void put(const std::string &path, const std::string &text) {
    std::string t = path + ".new";
    HANDLE h = CreateFileA(t.c_str(), GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    DWORD n;
    if (h == INVALID_HANDLE_VALUE || !WriteFile(h, text.data(), (DWORD)text.size(), &n, NULL)) fail("write", __LINE__, GetLastError());
    CloseHandle(h);
    if (!MoveFileExA(t.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING)) fail("move", __LINE__, GetLastError());
    Sleep(40);
}
static std::string get(const std::string &path) {
    HANDLE h = CreateFileA(path.c_str(), GENERIC_READ, 7, NULL, OPEN_EXISTING, 0, NULL);
    char t[4096]; DWORD n = 0;
    if (h == INVALID_HANDLE_VALUE) return "";
    std::string all;
    while (ReadFile(h, t, sizeof t, &n, NULL) && n) all.append(t, n);
    CloseHandle(h);
    return all;
}

static void xinput() {
    XINPUT_STATE s;
    IS(XInputGetState(1, &s), ERROR_DEVICE_NOT_CONNECTED);
    IS(XInputGetState(4, &s), ERROR_BAD_ARGUMENTS);
    put(pads, "0 1001 255 7 -32768 32767 100 -100\n");
    IS(XInputGetState(0, &s), 0);
    IS(s.Gamepad.wButtons, XINPUT_GAMEPAD_A | XINPUT_GAMEPAD_DPAD_UP);
    CHECK(s.Gamepad.bLeftTrigger == 255 && s.Gamepad.bRightTrigger == 7 && s.Gamepad.sThumbLX == -32768 && s.Gamepad.sThumbLY == 32767 && s.Gamepad.sThumbRX == 100 && s.Gamepad.sThumbRY == -100);
    DWORD packet = s.dwPacketNumber;
    IS(XInputGetState(0, &s), 0); IS(s.dwPacketNumber, packet);
    put(pads, "0 0400 0 0 0 0 0 0\n1 8000 0 0 0 0 0 0\n");
    IS(XInputGetState(0, &s), 0); CHECK(s.dwPacketNumber != packet); IS(s.Gamepad.wButtons, 0);
    HMODULE m = LoadLibraryA("xinput1_4.dll");
    auto ex = (DWORD (WINAPI *)(DWORD, XINPUT_STATE *))GetProcAddress(m, (LPCSTR)100);
    CHECK(ex); if (ex) { IS(ex(0, &s), 0); IS(s.Gamepad.wButtons, 0x400); }
    IS(XInputGetState(1, &s), 0); IS(s.Gamepad.wButtons, XINPUT_GAMEPAD_Y);
    XINPUT_CAPABILITIES c;
    IS(XInputGetCapabilities(0, XINPUT_FLAG_GAMEPAD, &c), 0);
    CHECK(c.Type == XINPUT_DEVTYPE_GAMEPAD && c.SubType == XINPUT_DEVSUBTYPE_GAMEPAD && c.Gamepad.wButtons == 0xF3FF && c.Vibration.wLeftMotorSpeed);
    XINPUT_BATTERY_INFORMATION b;
    IS(XInputGetBatteryInformation(0, BATTERY_DEVTYPE_GAMEPAD, &b), 0); CHECK(b.BatteryLevel == BATTERY_LEVEL_FULL);
    XINPUT_VIBRATION v = { 65535, 1000 };
    IS(XInputSetState(0, &v), 0);
    XInputEnable(FALSE); XInputEnable(TRUE);
    v = { 0, 0 };
    IS(XInputSetState(0, &v), 0);
    Sleep(50);
    CHECK(get(pads + ".motors") == "0 65535 1000\n0 0 0\n0 65535 1000\n0 0 0\n");
    XINPUT_KEYSTROKE k;
    while (XInputGetKeystroke(XUSER_INDEX_ANY, 0, &k) == 0) ;
    IS(XInputGetKeystroke(0, 0, &k), ERROR_EMPTY);
    put(pads, "0 2000 0 0 0 32767 0 0\n");
    IS(XInputGetKeystroke(XUSER_INDEX_ANY, 0, &k), 0); CHECK(k.VirtualKey == VK_PAD_B && k.Flags == XINPUT_KEYSTROKE_KEYDOWN);
    IS(XInputGetKeystroke(0, 0, &k), 0); CHECK(k.VirtualKey == VK_PAD_LTHUMB_UP && k.Flags == XINPUT_KEYSTROKE_KEYDOWN);
    Sleep(450);
    IS(XInputGetKeystroke(0, 0, &k), 0); CHECK(k.Flags == (XINPUT_KEYSTROKE_KEYDOWN | XINPUT_KEYSTROKE_REPEAT));
    IS(XInputGetState(1, &s), ERROR_DEVICE_NOT_CONNECTED);
    put(pads, "");
    IS(XInputGetState(0, &s), ERROR_DEVICE_NOT_CONNECTED);
}

static BOOL CALLBACK count_devices(const DIDEVICEINSTANCEW *i, void *p) { if (i->guidProduct.Data1 == 0x028E045E) ++*(int *)p; return DIENUM_CONTINUE; }
// The controllers that the Mac's own framework leaves out: a Steam Controller, an Xbox 360 one with a cable, and an 8BitDo.
static void controllers() {
    XINPUT_STATE s;
    // The first question waits 0.4 s for them at most, and Rosetta may take longer over SDL's code. A game asks each frame.
    for (int i = 0; i < 100 && XInputGetState(2, &s); i++) Sleep(50);
    IS(XInputGetState(0, &s), 0);
    IS(s.Gamepad.wButtons, XINPUT_GAMEPAD_A | XINPUT_GAMEPAD_START | XINPUT_GAMEPAD_DPAD_LEFT);
    CHECK(s.Gamepad.sThumbLX == 32767 && s.Gamepad.sThumbLY == 32767 && s.Gamepad.sThumbRX == -5000 && s.Gamepad.sThumbRY == -5001);
    CHECK(s.Gamepad.bLeftTrigger == 255 && s.Gamepad.bRightTrigger == 0);
    IS(XInputGetState(1, &s), 0);
    IS(s.Gamepad.wButtons, XINPUT_GAMEPAD_B | XINPUT_GAMEPAD_LEFT_SHOULDER | XINPUT_GAMEPAD_RIGHT_THUMB);
    CHECK(s.Gamepad.bRightTrigger == 127 && !s.Gamepad.sThumbLX && !s.Gamepad.sThumbLY && !s.Gamepad.sThumbRX && !s.Gamepad.sThumbRY);
    IS(XInputGetState(2, &s), 0);
    IS(s.Gamepad.wButtons, XINPUT_GAMEPAD_X | XINPUT_GAMEPAD_Y | XINPUT_GAMEPAD_BACK | XINPUT_GAMEPAD_RIGHT_SHOULDER);
    IS(XInputGetState(3, &s), ERROR_DEVICE_NOT_CONNECTED);
    XINPUT_CAPABILITIES c;
    for (DWORD i = 0; i < 3; i++) { IS(XInputGetCapabilities(i, 0, &c), 0); CHECK(c.Vibration.wLeftMotorSpeed); }
    IDirectInput8W *d;
    OK(DirectInput8Create(GetModuleHandleW(NULL), DIRECTINPUT_VERSION, IID_IDirectInput8W, (void **)&d, NULL));
    int count = 0;
    OK(d->EnumDevices(DI8DEVCLASS_GAMECTRL, count_devices, &count, DIEDFL_ATTACHEDONLY));
    IS(count, 3);
    d->Release();
    XINPUT_VIBRATION v = { 40000, 2000 };
    IS(XInputSetState(1, &v), 0);
    Sleep(50);
    v = { 0, 0 };
    IS(XInputSetState(1, &v), 0);
    Sleep(50);
    CHECK(get(pads + "-sdl.motors") == "045e:028e 40000 2000\n045e:028e 0 0\n");
    // One goes, and the others keep their places.
    put(pads + "-sdl", "28de 1102 0 0 0 0 0 0 0\n2dc8 6001 1 0 0 0 0 0 0\n");
    Sleep(600);
    IS(XInputGetState(1, &s), ERROR_DEVICE_NOT_CONNECTED);
    IS(XInputGetState(0, &s), 0); IS(s.Gamepad.wButtons, 0);
    IS(XInputGetState(2, &s), 0); IS(s.Gamepad.wButtons, XINPUT_GAMEPAD_A);
}

// Two programs and the controllers that the Mac gives to one alone. `keeper` is the launcher: it says in a file which it has, until it
// is told to end. Both always have the Steam Controller.
static DWORD has() { XINPUT_STATE s; DWORD r = 0; for (DWORD i = 0; i < 4; i++) if (!XInputGetState(i, &s)) r |= s.Gamepad.wButtons & XINPUT_GAMEPAD_A ? 1 : 2; return r; }
static bool comes(DWORD want, DWORD ms) { for (DWORD end = GetTickCount() + ms; has() != want; Sleep(10)) if ((int)(GetTickCount() - end) > 0) return false; return true; }
static bool other(const char *want, DWORD ms) { for (DWORD end = GetTickCount() + ms; get(pads + "-keeper") != want; Sleep(10)) if ((int)(GetTickCount() - end) > 0) return false; return true; }
static void keeper() {
    for (DWORD was = ~0u; GetFileAttributesA((pads + "-end").c_str()) == INVALID_FILE_ATTRIBUTES; Sleep(10))
        if (DWORD now = has(); now != was) { was = now; put(pads + "-keeper", std::to_string(now)); }
}
static void turns() {
    const std::string front = pads + "-one.front", mine = pads + "-two.front";
    CHECK(other("3", 20000));
    // The launcher is in front, and has them. A game that begins has them with its first question, and longer than for a moment.
    put(front, "");
    DWORD began = GetTickCount();
    XINPUT_STATE s;
    XInputGetState(0, &s);
    CHECK(comes(3, 1500)); CHECK(other("1", 1000));
    Sleep(2000);
    IS(has(), 3);
    // It gets no window, so the launcher has them again.
    CHECK(other("3", 6000)); IS(has(), 1); CHECK(GetTickCount() - began >= 4500);
    // The game comes to the front, and has them for as long as it is there, and when nobody is.
    DeleteFileA(front.c_str()); put(mine, "");
    CHECK(comes(3, 3000)); CHECK(other("1", 1000));
    DeleteFileA(mine.c_str());
    Sleep(1500);
    IS(has(), 3); CHECK(get(pads + "-keeper") == "1");
}

static LRESULT CALLBACK plain(HWND w, UINT m, WPARAM a, LPARAM l) { return DefWindowProcW(w, m, a, l); }
static HWND window(WNDPROC p, bool shown = true) {
    WNDCLASSW c = {}; c.lpfnWndProc = p; c.hInstance = GetModuleHandleW(NULL); c.lpszClassName = L"input"; c.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    RegisterClassW(&c);
    HWND w = CreateWindowW(L"input", L"Input test", WS_OVERLAPPEDWINDOW | (shown ? WS_VISIBLE : 0), 100, 100, 640, 480, NULL, NULL, c.hInstance, NULL);
    if (shown) SetForegroundWindow(w);
    return w;
}
static void pump(DWORD ms) { DWORD end = GetTickCount() + ms; MSG m; while ((int)(end - GetTickCount()) > 0) { while (PeekMessageW(&m, NULL, 0, 0, PM_REMOVE)) { TranslateMessage(&m); DispatchMessageW(&m); } Sleep(5); } }

struct Seen { std::vector<DIDEVICEINSTANCEW> all; };
static BOOL CALLBACK device(const DIDEVICEINSTANCEW *i, void *p) { ((Seen *)p)->all.push_back(*i); return DIENUM_CONTINUE; }
static BOOL CALLBACK object(const DIDEVICEOBJECTINSTANCEW *o, void *p) { ((std::vector<DIDEVICEOBJECTINSTANCEW> *)p)->push_back(*o); return DIENUM_CONTINUE; }
static void dinput() {
    put(pads, "0 1001 0 0 0 0 0 0\n");
    IDirectInput8W *d; IDirectInputDevice8W *k, *m, *j;
    HRESULT r = DirectInput8Create(GetModuleHandleW(NULL), DIRECTINPUT_VERSION, IID_IDirectInput8W, (void **)&d, NULL);
    if (FAILED(r)) { fail("DirectInput8Create", __LINE__, r); return; }
    Seen seen, pads_only;
    OK(d->EnumDevices(DI8DEVCLASS_ALL, device, &seen, DIEDFL_ATTACHEDONLY));
    OK(d->EnumDevices(DI8DEVCLASS_GAMECTRL, device, &pads_only, DIEDFL_ATTACHEDONLY));
    IS(seen.all.size(), 3); IS(pads_only.all.size(), 1);
    if (pads_only.all.empty()) return;
    auto &p = pads_only.all[0];
    printf("dinput: %ls, type %lx, product %08lx\n", p.tszProductName, p.dwDevType, p.guidProduct.Data1);
    IS(p.guidProduct.Data1, 0x028E045E); IS(GET_DIDEVICE_TYPE(p.dwDevType), DI8DEVTYPE_GAMEPAD);
    HWND w = window(plain);
    pump(200);

    // The pad.
    OK(d->CreateDevice(p.guidInstance, &j, NULL));
    std::vector<DIDEVICEOBJECTINSTANCEW> objects;
    OK(j->EnumObjects(object, &objects, DIDFT_ALL)); IS(objects.size(), 16);
    DIDEVCAPS caps = { sizeof caps };
    OK(j->GetCapabilities(&caps)); CHECK(caps.dwAxes == 5 && caps.dwButtons == 10 && caps.dwPOVs == 1 && caps.dwFlags & DIDC_ATTACHED);
    OK(j->SetDataFormat(&c_dfDIJoystick2));
    OK(j->SetCooperativeLevel(w, DISCL_BACKGROUND | DISCL_NONEXCLUSIVE));
    DIPROPRANGE range = { { sizeof range, sizeof(DIPROPHEADER), DIJOFS_X, DIPH_BYOFFSET }, -1000, 1000 };
    OK(j->SetProperty(DIPROP_RANGE, &range.diph));
    DIPROPDWORD dead = { { sizeof dead, sizeof(DIPROPHEADER), DIJOFS_X, DIPH_BYOFFSET }, 2000 };
    OK(j->SetProperty(DIPROP_DEADZONE, &dead.diph));
    DIPROPDWORD size = { { sizeof size, sizeof(DIPROPHEADER), 0, DIPH_DEVICE }, 32 };
    OK(j->SetProperty(DIPROP_BUFFERSIZE, &size.diph));
    DIPROPGUIDANDPATH path = { { sizeof path, sizeof(DIPROPHEADER), 0, DIPH_DEVICE }, {}, {} };
    OK(j->GetProperty(DIPROP_GUIDANDPATH, &path.diph)); CHECK(wcsstr(path.wszPath, L"ig_"));
    HANDLE event = CreateEventW(NULL, FALSE, FALSE, NULL);
    OK(j->SetEventNotification(event));
    DIJOYSTATE2 s;
    IS(j->GetDeviceState(sizeof s, &s), DIERR_NOTACQUIRED);
    OK(j->Acquire());
    OK(j->Poll());
    OK(j->GetDeviceState(sizeof s, &s));
    CHECK(s.rgbButtons[0] == 0x80 && s.rgbButtons[1] == 0 && s.rgdwPOV[0] == 0 && s.rgdwPOV[1] == 0xFFFFFFFF && s.lX == 0);
    put(pads, "0 2008 255 0 32767 32767 1000 0\n");
    IS(WaitForSingleObject(event, 500), 0);
    OK(j->GetDeviceState(sizeof s, &s));
    printf("dinput: x %ld y %ld z %ld rx %ld pov %lu\n", s.lX, s.lY, s.lZ, s.lRx, s.rgdwPOV[0]);
    CHECK(s.lX == 1000 && s.lY == 0 && s.lZ > 65000 && s.lRx == 33768 && s.rgdwPOV[0] == 9000 && s.rgbButtons[0] == 0 && s.rgbButtons[1] == 0x80);
    DIDEVICEOBJECTDATA data[32]; DWORD n = 32;
    OK(j->GetDeviceData(sizeof data[0], data, &n, 0)); CHECK(n >= 6);
    bool b1 = false;
    for (DWORD i = 0; i < n; i++) b1 |= data[i].dwOfs == DIJOFS_BUTTON(1) && data[i].dwData == 0x80;
    CHECK(b1);
    put(pads, "");
    r = j->GetDeviceState(sizeof s, &s);
    for (int i = 0; i < 100 && r == DI_OK; i++) { Sleep(10); r = j->GetDeviceState(sizeof s, &s); }      // Mast reads the file now and then
    CHECK(r == DIERR_INPUTLOST); CHECK(FAILED(j->Acquire()));
    // As it is back, the same device is acquired again and hears of what changes.
    put(pads, "0 1000 0 0 0 0 0 0\n");
    r = j->Acquire();
    for (int i = 0; i < 100 && FAILED(r); i++) { Sleep(10); r = j->Acquire(); }
    OK(r);
    ResetEvent(event);
    put(pads, "0 2000 0 0 0 0 0 0\n");
    IS(WaitForSingleObject(event, 500), 0);
    OK(j->GetDeviceState(sizeof s, &s)); CHECK(s.rgbButtons[1] == 0x80);
    OK(j->Unacquire());
    put(pads, "");

    // The keyboard and the mouse: the script presses W and the left Shift, moves by (30, -12), clicks and scrolls.
    OK(d->CreateDevice(GUID_SysKeyboard, &k, NULL)); OK(k->SetDataFormat(&c_dfDIKeyboard)); OK(k->SetCooperativeLevel(w, DISCL_FOREGROUND | DISCL_NONEXCLUSIVE));
    OK(d->CreateDevice(GUID_SysMouse, &m, NULL)); OK(m->SetDataFormat(&c_dfDIMouse2)); OK(m->SetCooperativeLevel(w, DISCL_FOREGROUND | DISCL_NONEXCLUSIVE));
    size.dwData = 64;
    OK(k->SetProperty(DIPROP_BUFFERSIZE, &size.diph));
    OK(k->Acquire()); OK(m->Acquire());
    puts("dinput: ready"); fflush(stdout);
    SetWindowTextW(w, L"Input ready");
    LONG x = 0, y = 0; bool click = false, saw_w = false;
    DWORD end = GetTickCount() + 3000;
    while ((int)(end - GetTickCount()) > 0 && !(x == 30 && y == -12 && click && saw_w)) {
        BYTE keys[256]; DIMOUSESTATE2 ms;
        pump(5);
        if (FAILED(k->GetDeviceState(sizeof keys, keys)) || FAILED(m->GetDeviceState(sizeof ms, &ms))) { k->Acquire(); m->Acquire(); continue; }
        x += ms.lX; y += ms.lY; click |= ms.rgbButtons[0] != 0; saw_w |= keys[DIK_W] != 0;
    }
    printf("dinput: the mouse went %ld, %ld, %s\n", x, y, click ? "clicked" : "no click");
    CHECK(x == 30 && y == -12 && click);
    pump(200);
    n = 32;
    OK(k->GetDeviceData(sizeof data[0], data, &n, 0));
    int down = 0, up = 0;
    for (DWORD i = 0; i < n; i++) if (data[i].dwOfs == DIK_W) (data[i].dwData ? down : up)++;
    IS(down, 1); IS(up, 1);
    j->Release(); k->Release(); m->Release(); IS(d->Release(), 0);
    DestroyWindow(w);
}

static LONG raw_x, raw_y; static int raw_down, raw_up, raw_button, raw_wheel, raw_legacy, raw_hid; static BYTE raw_report[16];
static LRESULT CALLBACK raw_proc(HWND w, UINT m, WPARAM a, LPARAM l) {
    if (m == WM_KEYDOWN || m == WM_LBUTTONDOWN || m == WM_MOUSEMOVE) raw_legacy++;
    if (m == WM_INPUT) {
        BYTE b[256]; UINT n = sizeof b;
        UINT need = 0;
        IS(GetRawInputData((HRAWINPUT)l, RID_INPUT, NULL, &need, sizeof(RAWINPUTHEADER)), 0);
        UINT got = GetRawInputData((HRAWINPUT)l, RID_INPUT, b, &n, sizeof(RAWINPUTHEADER));
        IS(got, need);
        RAWINPUT *r = (RAWINPUT *)b;
        if (r->header.dwType == RIM_TYPEMOUSE) {
            raw_x += r->data.mouse.lLastX; raw_y += r->data.mouse.lLastY;
            if (r->data.mouse.usButtonFlags & RI_MOUSE_LEFT_BUTTON_DOWN) raw_button++;
            if (r->data.mouse.usButtonFlags & RI_MOUSE_WHEEL) raw_wheel += (short)r->data.mouse.usButtonData;
        } else if (r->header.dwType == RIM_TYPEKEYBOARD) {
            if (r->data.keyboard.MakeCode == 0x11 && r->data.keyboard.VKey == 'W') (r->data.keyboard.Flags & RI_KEY_BREAK ? raw_up : raw_down)++;
        } else { raw_hid++; memcpy(raw_report, r->data.hid.bRawData, std::min<size_t>(sizeof raw_report, r->data.hid.dwSizeHid * r->data.hid.dwCount)); }
    }
    return DefWindowProcW(w, m, a, l);
}
static void rawinput() {
    HWND w = window(raw_proc);
    pump(200);
    RAWINPUTDEVICE d[2] = { { 1, 2, RIDEV_NOLEGACY, w }, { 1, 6, RIDEV_NOLEGACY, w } };
    CHECK(RegisterRawInputDevices(d, 2, sizeof d[0]));
    UINT n = 0;
    IS(GetRegisteredRawInputDevices(NULL, &n, sizeof d[0]), 0); IS(n, 2);
    raw_legacy = 0;
    puts("rawinput: ready"); fflush(stdout);
    SetWindowTextW(w, L"Input ready");
    DWORD end = GetTickCount() + 3000;
    while ((int)(end - GetTickCount()) > 0 && !(raw_x == 30 && raw_y == -12 && raw_button && raw_up)) pump(10);
    printf("rawinput: %ld, %ld, %d clicks, W down %d up %d, %d messages of the usual kind\n", raw_x, raw_y, raw_button, raw_down, raw_up, raw_legacy);
    CHECK(raw_x == 30 && raw_y == -12 && raw_button == 1 && raw_down == 1 && raw_up == 1 && raw_legacy == 0);
    n = 0;
    IS(GetRawInputDeviceList(NULL, &n, sizeof(RAWINPUTDEVICELIST)), 0); CHECK(n >= 2);
    std::vector<RAWINPUTDEVICELIST> all(n);
    IS(GetRawInputDeviceList(all.data(), &n, sizeof all[0]), n);
    for (auto &i : all) {
        WCHAR name[256] = L""; UINT size = 256;
        CHECK(GetRawInputDeviceInfoW(i.hDevice, RIDI_DEVICENAME, name, &size) != (UINT)-1);
        RID_DEVICE_INFO info = { sizeof info }; size = sizeof info;
        IS(GetRawInputDeviceInfoW(i.hDevice, RIDI_DEVICEINFO, &info, &size), sizeof info); IS(info.dwType, i.dwType);
        printf("rawinput: device of kind %lu, %ls\n", i.dwType, name);
    }
    d[0].dwFlags = d[1].dwFlags = RIDEV_REMOVE; d[0].hwndTarget = d[1].hwndTarget = NULL;
    CHECK(RegisterRawInputDevices(d, 2, sizeof d[0]));
    DestroyWindow(w);
}

// A stick with a number on its report 3: X and Y from -512 to 511, a throttle, a hat and 6 buttons; the output 4 has two
// bytes, and the feature 5 four.
static const char stick[] = "05 01 09 04 a1 01 85 03 09 01 a1 00 09 30 09 31 16 00 fe 26 ff 01 75 0a 95 02 81 02 c0 09 36 15 00 26 ff 00 75 08 95 01 81 02 "
    "09 39 15 00 25 07 35 00 46 3b 01 65 14 75 04 95 01 81 42 05 09 19 01 29 06 15 00 25 01 75 01 95 06 81 02 95 02 81 03 "
    "85 04 06 00 ff 09 20 15 00 26 ff 00 75 08 95 02 91 02 85 05 09 21 95 04 b1 02 c0";
// Another process opens the device while the first one has it.
static bool opens(const WCHAR *path) {
    GUID g;
    HidD_GetHidGuid(&g);
    HANDLE h = CreateFileW(path, GENERIC_READ | GENERIC_WRITE, 3, NULL, OPEN_EXISTING, 0, NULL);
    HIDD_ATTRIBUTES a = { sizeof a };
    if (h == INVALID_HANDLE_VALUE) printf("hid: the second process has error %lu\n", GetLastError());
    return h != INVALID_HANDLE_VALUE && HidD_GetAttributes(h, &a) && a.VendorID == 0x1234;
}
// CM_Register_Notification: what it told, in order, as "0 path" for the action and the name.
static std::vector<std::wstring> told;
static HCMNOTIFICATION told_by;
static DWORD CALLBACK device_event(HCMNOTIFICATION h, void *context, CM_NOTIFY_ACTION action, CM_NOTIFY_EVENT_DATA *d, DWORD size) {
    static CRITICAL_SECTION *const lock = [] { auto *l = new CRITICAL_SECTION; InitializeCriticalSection(l); return l; }();
    std::wstring t = std::to_wstring((int)action) + L" ";
    if (context == &told_by && d->FilterType == CM_NOTIFY_FILTER_TYPE_DEVICEINTERFACE) { t += d->u.DeviceInterface.SymbolicLink; IS(size, 24 + 2 * (t.size() - 2) + 2); }
    else if (d->FilterType == CM_NOTIFY_FILTER_TYPE_DEVICEINSTANCE) { t += d->u.DeviceInstance.InstanceId; IS(size, 8 + 2 * (t.size() - 2) + 2); }
    else IS(size, sizeof *d);
    EnterCriticalSection(lock); told_by = h; told.push_back(t); LeaveCriticalSection(lock);
    return ERROR_SUCCESS;
}
static void hid_notices(const std::string &there, const GUID &g, const std::wstring &path, HANDLE open) {
    CM_NOTIFY_FILTER f = {}; f.cbSize = sizeof f; f.FilterType = CM_NOTIFY_FILTER_TYPE_DEVICEINTERFACE; f.u.DeviceInterface.ClassGuid = g;
    HCMNOTIFICATION one = NULL, two = NULL, three = NULL, none = NULL;
    IS(CM_Register_Notification(&f, &told_by, device_event, NULL), CR_INVALID_POINTER);
    f.Flags = CM_NOTIFY_FILTER_FLAG_ALL_INTERFACE_CLASSES; CHECK(CM_Register_Notification(&f, &told_by, device_event, &none) != CR_SUCCESS); f.Flags = 0;
    f.cbSize = 4; CHECK(CM_Register_Notification(&f, &told_by, device_event, &none) != CR_SUCCESS); f.cbSize = sizeof f;
    IS(CM_Register_Notification(&f, &told_by, device_event, &one), CR_SUCCESS); CHECK(one);
    CM_NOTIFY_FILTER i = {}; i.cbSize = sizeof i; i.FilterType = CM_NOTIFY_FILTER_TYPE_DEVICEINSTANCE; i.Flags = CM_NOTIFY_FILTER_FLAG_ALL_DEVICE_INSTANCES;
    IS(CM_Register_Notification(&i, NULL, device_event, &two), CR_SUCCESS);
    CM_NOTIFY_FILTER o = {}; o.cbSize = sizeof o; o.FilterType = CM_NOTIFY_FILTER_TYPE_DEVICEHANDLE; o.u.DeviceHandle.hTarget = open;
    IS(CM_Register_Notification(&o, NULL, device_event, &three), CR_SUCCESS);
    CM_NOTIFY_FILTER other = f; other.u.DeviceInterface.ClassGuid.Data1++;
    IS(CM_Register_Notification(&other, &told_by, device_event, &none), CR_SUCCESS);
    Sleep(100); IS(told.size(), 0);        // what is there already isn't told
    put(hid, ""); Sleep(200);
    for (auto &t : told) printf("hid: told %ls\n", t.c_str());
    IS(told.size(), 3); if (told.size() != 3) return;
    CHECK(told[0][0] == L'1' && !_wcsicmp(told[0].c_str() + 2, path.c_str())); CHECK(!wcsncmp(told[1].c_str(), L"9 HID\\VID_1234&PID_ABCD", 23)); CHECK(told[2] == L"5 ");
    told.clear();
    IS(CM_Unregister_Notification(three), CR_SUCCESS); IS(CM_Unregister_Notification(none), CR_SUCCESS);
    put(hid, there); Sleep(200);
    IS(told.size(), 3); if (told.size() != 3) return;
    CHECK(told[0][0] == L'0' && !_wcsicmp(told[0].c_str() + 2, path.c_str())); CHECK(told[1][0] == L'7' && told[2][0] == L'8');
    IS(CM_Unregister_Notification(one), CR_SUCCESS); IS(CM_Unregister_Notification(two), CR_SUCCESS); CHECK(CM_Unregister_Notification(two) != CR_SUCCESS);
    told.clear();
    put(hid, ""); Sleep(150); IS(told.size(), 0);
}
static void hid_device() {
    // X -512, Y 511, throttle 200, hat 2, buttons 1 and 6.
    auto text = [](int x, int y, int t, int hat, int buttons) {
        unsigned v = (x & 1023) | (y & 1023) << 10;
        char s[128]; snprintf(s, sizeof s, "03 %02x %02x %02x %02x %02x\n", v & 255, (v >> 8 & 255), (v >> 16 & 15) | (t & 15) << 4, (t >> 4 & 15) | (hat & 15) << 4, buttons & 63);
        return std::string("1234 abcd 0102 Mast Test Stick\n") + stick + "\n" + s;
    };
    put(hid, text(0, 0, 0, 8, 0));
    GUID g;
    HidD_GetHidGuid(&g);
    HDEVINFO set = SetupDiGetClassDevsW(&g, NULL, NULL, DIGCF_PRESENT | DIGCF_DEVICEINTERFACE);
    CHECK(set != INVALID_HANDLE_VALUE);
    std::wstring path;
    SP_DEVICE_INTERFACE_DATA i = { sizeof i };
    for (DWORD n = 0; SetupDiEnumDeviceInterfaces(set, NULL, &g, n, &i); n++) {
        DWORD need = 0;
        SP_DEVINFO_DATA dev = { sizeof dev };
        SetupDiGetDeviceInterfaceDetailW(set, &i, NULL, 0, &need, NULL); IS(GetLastError(), ERROR_INSUFFICIENT_BUFFER);
        std::vector<BYTE> b(need);
        auto *detail = (SP_DEVICE_INTERFACE_DETAIL_DATA_W *)b.data();
        detail->cbSize = sizeof *detail;
        CHECK(SetupDiGetDeviceInterfaceDetailW(set, &i, detail, need, NULL, &dev));
        WCHAR what[128] = L"", id[128] = L"";
        CHECK(SetupDiGetDeviceRegistryPropertyW(set, &dev, SPDRP_DEVICEDESC, NULL, (BYTE *)what, sizeof what, NULL));
        CHECK(SetupDiGetDeviceInstanceIdW(set, &dev, id, 128, NULL));
        printf("hid: %ls\n     %ls, %ls\n", detail->DevicePath, id, what);
        if (wcsstr(detail->DevicePath, L"vid_1234")) path = detail->DevicePath;
    }
    IS(GetLastError(), ERROR_NO_MORE_ITEMS);
    CHECK(SetupDiDestroyDeviceInfoList(set));
    ULONG listed = 0;
    IS(CM_Get_Device_Interface_List_SizeW(&listed, &g, NULL, CM_GET_DEVICE_INTERFACE_LIST_PRESENT), CR_SUCCESS); CHECK(listed > path.size());
    CHECK(!path.empty());
    HANDLE h = CreateFileW(path.c_str(), GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, FILE_FLAG_OVERLAPPED, NULL);
    if (h == INVALID_HANDLE_VALUE) { fail("CreateFile", __LINE__, GetLastError()); return; }
    HIDD_ATTRIBUTES a = { sizeof a };
    CHECK(HidD_GetAttributes(h, &a)); CHECK(a.VendorID == 0x1234 && a.ProductID == 0xABCD && a.VersionNumber == 0x102);
    WCHAR name[64] = L"";
    CHECK(HidD_GetProductString(h, name, sizeof name)); CHECK(!wcscmp(name, L"Mast Test Stick"));
    PHIDP_PREPARSED_DATA p;
    CHECK(HidD_GetPreparsedData(h, &p));
    HIDP_CAPS c;
    IS(HidP_GetCaps(p, &c), HIDP_STATUS_SUCCESS);
    printf("hid: usage %x:%x, reports %u %u %u, %u button and %u value caps, %u collections\n", c.UsagePage, c.Usage, c.InputReportByteLength, c.OutputReportByteLength, c.FeatureReportByteLength, c.NumberInputButtonCaps, c.NumberInputValueCaps, c.NumberLinkCollectionNodes);
    CHECK(c.UsagePage == 1 && c.Usage == 4 && c.InputReportByteLength == 6 && c.OutputReportByteLength == 3 && c.FeatureReportByteLength == 5 && c.NumberInputButtonCaps == 1 && c.NumberInputValueCaps == 4 && c.NumberLinkCollectionNodes == 2);
    HIDP_LINK_COLLECTION_NODE nodes[3]; ULONG node_count = 3;
    memset(nodes, 0x55, sizeof nodes);
    IS(HidP_GetLinkCollectionNodes(nodes, &node_count, p), HIDP_STATUS_SUCCESS); IS(node_count, 2);
    CHECK(nodes[0].LinkUsage == 4 && nodes[0].NumberOfChildren == 1 && nodes[1].LinkUsage == 1 && nodes[1].Parent == 0 && !nodes[1].UserContext && nodes[2].LinkUsage == 0x5555);
    HIDP_BUTTON_CAPS bc[4]; USHORT many = 4;
    IS(HidP_GetButtonCaps(HidP_Input, bc, &many, p), HIDP_STATUS_SUCCESS); CHECK(many == 1 && bc[0].IsRange && bc[0].Range.UsageMin == 1 && bc[0].Range.UsageMax == 6 && bc[0].ReportID == 3);
    HIDP_VALUE_CAPS vc[8]; many = 8;
    IS(HidP_GetValueCaps(HidP_Input, vc, &many, p), HIDP_STATUS_SUCCESS); IS(many, 4);
    CHECK(vc[0].NotRange.Usage == 0x30 && vc[0].LogicalMin == -512 && vc[0].LogicalMax == 511 && vc[0].BitSize == 10 && vc[3].NotRange.Usage == 0x39 && vc[3].HasNull);
    // A report by an overlapped read.
    char r[6] = {}; DWORD n = 0;
    OVERLAPPED o = {}; o.hEvent = CreateEventW(NULL, TRUE, FALSE, NULL);
    if (!ReadFile(h, r, sizeof r, NULL, &o)) IS(GetLastError(), ERROR_IO_PENDING);
    Sleep(60);
    put(hid, text(-512, 511, 200, 2, 33));
    IS(WaitForSingleObject(o.hEvent, 1000), 0);
    CHECK(GetOverlappedResult(h, &o, &n, FALSE)); IS(n, 6); IS(r[0], 3);
    ULONG v; LONG sv; USAGE u[8]; ULONG un = 8;
    IS(HidP_GetScaledUsageValue(HidP_Input, 1, 0, 0x30, &sv, p, r, sizeof r), HIDP_STATUS_SUCCESS); IS(sv, -512);
    IS(HidP_GetScaledUsageValue(HidP_Input, 1, 0, 0x31, &sv, p, r, sizeof r), HIDP_STATUS_SUCCESS); IS(sv, 511);
    IS(HidP_GetUsageValue(HidP_Input, 1, 0, 0x36, &v, p, r, sizeof r), HIDP_STATUS_SUCCESS); IS(v, 200);
    IS(HidP_GetScaledUsageValue(HidP_Input, 1, 0, 0x39, &sv, p, r, sizeof r), HIDP_STATUS_SUCCESS); IS(sv, 90);
    IS(HidP_GetUsages(HidP_Input, 9, 0, u, &un, p, r, sizeof r), HIDP_STATUS_SUCCESS); CHECK(un == 2 && u[0] == 1 && u[1] == 6);
    IS(HidP_GetUsageValue(HidP_Input, 1, 0, 0x37, &v, p, r, sizeof r), HIDP_STATUS_USAGE_NOT_FOUND);
    // Writing, and features.
    char out[3] = { 4, 0x11, 0x22 }, feature[5] = { 5 };
    OVERLAPPED ow = {}; ow.hEvent = CreateEventW(NULL, TRUE, FALSE, NULL);
    if (!WriteFile(h, out, sizeof out, NULL, &ow)) IS(GetLastError(), ERROR_IO_PENDING);
    CHECK(GetOverlappedResult(h, &ow, &n, TRUE)); IS(n, 3);
    CHECK(HidD_GetFeature(h, feature, sizeof feature)); CHECK((BYTE)feature[1] == 0xA1 && (BYTE)feature[4] == 0xA4);
    feature[1] = 7; CHECK(HidD_SetFeature(h, feature, sizeof feature));
    Sleep(100);
    CHECK(get(hid + ".out") == "1 04 11 22\n2 05 07 a2 a3 a4\n");
    // The same device for raw input and for DirectInput.
    HWND w = window(raw_proc, false);     // no window is needed on the screen
    pump(200);
    RAWINPUTDEVICE rd = { 1, 4, RIDEV_INPUTSINK, w };
    CHECK(RegisterRawInputDevices(&rd, 1, sizeof rd));
    IDirectInput8W *d; IDirectInputDevice8W *j;
    OK(DirectInput8Create(GetModuleHandleW(NULL), DIRECTINPUT_VERSION, IID_IDirectInput8W, (void **)&d, NULL));
    Seen seen;
    OK(d->EnumDevices(DI8DEVCLASS_GAMECTRL, device, &seen, DIEDFL_ATTACHEDONLY)); IS(seen.all.size(), 1);
    if (!seen.all.empty()) {
        IS(seen.all[0].guidProduct.Data1, 0xABCD1234); IS(GET_DIDEVICE_TYPE(seen.all[0].dwDevType), DI8DEVTYPE_JOYSTICK);
        OK(d->CreateDevice(seen.all[0].guidInstance, &j, NULL)); OK(j->SetDataFormat(&c_dfDIJoystick2)); OK(j->Acquire());
        put(hid, text(511, -512, 255, 4, 2));
        DIJOYSTATE2 s;
        OK(j->GetDeviceState(sizeof s, &s));
        printf("hid: DirectInput has x %ld y %ld slider %ld pov %lu\n", s.lX, s.lY, s.rglSlider[0], s.rgdwPOV[0]);
        CHECK(s.lX == 65535 && s.lY == 0 && s.rglSlider[0] == 65535 && s.rgdwPOV[0] == 18000 && s.rgbButtons[1] == 0x80 && !s.rgbButtons[0]);
        j->Release();
    }
    d->Release();
    pump(100);
    CHECK(raw_hid >= 1 && raw_report[0] == 3 && raw_report[5] == 2);
    HidD_FreePreparsedData(p);
    WCHAR me[MAX_PATH];
    GetModuleFileNameW(NULL, me, MAX_PATH);
    std::wstring line = L"\"" + std::wstring(me) + L"\" opens \"" + path + L"\"";
    STARTUPINFOW si = { sizeof si };
    PROCESS_INFORMATION pi;
    CHECK(CreateProcessW(me, &line[0], NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi));
    DWORD code = 9;
    WaitForSingleObject(pi.hProcess, 20000);
    GetExitCodeProcess(pi.hProcess, &code); IS(code, 0);
    CloseHandle(pi.hProcess); CloseHandle(pi.hThread);
    // Unplugged, plugged in and unplugged again.
    hid_notices(text(0, 0, 0, 8, 0), g, path, h);
    CloseHandle(h);
    Sleep(500);
    CHECK(CreateFileW(path.c_str(), GENERIC_READ, 3, NULL, OPEN_EXISTING, 0, NULL) == INVALID_HANDLE_VALUE);
    DestroyWindow(w);
}

// What setupapi.dll and cfgmgr32.dll say of the display adapter, and the keys that it has.
static void devices() {
    static const GUID display = { 0x4D36E968, 0xE325, 0x11CE, { 0xBF, 0xC1, 0x08, 0x00, 0x2B, 0xE1, 0x03, 0x18 } };
    const WCHAR *text = L"{4d36e968-e325-11ce-bfc1-08002be10318}";
    const ULONG filter = CM_GETIDLIST_FILTER_CLASS | CM_GETIDLIST_FILTER_PRESENT;
    ULONG size = 0, narrow = 0;
    IS(CM_Get_Device_ID_List_SizeW(&size, text, filter), CR_SUCCESS); CHECK(size > 2);
    std::vector<WCHAR> ids(size + 1, L'x');
    IS(CM_Get_Device_ID_ListW(text, ids.data(), size, filter), CR_SUCCESS);
    CHECK(wcslen(ids.data()) + 2 == size && !ids[size - 1] && ids[size] == L'x');
    IS(CM_Get_Device_ID_ListW(text, ids.data(), size - 1, filter), CR_BUFFER_SMALL);
    IS(CM_Get_Device_ID_List_SizeA(&narrow, "{4D36E968-E325-11CE-BFC1-08002BE10318}", filter), CR_SUCCESS); IS(narrow, size);
    std::string idsa(narrow, 'x');
    IS(CM_Get_Device_ID_ListA("PCI", &idsa[0], narrow, CM_GETIDLIST_FILTER_ENUMERATOR), CR_SUCCESS); CHECK(!strncmp(idsa.c_str(), "PCI\\VEN_", 8));
    IS(CM_Get_Device_ID_List_SizeW(&narrow, L"{00000000-1111-2222-3333-444444444444}", filter), CR_SUCCESS); IS(narrow, 1);
    IS(CM_Get_Device_ID_List_SizeW(NULL, NULL, 0), CR_INVALID_POINTER);
    printf("devices: %ls\n", ids.data());
    DEVINST d = 0;
    IS(CM_Locate_DevNodeW(&d, ids.data(), CM_LOCATE_DEVNODE_NORMAL), CR_SUCCESS); CHECK(d);
    ULONG status = 0, problem = 1;
    IS(CM_Get_DevNode_Status(&status, &problem, d, 0), CR_SUCCESS); CHECK(status & DN_STARTED && !problem);
    IS(CM_Enable_DevNode(d, 0), CR_SUCCESS); IS(CM_Disable_DevNode(d, 0), CR_NOT_DISABLEABLE); IS(CM_Disable_DevNode(0xFFFFFF, 0), CR_INVALID_DEVNODE);
    HKEY key = NULL;
    IS(CM_Open_DevNode_Key(d, KEY_QUERY_VALUE, 0, RegDisposition_OpenExisting, &key, CM_REGISTRY_SOFTWARE), CR_SUCCESS); CHECK(key);
    char description[128] = ""; DWORD n = sizeof description, type = 0;
    IS(RegQueryValueExA(key, "DriverDesc", NULL, &type, (BYTE *)description, &n), 0); IS(type, REG_SZ);
    IS(RegCloseKey(key), 0);
    IS(CM_Open_DevNode_Key(d, KEY_QUERY_VALUE, 0, RegDisposition_OpenExisting, &key, CM_REGISTRY_HARDWARE), CR_NO_SUCH_REGISTRY_KEY);

    HDEVINFO set = SetupDiGetClassDevsA(&display, NULL, NULL, DIGCF_PRESENT);
    CHECK(set != INVALID_HANDLE_VALUE);
    struct { SP_DEVINFO_DATA i; DWORD after; } dev = { { sizeof dev.i }, 77 };
    CHECK(SetupDiEnumDeviceInfo(set, 0, &dev.i)); IS(dev.i.cbSize, sizeof dev.i); IS(dev.after, 77); IS(dev.i.DevInst, d); CHECK(!memcmp(&dev.i.ClassGuid, &display, 16));
    CHECK(!SetupDiEnumDeviceInfo(set, 1, &dev.i)); IS(GetLastError(), ERROR_NO_MORE_ITEMS);
    SP_DEVINFO_DATA wrong = { 5 };
    CHECK(!SetupDiEnumDeviceInfo(set, 0, &wrong)); IS(GetLastError(), ERROR_INVALID_USER_BUFFER);
    WCHAR name[128] = L"";
    CHECK(SetupDiGetDeviceRegistryPropertyW(set, &dev.i, SPDRP_DEVICEDESC, &type, (BYTE *)name, sizeof name, &n)); IS(type, REG_SZ); IS(n, 2 * wcslen(name) + 2);
    char same[128]; snprintf(same, sizeof same, "%ls", name); CHECK(!strcmp(same, description));
    key = SetupDiOpenDevRegKey(set, &dev.i, DICS_FLAG_GLOBAL, 0, DIREG_DRV, KEY_READ);
    CHECK(key != INVALID_HANDLE_VALUE); IS(RegCloseKey(key), 0);
    CHECK(SetupDiOpenDevRegKey(set, &dev.i, DICS_FLAG_GLOBAL, 0, DIREG_DEV, KEY_READ) == INVALID_HANDLE_VALUE);
    CHECK(SetupDiDestroyDeviceInfoList(set));
    set = SetupDiCreateDeviceInfoList(NULL, NULL);
    SP_DEVINFO_DATA opened = { sizeof opened };
    CHECK(SetupDiOpenDeviceInfoW(set, ids.data(), NULL, 0, &opened)); IS(opened.DevInst, d);
    CHECK(SetupDiDestroyDeviceInfoList(set)); CHECK(!SetupDiDestroyDeviceInfoList(set)); IS(GetLastError(), ERROR_INVALID_HANDLE);

    // The Ex forms, which SteamVR's vrserver uses: a list that starts empty, for a class or none.
    char here[64] = "\\\\"; n = sizeof here - 2; CHECK(GetComputerNameA(here + 2, &n));
    GUID of = {};
    set = SetupDiCreateDeviceInfoListExA(NULL, NULL, NULL, NULL); CHECK(set != INVALID_HANDLE_VALUE);
    CHECK(!SetupDiGetDeviceInfoListClass(set, &of)); IS(GetLastError(), ERROR_NO_ASSOCIATED_CLASS);
    SP_DEVINFO_LIST_DETAIL_DATA_A la; memset(&la, 0x55, sizeof la); la.cbSize = sizeof la;
    CHECK(SetupDiGetDeviceInfoListDetailA(set, &la)); of = {}; CHECK(!memcmp(&la.ClassGuid, &of, 16) && !la.RemoteMachineHandle && !la.RemoteMachineName[0] && la.cbSize == sizeof la);
    CHECK(SetupDiOpenDeviceInfoW(set, ids.data(), NULL, 0, &opened)); IS(opened.DevInst, d);
    CHECK(SetupDiDestroyDeviceInfoList(set));
    set = SetupDiCreateDeviceInfoListExA(&display, NULL, here, NULL); CHECK(set != INVALID_HANDLE_VALUE); CHECK(SetupDiDestroyDeviceInfoList(set));
    set = SetupDiCreateDeviceInfoListExW(&display, NULL, L"", NULL); CHECK(set != INVALID_HANDLE_VALUE);
    CHECK(!SetupDiEnumDeviceInfo(set, 0, &opened)); IS(GetLastError(), ERROR_NO_MORE_ITEMS);
    CHECK(SetupDiGetDeviceInfoListClass(set, &of)); CHECK(!memcmp(&of, &display, 16));
    SP_DEVINFO_LIST_DETAIL_DATA_W lw; memset(&lw, 0x55, sizeof lw); lw.cbSize = sizeof lw;
    CHECK(SetupDiGetDeviceInfoListDetailW(set, &lw)); CHECK(!memcmp(&lw.ClassGuid, &display, 16) && !lw.RemoteMachineHandle && !lw.RemoteMachineName[0]);
    lw.cbSize = 5; CHECK(!SetupDiGetDeviceInfoListDetailW(set, &lw)); IS(GetLastError(), ERROR_INVALID_USER_BUFFER);
    CHECK(SetupDiDestroyDeviceInfoList(set)); CHECK(!SetupDiGetDeviceInfoListClass(set, &of)); IS(GetLastError(), ERROR_INVALID_HANDLE);
    CHECK(SetupDiCreateDeviceInfoListExA(NULL, NULL, "\\\\NOBODY-HERE", NULL) == INVALID_HANDLE_VALUE);
    CHECK(SetupDiCreateDeviceInfoListExW(NULL, NULL, NULL, &of) == INVALID_HANDLE_VALUE); IS(GetLastError(), ERROR_INVALID_PARAMETER);
    char says[64]; CHECK(SetupDiGetClassDescriptionExA(&display, says, sizeof says, &n, NULL, NULL)); CHECK(!strcmp(says, "Display Adapters")); IS(n, 17);
    CHECK(!SetupDiGetClassDescriptionW(&display, name, 3, &n)); IS(GetLastError(), ERROR_INSUFFICIENT_BUFFER); IS(n, 17);

    // An INF file, with a catalog.
    char temp[MAX_PATH], inf[MAX_PATH + 16], cat[MAX_PATH + 16];
    GetTempPathA(sizeof temp, temp);
    snprintf(inf, sizeof inf, "%smasttest.inf", temp); snprintf(cat, sizeof cat, "%smasttest.cat", temp);
    put(inf, "[Version]\r\nSignature=\"$Windows NT$\"\r\nCatalogFile = masttest.cat ; a catalog\r\n"); put(cat, "catalog");
    WCHAR winf[MAX_PATH + 16], to[MAX_PATH] = L"", again[MAX_PATH] = L"", *part = NULL;
    MultiByteToWideChar(CP_ACP, 0, inf, -1, winf, MAX_PATH);
    CHECK(SetupCopyOEMInfW(winf, NULL, SPOST_NONE, 0, to, MAX_PATH, &n, &part));
    printf("devices: the file is %ls\n", to);
    CHECK(n == wcslen(to) + 1 && part && part > to && part < to + MAX_PATH && !wcsncmp(part, L"oem", 3));
    char copied[MAX_PATH]; snprintf(copied, sizeof copied, "%ls", to); CHECK(get(copied) == get(inf));
    strcpy(strrchr(copied, '.'), ".cat"); CHECK(get(copied) == "catalog");
    CHECK(SetupCopyOEMInfW(winf, NULL, SPOST_NONE, 0, again, MAX_PATH, NULL, NULL)); CHECK(!wcscmp(to, again));
    CHECK(!SetupCopyOEMInfW(winf, NULL, SPOST_NONE, SP_COPY_NOOVERWRITE, again, MAX_PATH, NULL, NULL)); IS(GetLastError(), ERROR_FILE_EXISTS);
    CHECK(!SetupCopyOEMInfW(winf, NULL, SPOST_NONE, 0, again, 3, NULL, NULL)); IS(GetLastError(), ERROR_INSUFFICIENT_BUFFER);
    CHECK(!SetupCopyOEMInfA("C:\\nothing.inf", NULL, SPOST_NONE, 0, NULL, 0, NULL, NULL)); IS(GetLastError(), ERROR_FILE_NOT_FOUND);
    // And away again, but nothing that didn't come so.
    CHECK(!SetupUninstallOEMInfW(L"other.inf", 0, NULL)); IS(GetLastError(), ERROR_NOT_AN_INSTALLED_OEM_INF);
    CHECK(!SetupUninstallOEMInfW(L"..\\oem1.inf", 0, NULL)); IS(GetLastError(), ERROR_NOT_AN_INSTALLED_OEM_INF);
    CHECK(SetupUninstallOEMInfW(wcsrchr(to, L'\\') + 1, 0, NULL)); CHECK(get(copied).empty());
    CHECK(!SetupUninstallOEMInfW(wcsrchr(to, L'\\') + 1, 0, NULL)); IS(GetLastError(), ERROR_FILE_NOT_FOUND);

    // What installers of drivers ask.
    put(inf, "[Version]\r\nSignature=\"$Windows NT$\"\r\nClass=Display\r\n[One.NTamd64]\r\na=1\r\n[One.NT]\r\na=1\r\n[One]\r\na=1\r\n[Two.nt]\r\na=1\r\n[Two.NTx86]\r\na=1\r\n[Three]\r\na=1\r\n");
    HINF file = SetupOpenInfFileW(winf, NULL, INF_STYLE_WIN4, NULL); CHECK(file != INVALID_HANDLE_VALUE);
    WCHAR sec[64], *ext = NULL;
    CHECK(SetupDiGetActualSectionToInstallExW(file, L"One", NULL, sec, 64, &n, &ext, NULL)); CHECK(!_wcsicmp(sec, L"One.ntamd64")); IS(n, 12); CHECK(ext == sec + 3);
    CHECK(SetupDiGetActualSectionToInstallExW(file, L"Two", NULL, sec, 64, &n, &ext, NULL)); CHECK(!_wcsicmp(sec, L"Two.nt")); CHECK(ext == sec + 3);
    SP_ALTPLATFORM_INFO old = {}; old.cbSize = sizeof old; old.Platform = VER_PLATFORM_WIN32_NT; old.MajorVersion = 10; old.ProcessorArchitecture = PROCESSOR_ARCHITECTURE_INTEL;
    CHECK(SetupDiGetActualSectionToInstallExW(file, L"Two", &old, sec, 64, NULL, NULL, NULL)); CHECK(!_wcsicmp(sec, L"Two.ntx86"));
    CHECK(SetupDiGetActualSectionToInstallW(file, L"Three", sec, 64, &n, &ext)); CHECK(!wcscmp(sec, L"Three")); IS(n, 6); CHECK(!ext);
    CHECK(SetupDiGetActualSectionToInstallW(file, L"None", NULL, 0, &n, NULL)); IS(n, 5);
    CHECK(!SetupDiGetActualSectionToInstallW(file, L"One", sec, 4, &n, NULL)); IS(GetLastError(), ERROR_INSUFFICIENT_BUFFER); IS(n, 12);
    SetupCloseInfFile(file);
    GUID g; CHECK(SetupDiGetINFClassW(winf, &g, sec, 64, &n)); CHECK(!wcscmp(sec, L"Display") && !memcmp(&g, &display, 16));
    CHECK(!SetupDiBuildClassInfoList(0, NULL, 0, &n)); IS(GetLastError(), ERROR_INSUFFICIENT_BUFFER); CHECK(n > 1);
    std::vector<GUID> kinds(n); CHECK(SetupDiBuildClassInfoList(0, kinds.data(), n, &n));
    key = SetupDiOpenClassRegKey(&display, KEY_READ); CHECK(key != INVALID_HANDLE_VALUE); IS(RegCloseKey(key), 0);
    GUID nothing = { 1, 2, 3 }; CHECK(SetupDiOpenClassRegKey(&nothing, KEY_READ) == INVALID_HANDLE_VALUE); IS(GetLastError(), ERROR_INVALID_CLASS);
    set = SetupDiGetClassDevsA(&display, NULL, NULL, DIGCF_PRESENT);
    SP_DEVINFO_DATA one = { sizeof one }, chosen = { sizeof chosen };
    CHECK(!SetupDiGetSelectedDevice(set, &chosen)); IS(GetLastError(), ERROR_NO_DEVICE_SELECTED);
    CHECK(SetupDiEnumDeviceInfo(set, 0, &one)); CHECK(SetupDiSetSelectedDevice(set, &one)); CHECK(SetupDiGetSelectedDevice(set, &chosen)); IS(chosen.DevInst, one.DevInst);
    SP_DRVINFO_DATA_W driver = { sizeof driver };
    CHECK(!SetupDiGetSelectedDriverW(set, &one, &driver)); IS(GetLastError(), ERROR_NO_DRIVER_SELECTED); CHECK(SetupDiSetSelectedDriverW(set, &one, NULL));
    SP_PROPCHANGE_PARAMS change = { { sizeof(SP_CLASSINSTALL_HEADER), DIF_PROPERTYCHANGE }, DICS_ENABLE, DICS_FLAG_GLOBAL, 0 }, back = { { sizeof(SP_CLASSINSTALL_HEADER) } };
    CHECK(!SetupDiGetClassInstallParamsW(set, &one, &back.ClassInstallHeader, sizeof back, &n)); IS(GetLastError(), ERROR_NO_CLASSINSTALL_PARAMS);
    CHECK(SetupDiSetClassInstallParamsW(set, &one, &change.ClassInstallHeader, sizeof change)); CHECK(SetupDiGetClassInstallParamsW(set, &one, &back.ClassInstallHeader, sizeof back, &n)); CHECK(!memcmp(&change, &back, sizeof back));
    CHECK(!SetupDiCallClassInstaller(DIF_PROPERTYCHANGE, set, &one)); IS(GetLastError(), sizeof(void *) == 4 ? ERROR_IN_WOW64 : ERROR_ACCESS_DENIED);
    CHECK(SetupDiDestroyDeviceInfoList(set)); IS(CMP_WaitNoPendingInstallEvents(0), WAIT_OBJECT_0);
}

static BOOL CALLBACK old_device(const DIDEVICEINSTANCEA *i, void *p) { ((std::vector<DIDEVICEINSTANCEA> *)p)->push_back(*i); return DIENUM_CONTINUE; }
static BOOL CALLBACK old_object(const DIDEVICEOBJECTINSTANCEA *o, void *p) { *(int *)p += o->dwSize == sizeof *o && o->tszName[0]; return DIENUM_CONTINUE; }
// dinput.dll, with a pad: the versions before 8, their A forms, uAppData, and that the objects stay the same ones.
static void olddinput() {
    put(pads, "0 1001 0 0 0 0 0 0\n");
    auto create = (HRESULT (WINAPI *)(HINSTANCE, DWORD, IDirectInputA **, IUnknown *))GetProcAddress(LoadLibraryA("dinput.dll"), "DirectInputCreateA");
    CHECK(create); if (!create) return;
    IDirectInputA *d = NULL; IDirectInput7A *d7 = NULL; IDirectInputDeviceA *j = NULL; IDirectInputDevice7A *j7 = NULL; IUnknown *u1 = NULL, *u2 = NULL;
    OK(create(GetModuleHandleW(NULL), 0x0500, &d, NULL)); if (!d) return;
    OK(d->QueryInterface(IID_IDirectInput7A, (void **)&d7));
    std::vector<DIDEVICEINSTANCEA> all;
    OK(d->EnumDevices(4, old_device, &all, DIEDFL_ATTACHEDONLY)); IS(all.size(), 1);       // DIDEVTYPE_JOYSTICK
    if (all.empty() || !d7) return;
    IS(all[0].dwSize, sizeof all[0]); CHECK(!strncmp(all[0].tszProductName, "Controller", 10));
    OK(d->CreateDevice(all[0].guidInstance, &j, NULL));
    OK(d7->CreateDeviceEx(all[0].guidInstance, IID_IDirectInputDevice7A, (void **)&j7, NULL));
    if (!j || !j7) return;
    OK(j7->QueryInterface(IID_IUnknown, (void **)&u1)); OK(j7->QueryInterface(IID_IUnknown, (void **)&u2)); CHECK(u1 == u2 && u1);
    u1->Release(); u2->Release();
    int named = 0;
    OK(j->EnumObjects(old_object, &named, DIDFT_ALL)); IS(named, 16);
    OK(j7->SetDataFormat(&c_dfDIJoystick));
    DIPROPDWORD size = { { sizeof size, sizeof(DIPROPHEADER), 0, DIPH_DEVICE }, 16 };
    OK(j7->SetProperty(DIPROP_BUFFERSIZE, &size.diph));
    struct { DIPROPHEADER h; UINT_PTR data; } app = { { sizeof app, sizeof(DIPROPHEADER), DIJOFS_BUTTON1, DIPH_BYOFFSET }, 0x12345678 };
    OK(j7->SetProperty(MAKEDIPROP(22), &app.h)); app.data = 0;       // DIPROP_APPDATA
    OK(j7->GetProperty(MAKEDIPROP(22), &app.h)); CHECK(app.data == 0x12345678);
    OK(j7->SetCooperativeLevel(NULL, DISCL_BACKGROUND | DISCL_NONEXCLUSIVE));
    OK(j7->Acquire());
    put(pads, "0 2000 0 0 0 0 0 0\n");
    // On a busy Mac the pad's file is read later than put waits.
    bool found = false;
    for (DWORD since = GetTickCount(); !found && GetTickCount() - since < 2000; Sleep(10)) {
        DIDEVICEOBJECTDATA data[8]; DWORD n = 8;
        OK(j7->GetDeviceData(sizeof data[0], data, &n, 0));
        for (DWORD i = 0; i < n; i++) if (data[i].dwOfs == DIJOFS_BUTTON1) found = data[i].dwData == 0x80 && data[i].uAppData == 0x12345678;
    }
    CHECK(found);
    j->Release(); j7->Release(); d7->Release(); IS(d->Release(), 0);
    put(pads, "");
}

// Force feedback on a pad's motors, whose strengths the bridge writes to a file. The window is never shown.
static BOOL CALLBACK effect_kind(const DIEFFECTINFOW *e, void *p) { if (e->dwSize == sizeof *e && e->tszName[0]) ((std::vector<GUID> *)p)->push_back(e->guid); return DIENUM_CONTINUE; }
static BOOL CALLBACK made_effect(IDirectInputEffect *e, void *p) { ((std::vector<IDirectInputEffect *> *)p)->push_back(e); return DIENUM_CONTINUE; }
struct Motors { int low, high; };
static std::vector<Motors> motors() {       // since the last look
    static size_t seen;
    std::string t = get(pads + ".motors");
    std::vector<Motors> v;
    for (size_t i = seen; i < t.size(); i = t.find('\n', i) + 1) { int n; Motors m; if (sscanf(t.c_str() + i, "%d %d %d", &n, &m.low, &m.high) == 3) v.push_back(m); }
    seen = t.size();
    return v;
}
static bool near_to(int a, double part) { return abs(a - (int)(65535 * part)) < 700; }
static void forces() {
    put(pads, "0 0 0 0 0 0 0 0\n");
    IDirectInput8W *d; IDirectInputDevice8W *j; IDirectInputEffect *e, *w, *u;
    OK(DirectInput8Create(GetModuleHandleW(NULL), DIRECTINPUT_VERSION, IID_IDirectInput8W, (void **)&d, NULL));
    Seen seen;
    OK(d->EnumDevices(DI8DEVCLASS_ALL, device, &seen, DIEDFL_ATTACHEDONLY | DIEDFL_FORCEFEEDBACK));
    IS(seen.all.size(), 1); if (seen.all.size() != 1) return;
    CHECK(seen.all[0].guidFFDriver != GUID_NULL);
    OK(d->CreateDevice(seen.all[0].guidInstance, &j, NULL));
    std::vector<DIDEVICEOBJECTINSTANCEW> objects;
    OK(j->EnumObjects(object, &objects, DIDFT_FFACTUATOR)); IS(objects.size(), 2);
    for (auto &o : objects) CHECK(o.dwType & DIDFT_FFACTUATOR && o.dwFlags & DIDOI_FFACTUATOR);
    DIDEVCAPS caps = { sizeof caps };
    OK(j->GetCapabilities(&caps)); CHECK(caps.dwFlags & DIDC_FORCEFEEDBACK && caps.dwFlags & DIDC_FFATTACK && caps.dwFFMinTimeResolution);
    std::vector<GUID> kinds;
    OK(j->EnumEffects(effect_kind, &kinds, DIEFT_ALL)); IS(kinds.size(), 8);
    kinds.clear(); OK(j->EnumEffects(effect_kind, &kinds, DIEFT_PERIODIC)); IS(kinds.size(), 5);
    DIEFFECTINFOW info = { sizeof info };
    OK(j->GetEffectInfo(&info, GUID_Sine)); CHECK(DIEFT_GETTYPE(info.dwEffType) == DIEFT_PERIODIC && info.dwDynamicParams & DIEP_GAIN);
    IS(j->GetEffectInfo(&info, GUID_Spring), DIERR_DEVICENOTREG);
    OK(j->SetDataFormat(&c_dfDIJoystick2));
    HWND h = window(plain, false);
    OK(j->SetCooperativeLevel(h, DISCL_BACKGROUND | DISCL_EXCLUSIVE));
    DIPROPDWORD v = { { sizeof v, sizeof(DIPROPHEADER), 0, DIPH_DEVICE }, DIPROPAUTOCENTER_OFF };
    OK(j->SetProperty(DIPROP_AUTOCENTER, &v.diph));

    // A constant force, made before the device is acquired.
    DWORD axes[2] = { DIJOFS_X, DIJOFS_Y }; LONG direction[2] = { 1, 0 };
    DICONSTANTFORCE constant = { 5000 };
    DIEFFECT f = { sizeof f, DIEFF_CARTESIAN | DIEFF_OBJECTOFFSETS, 300000, 0, DI_FFNOMINALMAX, DIEB_NOTRIGGER, 0, 2, axes, direction, NULL, sizeof constant, &constant, 0 };
    OK(j->CreateEffect(GUID_ConstantForce, &f, &e, NULL)); if (!e) return;
    IS(j->CreateEffect(GUID_Spring, &f, &w, NULL), DIERR_DEVICENOTREG);
    IS(e->Start(1, 0), DIERR_NOTEXCLUSIVEACQUIRED);
    DWORD state = 0;
    IS(j->GetForceFeedbackState(&state), DIERR_NOTEXCLUSIVEACQUIRED);
    OK(j->Acquire());
    OK(j->GetForceFeedbackState(&state)); CHECK(state & DIGFFS_EMPTY && state & DIGFFS_STOPPED && state & DIGFFS_ACTUATORSON);
    IS(e->Start(1, DIES_NODOWNLOAD), DIERR_NOTDOWNLOADED);
    OK(e->Start(1, 0));
    OK(e->GetEffectStatus(&state)); CHECK(state & DIEGES_PLAYING);
    Sleep(100);
    auto m = motors(); CHECK(m.size() == 1 && near_to(m[0].low, 0.5) && near_to(m[0].high, 0.5));
    // Stronger as it plays, then half of all by the device's gain, then its end by itself.
    constant.lMagnitude = -10000; OK(e->SetParameters(&f, DIEP_TYPESPECIFICPARAMS)); Sleep(40);
    m = motors(); CHECK(m.size() == 1 && m[0].low == 65535);
    v.dwData = 5000; OK(j->SetProperty(DIPROP_FFGAIN, &v.diph)); v.dwData = 0; OK(j->GetProperty(DIPROP_FFGAIN, &v.diph)); IS(v.dwData, 5000); Sleep(40);
    m = motors(); CHECK(m.size() == 1 && near_to(m[0].low, 0.5));
    Sleep(300);
    m = motors(); CHECK(m.size() == 1 && m[0].low == 0 && m[0].high == 0);
    OK(e->GetEffectStatus(&state)); IS(state, 0);
    v.dwData = 10000; OK(j->SetProperty(DIPROP_FFGAIN, &v.diph));

    // Its parameters, in other terms than they were set in.
    DWORD ids[2]; LONG polar[2]; DICONSTANTFORCE c2;
    DIEFFECT q = { sizeof q }; q.dwFlags = DIEFF_POLAR | DIEFF_OBJECTIDS; q.cAxes = 1; q.rgdwAxes = ids; q.rglDirection = polar; q.cbTypeSpecificParams = sizeof c2; q.lpvTypeSpecificParams = &c2;
    IS(e->GetParameters(&q, DIEP_AXES), DIERR_MOREDATA); IS(q.cAxes, 2);
    OK(e->GetParameters(&q, DIEP_AXES | DIEP_DIRECTION | DIEP_DURATION | DIEP_TYPESPECIFICPARAMS));
    CHECK(DIDFT_GETINSTANCE(ids[0]) == 0 && DIDFT_GETINSTANCE(ids[1]) == 1 && ids[0] & DIDFT_ABSAXIS && polar[0] == 9000 && q.dwFlags & DIEFF_POLAR && q.dwDuration == 300000 && c2.lMagnitude == -10000);

    // An envelope: from nothing up to all in 200 ms.
    DIENVELOPE rise = { sizeof rise, 0, 200000, 0, 0 };
    f.lpEnvelope = &rise; f.dwDuration = INFINITE; IS(e->SetParameters(&f, DIEP_ENVELOPE | DIEP_DURATION | DIEP_START), DI_OK);
    Sleep(300);
    m = motors(); CHECK(m.size() > 10 && m[0].low < 10000 && m.back().low == 65535);
    for (size_t i = 1; i < m.size(); i++) CHECK(m[i].low >= m[i - 1].low);
    // Pause, and the actuators off.
    OK(j->SendForceFeedbackCommand(DISFFC_PAUSE)); OK(j->GetForceFeedbackState(&state)); CHECK(state & DIGFFS_PAUSED); Sleep(30); m = motors(); CHECK(!m.empty() && m.back().low == 0);
    OK(j->SendForceFeedbackCommand(DISFFC_CONTINUE)); OK(j->SendForceFeedbackCommand(DISFFC_SETACTUATORSOFF)); Sleep(30); m = motors(); CHECK(m.empty() || m.back().low == 0);
    OK(j->SendForceFeedbackCommand(DISFFC_SETACTUATORSON)); Sleep(30); m = motors(); CHECK(!m.empty() && m.back().low == 65535);

    // Waves: a slow one is for the heavy motor and a quick one for the light one. The first is alone.
    DIPERIODIC wave = { 8000, 0, 0, 100000 };
    f.lpEnvelope = NULL; f.cbTypeSpecificParams = sizeof wave; f.lpvTypeSpecificParams = &wave;
    OK(j->CreateEffect(GUID_Sine, &f, &w, NULL)); if (!w) return;
    OK(w->Start(1, DIES_SOLO)); Sleep(30); OK(e->GetEffectStatus(&state)); IS(state, 0);
    m = motors(); CHECK(!m.empty() && near_to(m.back().low, 0.8) && m.back().high == 0);
    wave.dwPeriod = 10000; OK(w->SetParameters(&f, DIEP_TYPESPECIFICPARAMS)); Sleep(30);
    m = motors(); CHECK(!m.empty() && m.back().low == 0 && near_to(m.back().high, 0.8));
    // Two at once are added, up to all there is.
    constant.lMagnitude = 5000; f.cbTypeSpecificParams = sizeof constant; f.lpvTypeSpecificParams = &constant; OK(e->SetParameters(&f, DIEP_TYPESPECIFICPARAMS | DIEP_ENVELOPE | DIEP_START)); Sleep(30);
    m = motors(); CHECK(!m.empty() && near_to(m.back().low, 0.5) && m.back().high == 65535);
    std::vector<IDirectInputEffect *> made; OK(j->EnumCreatedEffectObjects(made_effect, &made, 0)); IS(made.size(), 2);
    OK(j->SendForceFeedbackCommand(DISFFC_STOPALL)); Sleep(30); m = motors(); CHECK(!m.empty() && m.back().low == 0 && m.back().high == 0);
    // Refused.
    wave.dwPeriod = 0; f.cbTypeSpecificParams = sizeof wave; f.lpvTypeSpecificParams = &wave; IS(w->SetParameters(&f, DIEP_TYPESPECIFICPARAMS), DIERR_INVALIDPARAM);
    f.dwGain = 10001; IS(w->SetParameters(&f, DIEP_GAIN), DIERR_INVALIDPARAM); f.dwGain = 10000;
    OK(j->CreateEffect(GUID_ConstantForce, NULL, &u, NULL)); IS(u->Start(1, 0), DIERR_INCOMPLETEEFFECT); u->Release();

    // By a button: for as long as it is held.
    constant.lMagnitude = 10000; f.cbTypeSpecificParams = sizeof constant; f.lpvTypeSpecificParams = &constant; f.dwTriggerButton = DIJOFS_BUTTON(0); f.dwTriggerRepeatInterval = INFINITE;
    OK(j->CreateEffect(GUID_ConstantForce, &f, &u, NULL)); Sleep(30); motors();
    put(pads, "0 1000 0 0 0 0 0 0\n"); Sleep(60); m = motors(); CHECK(m.size() == 1 && m[0].low == 65535);
    put(pads, "0 0 0 0 0 0 0 0\n"); Sleep(60); m = motors(); CHECK(m.size() == 1 && m[0].low == 0);
    IS(u->Release(), 0);
    // Letting go of the device stops all.
    OK(e->Start(INFINITE, 0)); Sleep(30); motors(); OK(j->Unacquire()); Sleep(30); m = motors(); CHECK(m.size() == 1 && m[0].low == 0);
    IS(e->Release(), 0); IS(w->Release(), 0); IS(j->Release(), 0); IS(d->Release(), 0);
    DestroyWindow(h);
    put(pads, "");
}

// Force feedback of a wheel that plays the effects itself, by the USB standard for that (PID 1.0): what it is told is in a file.
static const char *const wheel =
    "05 01 09 04 a1 01 85 01 09 30 16 00 80 26 ff 7f 75 10 95 01 81 02 09 31 09 32 09 35 15 00 26 ff 00 75 08 95 03 81 02 05 09 19 01 29 10 15 00 25 01 75 01 95 10 81 02 "      // a wheel: its turn, three pedals and 16 buttons
    "05 0f 09 21 a1 02 85 11 09 22 15 01 25 28 75 08 95 01 91 02 09 25 a1 02 09 26 09 27 09 30 09 31 09 32 09 33 09 34 09 40 09 41 09 42 09 43 15 01 25 0b 75 08 95 01 91 00 c0 09 50 09 54 09 a7 15 00 26 ff 7f 66 03 10 55 fd 75 10 95 03 91 02 65 00 55 00 09 52 15 00 26 ff 00 75 08 95 01 91 02 09 53 15 01 25 08 75 08 95 01 91 02 09 55 a1 02 05 01 09 30 09 31 15 00 25 01 75 01 95 02 91 02 c0 05 0f 09 56 75 01 95 01 91 02 75 01 95 05 91 03 09 57 a1 02 0b 01 00 0a 00 0b 02 00 0a 00 15 00 26 ff 00 35 00 46 68 01 66 14 00 75 08 95 02 91 02 45 00 65 00 55 00 c0 c0 "      // Set Effect
    "09 5a a1 02 85 12 09 22 15 01 25 28 75 08 95 01 91 02 09 5b 09 5d 15 00 26 ff 00 75 08 95 02 91 02 09 5c 09 5e 15 00 26 ff 7f 66 03 10 55 fd 75 10 95 02 91 02 65 00 55 00 c0 "      // Set Envelope
    "09 5f a1 02 85 13 09 22 15 01 25 28 75 08 95 01 91 02 09 23 15 00 25 01 75 08 95 01 91 02 09 60 09 61 09 62 16 f0 d8 26 10 27 75 10 95 03 91 02 09 63 09 64 09 65 15 00 26 10 27 75 10 95 03 91 02 c0 "      // Set Condition
    "09 6e a1 02 85 14 09 22 15 01 25 28 75 08 95 01 91 02 09 70 15 00 26 10 27 75 10 95 01 91 02 09 6f 16 f0 d8 26 10 27 75 10 95 01 91 02 09 71 15 00 26 ff 00 75 08 95 01 91 02 09 72 15 00 26 ff 7f 66 03 10 55 fd 75 10 95 01 91 02 65 00 55 00 c0 "      // Set Periodic
    "09 73 a1 02 85 15 09 22 15 01 25 28 75 08 95 01 91 02 09 70 16 f0 d8 26 10 27 75 10 95 01 91 02 c0 "      // Set Constant Force
    "09 74 a1 02 85 16 09 22 15 01 25 28 75 08 95 01 91 02 09 75 09 76 15 81 25 7f 75 08 95 02 91 02 c0 "      // Set Ramp Force
    "09 77 a1 02 85 1a 09 22 15 01 25 28 75 08 95 01 91 02 09 78 a1 02 09 79 09 7a 09 7b 15 01 25 03 75 08 95 01 91 00 c0 09 7c 15 00 26 ff 00 75 08 95 01 91 02 c0 "      // Effect Operation
    "09 90 a1 02 85 1b 09 22 15 01 25 28 75 08 95 01 91 02 c0 09 95 a1 02 85 1c 09 96 a1 02 09 97 09 98 09 99 09 9a 09 9b 09 9c 15 01 25 06 75 08 95 01 91 00 c0 c0 09 7d a1 02 85 1d 09 7e 15 00 26 ff 00 75 08 95 01 91 02 c0 "      // Block Free, Device Control and Device Gain
    "09 ab a1 02 85 05 09 25 a1 02 09 26 09 27 09 30 09 31 09 32 09 33 09 34 09 40 09 41 09 42 09 43 15 01 25 0b 75 08 95 01 b1 00 c0 05 01 09 3b 15 00 26 ff 01 75 10 95 01 b1 02 c0 05 0f 09 89 a1 02 85 06 09 22 15 00 25 28 75 08 95 01 b1 02 09 8b a1 02 09 8c 09 8d 09 8e 15 01 25 03 75 08 95 01 b1 00 c0 09 ac 15 00 27 ff ff 00 00 75 10 95 01 b1 02 c0 c0 ";      // Create New Effect and Block Load
static std::vector<std::string> reports() {    // since the last look, as soon as nothing more comes
    static size_t seen;
    std::string t = get(hid + ".out");
    for (;;) { Sleep(40); auto more = get(hid + ".out"); if (more == t) break; t = more; }
    std::vector<std::string> v;
    while (seen < t.size()) { size_t end = t.find('\n', seen); if (end == std::string::npos) break; v.push_back(t.substr(seen, end - seen)); seen = end + 1; }
    return v;
}
static void hears(const char *what, std::vector<std::string> want) {
    auto got = reports();
    if (got == want) { CHECK(true); return; }
    CHECK(!"what the wheel is told");
    printf("  %s\n", what);
    for (auto &s : want) printf("    should be %s\n", s.c_str());
    for (auto &s : got) printf("    is        %s\n", s.c_str());
}
static void wheels() {
    // Three places for effects.
    put(hid, std::string("1234 beef 0100 Mast Test Wheel\n") + wheel + "\n01 00 00 ff ff ff 00 00\n06 3\n");
    IDirectInput8W *d; IDirectInputDevice8W *j; IDirectInputEffect *e, *s, *w, *u;
    OK(DirectInput8Create(GetModuleHandleW(NULL), DIRECTINPUT_VERSION, IID_IDirectInput8W, (void **)&d, NULL));
    Seen seen;
    OK(d->EnumDevices(DI8DEVCLASS_GAMECTRL, device, &seen, DIEDFL_ATTACHEDONLY | DIEDFL_FORCEFEEDBACK));
    IS(seen.all.size(), 1); if (seen.all.size() != 1) return;
    CHECK(seen.all[0].guidFFDriver != GUID_NULL);
    OK(d->CreateDevice(seen.all[0].guidInstance, &j, NULL));
    std::vector<DIDEVICEOBJECTINSTANCEW> objects;
    OK(j->EnumObjects(object, &objects, DIDFT_FFACTUATOR)); IS(objects.size(), 2); if (objects.size() == 2) CHECK(objects[0].guidType == GUID_XAxis && objects[1].guidType == GUID_YAxis);
    DIDEVCAPS caps = { sizeof caps };
    OK(j->GetCapabilities(&caps)); CHECK(caps.dwFlags & DIDC_FORCEFEEDBACK && caps.dwFlags & DIDC_FFATTACK && caps.dwFlags & DIDC_POSNEGCOEFFICIENTS && caps.dwFlags & DIDC_SATURATION && caps.dwFlags & DIDC_DEADBAND && caps.dwFlags & DIDC_STARTDELAY);
    std::vector<GUID> kinds;
    OK(j->EnumEffects(effect_kind, &kinds, DIEFT_ALL)); IS(kinds.size(), 11);
    kinds.clear(); OK(j->EnumEffects(effect_kind, &kinds, DIEFT_CONDITION)); IS(kinds.size(), 4);
    DIEFFECTINFOW info = { sizeof info };
    OK(j->GetEffectInfo(&info, GUID_Damper)); CHECK(DIEFT_GETTYPE(info.dwEffType) == DIEFT_CONDITION && info.dwEffType & DIEFT_DEADBAND && !(info.dwEffType & DIEFT_FFATTACK));
    IS(j->GetEffectInfo(&info, GUID_CustomForce), DIERR_DEVICENOTREG);
    OK(j->SetDataFormat(&c_dfDIJoystick2));
    HWND h = window(plain, false);
    OK(j->SetCooperativeLevel(h, DISCL_BACKGROUND | DISCL_EXCLUSIVE));
    DIPROPDWORD v = { { sizeof v, sizeof(DIPROPHEADER), 0, DIPH_DEVICE }, 5000 };
    OK(j->SetProperty(DIPROP_FFGAIN, &v.diph));
    reports();
    OK(j->Acquire());
    hears("as it is acquired: a reset, the motors on, and half of all force", { "1 1c 04", "1 1c 01", "1 1d 80" });

    // A constant force to the left, for 1.5 s from 20 ms on, with half of its strength and an envelope.
    DWORD axis = DIJOFS_X; LONG way = 1;
    DICONSTANTFORCE constant = { -5000 };
    DIENVELOPE rise = { sizeof rise, 0, 200000, 10000, 100000 };
    DIEFFECT f = { sizeof f, DIEFF_CARTESIAN | DIEFF_OBJECTOFFSETS, 1500000, 0, 5000, DIEB_NOTRIGGER, 0, 1, &axis, &way, &rise, sizeof constant, &constant, 20000 };
    OK(j->CreateEffect(GUID_ConstantForce, &f, &e, NULL)); if (!e) return;
    hears("a constant force", { "2 05 01 00 00", "1 11 01 01 dc 05 ff ff 14 00 80 ff 05 40 00", "1 15 01 78 ec", "1 12 01 00 ff c8 00 64 00" });
    OK(e->Start(2, 0)); hears("its start, twice", { "1 1a 01 01 02" });
    DWORD state = 0;
    OK(e->GetEffectStatus(&state)); CHECK(state & DIEGES_PLAYING);
    // As a game does in each of its frames.
    constant.lMagnitude = 10000; OK(e->SetParameters(&f, DIEP_TYPESPECIFICPARAMS)); hears("another strength alone", { "1 15 01 10 27" });
    way = -1; f.dwDuration = INFINITE; OK(e->SetParameters(&f, DIEP_DIRECTION | DIEP_DURATION | DIEP_START)); hears("the other way, without an end", { "1 11 01 01 ff ff ff ff 14 00 80 ff 05 c0 00", "1 1a 01 01 01" });
    for (int i = 0; i < 2000; i++) { constant.lMagnitude = i; OK(e->SetParameters(&f, DIEP_TYPESPECIFICPARAMS)); }
    auto many = reports(); CHECK(!many.empty() && many.back() == "1 15 01 cf 07");       // the last one counts, however many were left out

    // A spring of one axis, in the middle and softer to the left; then a damper of both axes with numbers of their own.
    DICONDITION soft = { 0, 8000, 4000, 10000, 5000, 200 };
    f = { sizeof f, DIEFF_CARTESIAN | DIEFF_OBJECTOFFSETS, INFINITE, 0, DI_FFNOMINALMAX, DIEB_NOTRIGGER, 0, 1, &axis, &way, NULL, sizeof soft, &soft, 0 }; way = 1;
    OK(j->CreateEffect(GUID_Spring, &f, &s, NULL)); if (!s) return;
    hears("a spring", { "2 05 08 00 00", "1 11 02 08 ff ff ff ff 00 00 ff ff 05 40 00", "1 13 02 00 00 00 40 1f a0 0f 10 27 88 13 c8 00" });
    DICONDITION back[2] = {}; DIEFFECT q = { sizeof q }; q.dwFlags = DIEFF_CARTESIAN | DIEFF_OBJECTOFFSETS;
    IS(s->GetParameters(&q, DIEP_TYPESPECIFICPARAMS), DIERR_MOREDATA); IS(q.cbTypeSpecificParams, sizeof soft);
    q.lpvTypeSpecificParams = back; OK(s->GetParameters(&q, DIEP_TYPESPECIFICPARAMS)); CHECK(!memcmp(back, &soft, sizeof soft));
    DWORD axes[2] = { DIJOFS_X, DIJOFS_Y }; LONG ways[2] = { 0, 0 };
    DICONDITION two[2] = { { 0, 1000, 1000, 10000, 10000, 0 }, { -100, 2000, -2000, 10000, 10000, 0 } };
    f.cAxes = 2; f.rgdwAxes = axes; f.rglDirection = ways; f.cbTypeSpecificParams = sizeof two; f.lpvTypeSpecificParams = two;
    OK(j->CreateEffect(GUID_Damper, &f, &w, NULL)); if (!w) return;
    hears("a damper of two axes, which isn't turned", { "2 05 09 00 00", "1 11 03 09 ff ff ff ff 00 00 ff ff 03 40 00", "1 13 03 00 00 00 e8 03 e8 03 10 27 10 27 00 00", "1 13 03 01 9c ff d0 07 30 f8 10 27 10 27 00 00" });
    IS(j->CreateEffect(GUID_Friction, &f, &u, NULL), DIERR_DEVICEFULL);
    reports();
    OK(s->Start(INFINITE, DIES_SOLO)); hears("the spring alone, for good", { "1 1a 02 02 ff" });
    OK(e->GetEffectStatus(&state)); IS(state, 0); OK(s->GetEffectStatus(&state)); CHECK(state & DIEGES_PLAYING);
    OK(s->Stop()); hears("its end", { "1 1a 02 03 00" });
    IS(w->Release(), 0); hears("its place is given back", { "1 1a 03 03 00", "1 1b 03" });
    soft.dwPositiveSaturation = 10001; f.cAxes = 1; f.cbTypeSpecificParams = sizeof soft; f.lpvTypeSpecificParams = &soft; IS(s->SetParameters(&f, DIEP_TYPESPECIFICPARAMS), DIERR_INVALIDPARAM);

    // All of the device.
    OK(j->SendForceFeedbackCommand(DISFFC_PAUSE)); OK(j->SendForceFeedbackCommand(DISFFC_CONTINUE)); OK(j->SendForceFeedbackCommand(DISFFC_SETACTUATORSOFF)); OK(j->SendForceFeedbackCommand(DISFFC_SETACTUATORSON)); OK(j->SendForceFeedbackCommand(DISFFC_STOPALL));
    v.dwData = 10000; OK(j->SetProperty(DIPROP_FFGAIN, &v.diph));
    hears("commands", { "1 1c 05", "1 1c 06", "1 1c 02", "1 1c 01", "1 1c 03", "1 1d ff" });
    OK(j->Unacquire());
    hears("letting go of it", { "1 1a 01 03 00", "1 1b 01", "1 1a 02 03 00", "1 1b 02", "1 1c 03", "1 1c 04" });
    IS(e->Start(1, 0), DIERR_NOTEXCLUSIVEACQUIRED);
    IS(e->Release(), 0); IS(s->Release(), 0); IS(j->Release(), 0); hears("nothing more", {});

    // The same wheel again, with room again: a wave and a ramp, made before it is acquired. By a button, which the wheel isn't told of.
    put(hid, ""); Sleep(150);
    put(hid, std::string("1234 beef 0100 Mast Test Wheel\n") + wheel + "\n01 00 00 ff ff ff 00 00\n06 3\n"); Sleep(150);
    OK(d->CreateDevice(seen.all[0].guidInstance, &j, NULL)); OK(j->SetDataFormat(&c_dfDIJoystick2)); OK(j->SetCooperativeLevel(h, DISCL_BACKGROUND | DISCL_EXCLUSIVE));
    DIPERIODIC wave = { 8000, -1000, 9000, 100000 }; DIRAMPFORCE ramp = { -10000, 10000 }; LONG polar[2] = { 4500, 0 };
    f = { sizeof f, DIEFF_POLAR | DIEFF_OBJECTOFFSETS, INFINITE, 0, DI_FFNOMINALMAX, DIJOFS_BUTTON(1), INFINITE, 2, axes, polar, NULL, sizeof wave, &wave, 0 };
    OK(j->CreateEffect(GUID_Sine, &f, &w, NULL)); if (!w) return;
    f.dwDuration = 1000000; f.dwTriggerButton = DIEB_NOTRIGGER; f.cbTypeSpecificParams = sizeof ramp; f.lpvTypeSpecificParams = &ramp; OK(j->CreateEffect(GUID_RampForce, &f, &u, NULL)); if (!u) return;
    reports(); OK(j->Acquire()); hears("nothing of them yet", { "1 1c 04", "1 1c 01", "1 1d ff" });
    OK(w->Download()); hears("a wave to the upper right", { "2 05 04 00 00", "1 11 01 04 ff ff ff ff 00 00 ff ff 07 20 00", "1 14 01 40 1f 18 fc 40 64 00" });
    OK(u->Start(1, 0)); hears("a ramp", { "2 05 02 00 00", "1 11 02 02 e8 03 ff ff 00 00 ff ff 07 20 00", "1 16 02 81 7f", "1 1a 02 01 01" });
    put(hid, std::string("1234 beef 0100 Mast Test Wheel\n") + wheel + "\n01 00 00 ff ff ff 02 00\n"); hears("a button is pressed", { "1 1a 01 01 01" });
    put(hid, std::string("1234 beef 0100 Mast Test Wheel\n") + wheel + "\n01 00 00 ff ff ff 00 00\n"); hears("and let go", { "1 1a 01 03 00" });
    IS(w->Release(), 0); IS(u->Release(), 0); IS(j->Release(), 0); IS(d->Release(), 0);
    DestroyWindow(h);
    put(hid, "");
}

// Logitech's wheels, by their own two protocols. The bytes are from the tables of its "Force Feedback Protocol V1.6".
static const char *const classic_wheel =      // its turn, three pedals, 16 buttons, and the seven bytes of chapter 3
    "05 01 09 04 a1 01 09 30 15 00 26 ff 3f 75 10 95 01 81 02 09 31 09 32 09 35 26 ff 00 75 08 95 03 81 02 05 09 19 01 29 10 25 01 75 01 95 10 81 02 06 00 ff 09 02 26 ff 00 75 08 95 07 91 02 c0";
static const char *const hidpp_wheel =        // the same with numbers for its reports, and HID++'s of 20 and 60 bytes
    "05 01 09 04 a1 01 85 01 09 30 16 00 80 26 ff 7f 75 10 95 01 81 02 09 31 09 32 09 35 15 00 26 ff 00 75 08 95 03 81 02 05 09 19 01 29 10 25 01 75 01 95 10 81 02 c0 "
    "06 43 ff 0a 02 06 a1 01 85 11 75 08 95 13 15 00 26 ff 00 09 02 81 00 09 02 91 00 c0 06 43 ff 0a 04 06 a1 01 85 12 75 08 95 3b 15 00 26 ff 00 09 04 81 00 09 04 91 00 c0";
static const char *const console_wheel = "05 01 09 05 a1 01 85 01 09 30 15 00 26 ff 00 75 08 95 01 81 02 06 00 ff 85 30 09 30 75 08 95 3f 91 02 c0";
static std::string filled(const char *start, size_t size) { std::string s = start; while (s.size() < 1 + 3 * size) s += " 00"; return s; }
static std::string seven(const char *t) { return filled((std::string("1 00 ") + t).c_str(), 8); }
static std::string twenty(const char *t) { return filled((std::string("1 11 ff ") + t).c_str(), 20); }
static std::string sixty(const char *t) { return filled((std::string("1 12 ff ") + t).c_str(), 60); }
static IDirectInput8W *d8() { IDirectInput8W *d; OK(DirectInput8Create(GetModuleHandleW(NULL), DIRECTINPUT_VERSION, IID_IDirectInput8W, (void **)&d, NULL)); return d; }
static IDirectInputDevice8W *the_wheel(IDirectInput8W *d, size_t kinds_wanted, HWND h) {
    Seen seen; IDirectInputDevice8W *j = NULL;
    OK(d->EnumDevices(DI8DEVCLASS_GAMECTRL, device, &seen, DIEDFL_ATTACHEDONLY | DIEDFL_FORCEFEEDBACK));
    IS(seen.all.size(), 1); if (seen.all.size() != 1) return NULL;
    IS(GET_DIDEVICE_TYPE(seen.all[0].dwDevType), DI8DEVTYPE_DRIVING);
    OK(d->CreateDevice(seen.all[0].guidInstance, &j, NULL));
    std::vector<DIDEVICEOBJECTINSTANCEW> objects; OK(j->EnumObjects(object, &objects, DIDFT_FFACTUATOR)); IS(objects.size(), 1); if (objects.size() == 1) CHECK(objects[0].guidType == GUID_XAxis);
    std::vector<GUID> kinds; OK(j->EnumEffects(effect_kind, &kinds, DIEFT_ALL)); IS(kinds.size(), kinds_wanted);
    OK(j->SetDataFormat(&c_dfDIJoystick2)); OK(j->SetCooperativeLevel(h, DISCL_BACKGROUND | DISCL_EXCLUSIVE));
    return j;
}
static void ends_with(const char *what, std::vector<std::string> want) {
    auto got = reports();
    CHECK(got.size() >= want.size() && std::equal(want.rbegin(), want.rend(), got.rbegin()));
    if (got.size() < want.size() || !std::equal(want.rbegin(), want.rend(), got.rbegin())) { printf("  %s\n", what); for (auto &s : got) printf("    is        %s\n", s.c_str()); }
}
static void plug(const char *ids, const char *descriptor, const char *report, const char *more = "") { put(hid, ""); Sleep(150); put(hid, std::string(ids) + "\n" + descriptor + "\n" + report + "\n" + more + "\n"); Sleep(150); }
static void logitech() {
    put(hid, std::string("046d c29b 1238 G27 Racing Wheel\n") + classic_wheel + "\n00 00 20 ff ff ff 00 00\n\n");
    HWND h = window(plain, false);
    auto *d = d8(); auto *j = the_wheel(d, 10, h); if (!j) return;
    reports();
    OK(j->Acquire()); hears("as it is acquired: nothing plays, and its own spring is off", { seven("f3"), seven("f5") });

    DWORD axis = DIJOFS_X; LONG way = 1; DICONSTANTFORCE constant = { -5000 };
    IDirectInputEffect *e, *s, *w, *r, *u;
    DIEFFECT f = { sizeof f, DIEFF_CARTESIAN | DIEFF_OBJECTOFFSETS, INFINITE, 0, DI_FFNOMINALMAX, DIEB_NOTRIGGER, 0, 1, &axis, &way, NULL, sizeof constant, &constant, 0 };
    OK(j->CreateEffect(GUID_ConstantForce, &f, &e, NULL)); if (!e) return; hears("made, and not started", {});
    OK(e->Start(1, 0)); hears("half a force from the left", { seven("11 00 3f 80 80 80") });
    constant.lMagnitude = 10000; OK(e->SetParameters(&f, DIEP_TYPESPECIFICPARAMS)); hears("all of it from the right", { seven("1c 00 ff 80 80 80") });
    OK(e->SetParameters(&f, DIEP_TYPESPECIFICPARAMS)); hears("the same again", {});
    way = -1; OK(e->SetParameters(&f, DIEP_DIRECTION)); hears("from the other side", { seven("1c 00 00 80 80 80") });
    DIPROPDWORD v = { { sizeof v, sizeof(DIPROPHEADER), 0, DIPH_DEVICE }, 5000 }; OK(j->SetProperty(DIPROP_FFGAIN, &v.diph)); hears("half of everything", { seven("1c 00 3f 80 80 80") });
    v.dwData = 10000; OK(j->SetProperty(DIPROP_FFGAIN, &v.diph)); reports();
    for (int i = 0; i < 2000; i++) { constant.lMagnitude = i * 5; OK(e->SetParameters(&f, DIEP_TYPESPECIFICPARAMS | DIEP_START)); }
    auto many = reports(); CHECK(!many.empty() && many.back() == seven("1c 00 00 80 80 80"));
    OK(j->SendForceFeedbackCommand(DISFFC_PAUSE)); hears("a pause", { seven("13") }); OK(j->SendForceFeedbackCommand(DISFFC_CONTINUE)); hears("and on", { seven("11 00 00 80 80 80") });
    OK(e->Stop()); hears("its end", { seven("13") });
    // The wheel knows no time, so Mast ends it: two times 300 ms.
    f.dwDuration = 300000; constant.lMagnitude = -10000; OK(e->SetParameters(&f, DIEP_DURATION | DIEP_TYPESPECIFICPARAMS)); OK(e->Start(2, 0)); Sleep(350); CHECK(reports().size() == 1); Sleep(300);
    hears("its end by itself", { seven("13") });

    // A wave, whose every step is Mast's.
    DIPERIODIC wave = { 10000, 0, 0, 200000 }; way = 1;
    f.dwDuration = INFINITE; f.cbTypeSpecificParams = sizeof wave; f.lpvTypeSpecificParams = &wave;
    OK(j->CreateEffect(GUID_Sine, &f, &w, NULL)); if (!w) return;
    int low, high, jump, before, n; std::vector<std::string> steps;
    // Once more if the Mac was too busy.
    for (int again = 0; again < 3; again++) {
    OK(w->Start(1, 0)); Sleep(450); OK(w->Stop());
    steps = reports(); low = 255, high = 0, jump = 0, before = 128, n = 0;
    for (auto &t : steps) { unsigned a, l; if (sscanf(t.c_str(), "1 00 %x 00 %x", &a, &l) != 2 || (a & 15) == 3) continue; n++; low = std::min(low, (int)l); high = std::max(high, (int)l); jump = std::max(jump, abs((int)l - before)); before = (int)l; }
    printf("  a wave of 200 ms in %d steps of up to %d, from %d to %d\n", n, jump, low, high);
    if (n > 60 && jump < 60) break;
    }
    CHECK(n > 60 && low < 6 && high > 249 && jump < 60); CHECK(!steps.empty() && steps.back() == seven("13"));

    // What the wheel does itself: three at once, and a fourth as soon as there is a place.
    DICONDITION c = { 0, 8000, 4000, 10000, 10000, 200 };
    f.cbTypeSpecificParams = sizeof c; f.lpvTypeSpecificParams = &c;
    IS(j->CreateEffect(GUID_Inertia, &f, &u, NULL), DIERR_DEVICENOTREG);
    OK(j->CreateEffect(GUID_Spring, &f, &s, NULL)); if (!s) return; OK(s->Start(1, 0)); hears("a spring", { seven("21 0b 7d 82 c6 86 ff") });
    c = { 0, 10000, -5000, 10000, 10000, 0 }; OK(j->CreateEffect(GUID_Damper, &f, &u, NULL)); OK(u->Start(1, 0)); hears("a damper that helps to the left", { seven("41 0c 08 01 0f 00") });
    c = { 0, 10000, 10000, 5000, 5000, 0 }; OK(j->CreateEffect(GUID_Friction, &f, &r, NULL)); OK(r->Start(1, 0)); hears("friction up to half", { seven("81 0e ff ff 80 00") });
    c = { 0, 10000, 0, 10000, 10000, 0 }; OK(w->Release() ? E_FAIL : S_OK); OK(j->CreateEffect(GUID_Spring, &f, &w, NULL)); OK(w->Start(1, 0)); hears("no place for another", {});
    OK(u->Stop()); hears("its place when one ends, on the right alone", { seven("41 0b 00 80 f0 00 ff") });
    OK(j->Unacquire()); ends_with("letting go: all stops, and its own spring is on", { seven("f3"), seven("f4") });
    for (auto *x : { e, s, w, r, u }) IS(x->Release(), 0);
    IS(j->Release(), 0); reports();

    // Wheels that pose as an older one, or wait for a console. None of them is there for the program.
    auto none = [&] { Seen seen; OK(d->EnumDevices(DI8DEVCLASS_GAMECTRL, device, &seen, DIEDFL_ATTACHEDONLY)); IS(seen.all.size(), 0); };
    plug("046d c294 1236 Driving Force", classic_wheel, "00 00 20 ff ff ff 00 00"); hears("a G27", { seven("f8 09 04 01") }); none();
    plug("046d c298 1222 Driving Force Pro", classic_wheel, "00 00 20 ff ff ff 00 00"); hears("a G25", { seven("f8 10") }); none();
    plug("046d c294 1350 G29 Driving Force Racing Wheel", classic_wheel, "00 00 20 ff ff ff 00 00"); hears("nothing for one that was told before", {});
    plug("046d c260 1350 G29 Driving Force Racing Wheel", console_wheel, "01 80"); hears("a G29 that waits for a PlayStation 4", { filled("1 30 f8 09 05 01", 64) }); none();
    plug("046d c298 1000 Driving Force Pro", classic_wheel, "00 00 20 ff ff ff 00 00"); hears("a real Driving Force Pro", {});

    // HID++, with three places.
    plug("046d c262 9602 G920 Driving Force Racing Wheel", hidpp_wheel, "01 00 00 ff ff ff 00 00", "8123 3");
    j = the_wheel(d, 11, h); if (!j) return;
    hears("it is asked what it has", { twenty("00 0d 81 23"), twenty("0c 0d"), twenty("0c 7d") });
    OK(j->Acquire()); hears("a reset, and all of the force, with the person's own gain as it was", { twenty("0c 1d"), twenty("0c 8d ff ff 12 34") });
    DIENVELOPE rise = { sizeof rise, 0, 200000, 10000, 100000 }; constant.lMagnitude = -5000;
    f = { sizeof f, DIEFF_CARTESIAN | DIEFF_OBJECTOFFSETS, 1500000, 0, 5000, DIEB_NOTRIGGER, 0, 1, &axis, &way, &rise, sizeof constant, &constant, 20000 };
    OK(j->CreateEffect(GUID_ConstantForce, &f, &e, NULL)); if (!e) return; hears("a constant force", { twenty("0c 2d 00 00 05 dc 00 14 e0 00 00 00 c8 80 00 64") });
    OK(e->Start(2, 0)); hears("its start, twice", { twenty("0c 2d 01 80 0b b8 00 14 e0 00 00 00 c8 80 00 64") });
    f.dwDuration = INFINITE; f.dwGain = 10000; f.dwStartDelay = 0; f.lpEnvelope = NULL; f.cbTypeSpecificParams = sizeof wave; f.lpvTypeSpecificParams = &wave; wave = { 8000, -1000, 9000, 100000 };
    OK(j->CreateEffect(GUID_Sine, &f, &w, NULL)); if (!w) return; hears("a wave, in the longer report", { sixty("0c 2d 00 01 00 00 00 00 66 66 f3 33 00 64 40 00") });
    f.cbTypeSpecificParams = sizeof c; f.lpvTypeSpecificParams = &c; c = { 0, 8000, 4000, 10000, 5000, 200 };
    OK(j->CreateEffect(GUID_Spring, &f, &s, NULL)); if (!s) return; hears("a spring", { sixty("0c 2d 00 06 00 00 00 00 80 00 33 33 02 8f 00 00 66 66 ff ff") });
    IS(j->CreateEffect(GUID_Damper, &f, &u, NULL), DIERR_DEVICEFULL); reports();
    OK(s->Start(1, 0)); reports(); OK(j->SendForceFeedbackCommand(DISFFC_PAUSE)); hears("a pause", { twenty("0c 3d 01 03"), twenty("0c 3d 03 03") }); OK(j->SendForceFeedbackCommand(DISFFC_CONTINUE)); hears("and on", { twenty("0c 3d 01 02"), twenty("0c 3d 03 02") });
    OK(s->Stop()); hears("its end", { twenty("0c 3d 03 01") }); IS(w->Release(), 0); hears("a place is given back", { twenty("0c 4d 02") });
    OK(j->SendForceFeedbackCommand(DISFFC_SETACTUATORSOFF)); hears("the motor off", { twenty("0c 8d 00 00 12 34") }); OK(j->SendForceFeedbackCommand(DISFFC_SETACTUATORSON)); hears("and on", { twenty("0c 8d ff ff 12 34") });
    OK(j->Unacquire()); ends_with("letting go: a reset, and its gain as it was", { twenty("0c 1d"), twenty("0c 8d c0 00 12 34") });
    IS(e->Release(), 0); IS(s->Release(), 0); IS(j->Release(), 0);

    // One that doesn't answer is a wheel without forces.
    plug("046d c26e 0100 G923 Racing Wheel", hidpp_wheel, "01 00 00 ff ff ff 00 00");
    for (DWORD flags : { DIEDFL_ATTACHEDONLY | DIEDFL_FORCEFEEDBACK, DIEDFL_ATTACHEDONLY }) { Seen seen; OK(d->EnumDevices(DI8DEVCLASS_GAMECTRL, device, &seen, flags)); IS(seen.all.size(), flags == DIEDFL_ATTACHEDONLY); }
    IS(d->Release(), 0); DestroyWindow(h); put(hid, "");
}
// A program that ends while a wheel pushes. run.sh looks at what the wheel was told last.
static void left() {
    put(hid, std::string("046d c24f 8900 G29 Driving Force Racing Wheel\n") + classic_wheel + "\n00 00 20 ff ff ff 00 00\n\n");
    auto *d = d8(); auto *j = the_wheel(d, 9, window(plain, false)); if (!j) return;
    OK(j->Acquire());
    DWORD axis = DIJOFS_X; LONG way = 1; DICONSTANTFORCE constant = { 10000 }; IDirectInputEffect *e;
    DIEFFECT f = { sizeof f, DIEFF_CARTESIAN | DIEFF_OBJECTOFFSETS, INFINITE, 0, DI_FFNOMINALMAX, DIEB_NOTRIGGER, 0, 1, &axis, &way, NULL, sizeof constant, &constant, 0 };
    OK(j->CreateEffect(GUID_ConstantForce, &f, &e, NULL)); OK(e->Start(1, 0)); hears("a G29 pushes", { seven("f3"), seven("f5"), seven("11 00 ff 80 80 80") });
}

// Action maps, with the semantics of a racing game, of any device, and of the keyboard and the mouse.
struct Mapped { DIACTIONFORMATW *f; IDirectInputDevice8W *pad; std::vector<DWORD> kinds, flags, left; };
static BOOL CALLBACK by_semantics(const DIDEVICEINSTANCEW *i, IDirectInputDevice8W *j, DWORD flags, DWORD left, void *p) {
    auto *m = (Mapped *)p;
    m->kinds.push_back(GET_DIDEVICE_TYPE(i->dwDevType)); m->flags.push_back(flags); m->left.push_back(left);
    if (GET_DIDEVICE_TYPE(i->dwDevType) == DI8DEVTYPE_GAMEPAD) { m->pad = j; j->AddRef(); }
    return DIENUM_CONTINUE;
}
static void actions() {
    put(pads, "0 0 0 0 0 0 0 0\n");
    IDirectInput8W *d;
    OK(DirectInput8Create(GetModuleHandleW(NULL), DIRECTINPUT_VERSION, IID_IDirectInput8W, (void **)&d, NULL));
    DIACTIONW a[10] = {};
    CHECK((DIBUTTON_FLYINGH_MENU & 0x7FF) == 0x4FD);         // each genre's menu
    // DIAXIS_DRIVINGR_STEER, DIBUTTON_DRIVINGR_SHIFTUP, …SHIFTDOWN and …MENU, which mingw doesn't have.
    const DWORD wanted[10] = { 0x01008A01, 0x01000C01, 0x01000C02, 0x010004FD, DIAXIS_ANY_Y_1, DIPOV_ANY_1, DIKEYBOARD_SPACE, DIMOUSE_BUTTON0, DIAXIS_ANY_R_1, DIBUTTON_ANY(3) };
    for (int i = 0; i < 10; i++) { a[i].uAppData = 100 + i; a[i].dwSemantic = wanted[i]; a[i].lptszActionName = L"Action"; }
    a[9].dwFlags = DIA_APPNOMAP;
    DIACTIONFORMATW f = {};
    f.dwSize = sizeof f; f.dwActionSize = sizeof(DIACTIONW); f.dwDataSize = sizeof a / sizeof *a * 4; f.dwNumActions = 10; f.rgoAction = a; f.guidActionMap = { 0x4D617374, 1, 2, { 3 } }; f.dwGenre = 0x01000000; f.dwBufferSize = 16; f.lAxisMin = -100; f.lAxisMax = 100;
    Mapped m = { &f };
    OK(d->EnumDevicesBySemantics(NULL, &f, by_semantics, &m, DIEDBSFL_ATTACHEDONLY));
    IS(m.kinds.size(), 3); if (m.kinds.size() != 3 || !m.pad) return;
    CHECK(m.kinds[0] == DI8DEVTYPE_GAMEPAD && m.left[0] == 2 && m.left[2] == 0 && m.flags[0] & DIEDBS_MAPPEDPRI1);
    auto *j = m.pad;
    OK(j->BuildActionMap(&f, NULL, DIDBAM_DEFAULT));
    static const DWORD kinds[10] = { DIDFT_ABSAXIS, DIDFT_PSHBUTTON, DIDFT_PSHBUTTON, DIDFT_PSHBUTTON, DIDFT_ABSAXIS, DIDFT_POV, 0, 0, DIDFT_ABSAXIS, 0 }, numbers[10] = { 0, 0, 1, 7, 1, 0, 0, 0, 3, 0 };
    for (int i = 0; i < 10; i++) if (kinds[i] ? a[i].dwHow != DIAH_DEFAULT || DIDFT_GETTYPE(a[i].dwObjID) != kinds[i] || DIDFT_GETINSTANCE(a[i].dwObjID) != numbers[i] : a[i].dwHow != DIAH_UNMAPPED) printf("  action %d: how %lx, object %lx\n", i, a[i].dwHow, a[i].dwObjID), failures++;
    OK(j->SetActionMap(&f, L"Player", DIDSAM_DEFAULT));
    DIPROPSTRING name = { { sizeof name, sizeof(DIPROPHEADER), 0, DIPH_DEVICE }, L"" };
    OK(j->GetProperty(DIPROP_USERNAME, &name.diph)); CHECK(!wcscmp(name.wsz, L"Player"));
    HWND h = window(plain, false);
    OK(j->SetCooperativeLevel(h, DISCL_BACKGROUND | DISCL_NONEXCLUSIVE));
    OK(j->Acquire());
    IS(j->SetActionMap(&f, NULL, DIDSAM_DEFAULT), DIERR_ACQUIRED);
    put(pads, "0 1011 0 0 32767 0 0 0\n"); Sleep(50);
    LONG s[10];
    OK(j->GetDeviceState(sizeof s, s)); CHECK(s[0] == 100 && s[1] == 0x80 && s[2] == 0 && s[3] == 0x80 && s[5] == 0 && s[6] == 0);
    DIDEVICEOBJECTDATA data[16]; DWORD n = 16;
    OK(j->GetDeviceData(sizeof data[0], data, &n, 0));
    int right = 0;
    for (DWORD i = 0; i < n; i++) right += (data[i].uAppData == 100 && data[i].dwOfs == 0 && data[i].dwData == 100) || (data[i].uAppData == 101 && data[i].dwOfs == 4 && data[i].dwData == 0x80) || (data[i].uAppData == 105 && data[i].dwData == 0);
    IS(right, 3);
    OK(j->Unacquire());
    // What the program mapped itself stays, and taking away is asked for by itself.
    a[1].dwFlags = DIA_APPMAPPED; a[1].dwObjID = DIDFT_PSHBUTTON | DIDFT_MAKEINSTANCE(4);
    OK(j->BuildActionMap(&f, NULL, DIDBAM_DEFAULT)); CHECK(a[1].dwHow == DIAH_APPREQUESTED && DIDFT_GETINSTANCE(a[1].dwObjID) == 4);
    a[1].dwFlags = 0; OK(j->BuildActionMap(&f, NULL, DIDBAM_INITIALIZE)); CHECK(a[0].dwHow == DIAH_UNMAPPED && a[1].dwHow == DIAH_UNMAPPED);
    IS(j->SetActionMap(&f, NULL, DIDSAM_DEFAULT), DI_NOEFFECT);
    f.dwDataSize = 12; IS(j->BuildActionMap(&f, NULL, DIDBAM_DEFAULT), DIERR_INVALIDPARAM);
    IS(j->Release(), 0); d->Release(); DestroyWindow(h);
    // The A form, whose structure has another size.
    IDirectInput8A *da; DIACTIONA one = {}; DIACTIONFORMATA fa = {}; IDirectInputDevice8A *ja;
    OK(DirectInput8Create(GetModuleHandleW(NULL), DIRECTINPUT_VERSION, IID_IDirectInput8A, (void **)&da, NULL));
    one.dwSemantic = DIKEYBOARD_SPACE; fa.dwSize = sizeof fa; fa.dwActionSize = sizeof one; fa.dwDataSize = 4; fa.dwNumActions = 1; fa.rgoAction = &one;
    OK(da->CreateDevice(GUID_SysKeyboard, &ja, NULL)); OK(ja->BuildActionMap(&fa, NULL, DIDBAM_DEFAULT)); CHECK(one.guidInstance == GUID_SysKeyboard && DIDFT_GETINSTANCE(one.dwObjID) == DIK_SPACE);
    ja->Release(); da->Release();
    put(pads, "");
}

// The mouse as a pointer, as Unity's games read it: its messages take the place of the mouse's own.
static int point_in, point_down, point_up, point_moves, point_mouse; static bool point_default; static POINT point_at; static UINT32 point_flags, point_id;
static LRESULT CALLBACK pointer_proc(HWND w, UINT m, WPARAM a, LPARAM l) {
    if (m == WM_LBUTTONDOWN || m == WM_LBUTTONUP) point_mouse++;
    if (m >= 0x245 && m <= 0x24A) {
        if (m == 0x249) point_in++;
        if (m == 0x245) point_moves++;
        if (m == 0x247) point_up++;
        if (m == 0x246) { point_down++; point_id = LOWORD(a); point_flags = HIWORD(a); point_at = { (short)LOWORD(l), (short)HIWORD(l) }; }
        if (!point_default) return 0;
    }
    return DefWindowProcW(w, m, a, l);
}
struct Pointer { DWORD type; UINT32 id, frame, flags; HANDLE device; HWND target; POINT pixel, himetric, raw_pixel, raw_himetric; DWORD time; UINT32 history; INT32 data; DWORD keys; UINT64 counter; DWORD change; };
static void pointer() {
    HMODULE u = GetModuleHandleW(L"user32.dll");
    auto enable = (BOOL (WINAPI *)(BOOL))GetProcAddress(u, "EnableMouseInPointer"); auto enabled = (BOOL (WINAPI *)())GetProcAddress(u, "IsMouseInPointerEnabled");
    auto type = (BOOL (WINAPI *)(UINT32, DWORD *))GetProcAddress(u, "GetPointerType"); auto info = (BOOL (WINAPI *)(UINT32, Pointer *))GetProcAddress(u, "GetPointerInfo");
    CHECK(enable && enabled && type && info); if (!enable || !enabled || !type || !info) return;
    IS(sizeof(Pointer), sizeof(void *) == 8 ? 96 : 88);
    CHECK(!enabled()); CHECK(enable(TRUE)); CHECK(enabled()); CHECK(enable(TRUE));
    CHECK(!enable(FALSE)); IS(GetLastError(), ERROR_ACCESS_DENIED);      // once in a process
    HWND w = window(pointer_proc);
    pump(200);
    puts("pointer: ready"); fflush(stdout);
    SetWindowTextW(w, L"Input ready");
    DWORD end = GetTickCount() + 5000;
    bool asked = false;
    while ((int)(end - GetTickCount()) > 0 && !point_up) {
        pump(5);
        if (point_down && !asked) {
            asked = true;
            DWORD kind = 0; Pointer p = {};
            CHECK(type(point_id, &kind)); IS(kind, 4);                    // PT_MOUSE
            CHECK(info(point_id, &p)); IS(p.type, 4); IS(p.id, point_id); CHECK(p.target == w);
            POINT c; GetCursorPos(&c); CHECK(p.pixel.x == c.x && p.pixel.y == c.y);
        }
    }
    printf("pointer: %d in, %d moves, %d down, %d up, flags %x, %d of the mouse's own\n", point_in, point_moves, point_down, point_up, point_flags, point_mouse);
    CHECK(point_in >= 1 && point_down == 1 && point_up == 1 && point_mouse == 0);
    // In range, in contact, the first button, primary.
    CHECK((point_flags & 0x16) == 0x16);
    // A window that leaves them to DefWindowProc gets the mouse's.
    point_default = true;
    SetWindowTextW(w, L"Input again");
    end = GetTickCount() + 5000;
    while ((int)(end - GetTickCount()) > 0 && point_mouse < 2) pump(5);
    IS(point_mouse, 2);
    DestroyWindow(w);
}

// The Mac's Quit, for a program that hides its window when it is closed, as one with an icon in the tray does. With `stuck`
// it doesn't end when it is told either.
static bool quit_stuck; static int quit_asked, quit_told;
static LRESULT CALLBACK quit_proc(HWND w, UINT m, WPARAM a, LPARAM l) {
    if (m == WM_CLOSE) { puts("quit: closed"); fflush(stdout); ShowWindow(w, SW_HIDE); return 0; }
    if (m == WM_QUERYENDSESSION) { quit_asked++; CHECK(l & 1); return TRUE; }
    if (m == WM_ENDSESSION) { quit_told++; CHECK(a && l & 1); if (!quit_stuck) PostQuitMessage(0); return 0; }
    return DefWindowProcW(w, m, a, l);
}
static void quit_it(bool stuck) {
    quit_stuck = stuck;
    HWND w = window(quit_proc);
    pump(200);
    SetWindowTextW(w, L"Input ready");
    DWORD end = GetTickCount() + (stuck ? 40000 : 10000);
    MSG m;
    bool over = false;
    while (!over && (int)(end - GetTickCount()) > 0) { while (PeekMessageW(&m, NULL, 0, 0, PM_REMOVE)) { if (m.message == WM_QUIT) over = true; DispatchMessageW(&m); } Sleep(10); }
    printf("quit: asked %d, told %d\n", quit_asked, quit_told);
    CHECK(over && quit_asked == 1 && quit_told == 1);
}
// Quit should give a program time to finish even after it has destroyed its last window.
static void finish() {
    HWND w = window(plain);
    SetWindowTextW(w, L"Input ready");
    pump(7000);
    CHECK(!IsWindow(w));
}
static void quit() { quit_it(false); }
static void stuck() { quit_it(true); }

int main(int count, char **a) {
    static const struct { const char *name; void (*run)(); } all[] = { { "xinput", xinput }, { "controllers", controllers }, { "dinput", dinput }, { "rawinput", rawinput }, { "hid", hid_device }, { "devices", devices }, { "olddinput", olddinput },
        { "forces", forces }, { "wheels", wheels }, { "logitech", logitech }, { "left", left }, { "actions", actions }, { "pointer", pointer }, { "quit", quit }, { "finish", finish }, { "stuck", stuck }, { "keeper", keeper }, { "turns", turns } };
    if (count < 3) return 2;
    if (!strcmp(a[1], "opens")) return !opens(std::wstring(a[2], a[2] + strlen(a[2])).c_str());
    pads = std::string(a[2]) + "\\pads";
    hid = std::string(a[2]) + "\\hid";
    for (auto &t : all) if (!strcmp(a[1], t.name)) { t.run(); printf("%s: done, %d failed\n", t.name, failures); }
    return failures != 0;
}
