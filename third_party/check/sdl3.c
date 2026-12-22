// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// sdl3: SDL 3 loads, its gamepads start, a pad made of nothing works, and libusb is found. Opens no window.
#include <SDL3/SDL.h>
#include <mach-o/dyld.h>
#include <stdio.h>
#include <string.h>

int main(void) {
  int bad = 0, usb = 0;
  static const char *const drivers[] = {SDL_HINT_JOYSTICK_HIDAPI, SDL_HINT_JOYSTICK_HIDAPI_STEAM, SDL_HINT_JOYSTICK_HIDAPI_STEAMDECK,
    SDL_HINT_JOYSTICK_HIDAPI_STEAM_HORI, SDL_HINT_JOYSTICK_HIDAPI_XBOX, SDL_HINT_JOYSTICK_HIDAPI_XBOX_360, SDL_HINT_JOYSTICK_HIDAPI_XBOX_360_WIRELESS,
    SDL_HINT_JOYSTICK_HIDAPI_XBOX_ONE, SDL_HINT_JOYSTICK_HIDAPI_GIP, SDL_HINT_JOYSTICK_HIDAPI_8BITDO, SDL_HINT_JOYSTICK_HIDAPI_SWITCH,
    SDL_HINT_JOYSTICK_HIDAPI_SWITCH2, SDL_HINT_JOYSTICK_HIDAPI_JOY_CONS, SDL_HINT_JOYSTICK_HIDAPI_WII, SDL_HINT_JOYSTICK_HIDAPI_GAMECUBE,
    SDL_HINT_JOYSTICK_HIDAPI_PS3, SDL_HINT_JOYSTICK_HIDAPI_PS4, SDL_HINT_JOYSTICK_HIDAPI_PS5, SDL_HINT_JOYSTICK_HIDAPI_STADIA,
    SDL_HINT_JOYSTICK_HIDAPI_LUNA, SDL_HINT_JOYSTICK_HIDAPI_SHIELD, SDL_HINT_JOYSTICK_HIDAPI_FLYDIGI, SDL_HINT_JOYSTICK_HIDAPI_SINPUT,
    SDL_HINT_JOYSTICK_HIDAPI_ZUIKI, SDL_HINT_JOYSTICK_HIDAPI_LG4FF, SDL_HINT_JOYSTICK_MFI, SDL_HINT_JOYSTICK_IOKIT, SDL_HINT_HIDAPI_LIBUSB};
  SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
  SDL_SetHint(SDL_HINT_AUDIO_DRIVER, "dummy");
  int v = SDL_GetVersion();
  printf("  SDL %d.%d.%d on %s\n", SDL_VERSIONNUM_MAJOR(v), SDL_VERSIONNUM_MINOR(v), SDL_VERSIONNUM_MICRO(v), SDL_GetPlatform());
  if (v != SDL_VERSION) bad = 1, printf("  FAILED: the header is of another version\n");
  if (!SDL_Init(SDL_INIT_GAMEPAD | SDL_INIT_HAPTIC | SDL_INIT_AUDIO)) { printf("  FAILED: SDL_Init: %s\n", SDL_GetError()); return 1; }
  printf("  hints of the pads' drivers:");
  for (size_t i = 0; i < sizeof drivers / sizeof *drivers; i++) printf(" %s=%s", drivers[i] + 4, SDL_GetHint(drivers[i]) ? SDL_GetHint(drivers[i]) : "default");
  printf("\n");
  for (uint32_t i = 0; i < _dyld_image_count(); i++) if (strstr(_dyld_get_image_name(i), "/libusb-1.0.dylib")) usb = 1;
  printf("  libusb: %s\n", usb ? "loaded" : "not loaded");
  if (!usb) bad = 1, printf("  FAILED: SDL didn't find libusb\n");
  int n = 0; SDL_JoystickID *ids = SDL_GetJoysticks(&n);
  printf("  %d pads on this Mac\n", n);
  for (int i = 0; i < n; i++) printf("    %04x:%04x %s, %s\n", SDL_GetJoystickVendorForID(ids[i]), SDL_GetJoystickProductForID(ids[i]), SDL_GetJoystickNameForID(ids[i]), SDL_GetJoystickPathForID(ids[i]));
  SDL_free(ids);
  int devices = 0; struct SDL_hid_device_info *all = SDL_hid_enumerate(0, 0); for (struct SDL_hid_device_info *d = all; d; d = d->next) devices++;
  SDL_hid_free_enumeration(all); printf("  hidapi sees %d devices\n", devices);

  SDL_VirtualJoystickDesc d; SDL_INIT_INTERFACE(&d);
  d.type = SDL_JOYSTICK_TYPE_GAMEPAD; d.naxes = SDL_GAMEPAD_AXIS_COUNT; d.nbuttons = SDL_GAMEPAD_BUTTON_COUNT; d.vendor_id = 0x45e; d.product_id = 0x28e; d.name = "check";
  SDL_JoystickID id = SDL_AttachVirtualJoystick(&d);
  SDL_Gamepad *pad = id ? SDL_OpenGamepad(id) : NULL;
  if (!pad) { printf("  FAILED: no virtual pad: %s\n", SDL_GetError()); return 1; }
  SDL_SetJoystickVirtualButton(SDL_GetGamepadJoystick(pad), SDL_GAMEPAD_BUTTON_SOUTH, true);
  SDL_SetJoystickVirtualAxis(SDL_GetGamepadJoystick(pad), SDL_GAMEPAD_AXIS_LEFTX, 12345);
  SDL_UpdateGamepads();
  if (!SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_SOUTH) || SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_LEFTX) != 12345) bad = 1, printf("  FAILED: the virtual pad's state\n");
  else printf("  a virtual pad is a gamepad of type %s\n", SDL_GetGamepadStringForType(SDL_GetGamepadType(pad)));
  SDL_CloseGamepad(pad);
  SDL_Quit();
  return bad;
}
