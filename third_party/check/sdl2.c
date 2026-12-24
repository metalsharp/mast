// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// sdl2: programs for SDL 2 get SDL 3 underneath, with its drivers for pads. Opens no window.
#include <SDL2/SDL.h>
#include <mach-o/dyld.h>
#include <stdio.h>
#include <string.h>

int main(void) {
  int bad = 0, three = 0;
  SDL_version v;
  SDL_SetMainReady();
  SDL_SetHint(SDL_HINT_VIDEODRIVER, "dummy"); SDL_SetHint(SDL_HINT_AUDIODRIVER, "dummy");
  SDL_GetVersion(&v);
  printf("  SDL %d.%d.%d, %s\n", v.major, v.minor, v.patch, SDL_GetRevision());
  if (v.major != 2) bad = 1, printf("  FAILED: version\n");
  if (SDL_Init(SDL_INIT_GAMECONTROLLER | SDL_INIT_HAPTIC | SDL_INIT_AUDIO | SDL_INIT_VIDEO)) { printf("  FAILED: SDL_Init: %s\n", SDL_GetError()); return 1; }
  for (uint32_t i = 0; i < _dyld_image_count(); i++) if (strstr(_dyld_get_image_name(i), "/libSDL3.0.dylib")) three++;
  if (three != 1) bad = 1, printf("  FAILED: libSDL3 is loaded %d times\n", three);
  int id = SDL_JoystickAttachVirtual(SDL_JOYSTICK_TYPE_GAMECONTROLLER, SDL_CONTROLLER_AXIS_MAX, SDL_CONTROLLER_BUTTON_MAX, 0);
  SDL_GameController *pad = id >= 0 && SDL_IsGameController(id) ? SDL_GameControllerOpen(id) : NULL;
  if (!pad) { printf("  FAILED: no virtual pad: %s\n", SDL_GetError()); return 1; }
  SDL_JoystickSetVirtualButton(SDL_GameControllerGetJoystick(pad), SDL_CONTROLLER_BUTTON_B, 1);
  SDL_GameControllerUpdate();
  if (!SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_B)) bad = 1, printf("  FAILED: the virtual pad's state\n");
  else printf("  %d mappings, a virtual pad works, video driver %s\n", SDL_GameControllerNumMappings(), SDL_GetCurrentVideoDriver());
  SDL_GameControllerClose(pad);
  SDL_Quit();
  return bad;
}
