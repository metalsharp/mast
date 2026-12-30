<sub>[Mast](../README.md) / [Docs](../README.md#docs) / Sound, video and controllers</sub>

# Sound, video and controllers

**Sound goes to the Mac's output, controllers work as Xbox pads, and videos in games play.** All of it is there from the first start.

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="../assets/docs/sound-video-controllers-dark.svg">
  <img src="../assets/docs/sound-video-controllers-light.svg" width="100%" alt="Sound, video and controllers. Sound: WASAPI, XAudio2, DirectSound, wave and MIDI functions go to one audio engine with a period of 10 ms, heard 32 ms after it is written, and from there to Core Audio. Video: Media Foundation and DirectShow use FFmpeg to read files, VideoToolbox decodes H.264 and HEVC where it can, and picture and sound go to a window or texture and to the audio engine. Controllers, up to four pads: Game Controller, SDL 3 for those that it leaves out, and IOKit for other devices feed XInput, DirectInput, raw input and hid.dll.">
</picture>

## Sound

| Works | Doesn't |
| --- | --- |
| XAudio2, DirectSound with its effects, WASAPI, wave and MIDI functions | The formats xWMA and XMA |
| Recording from the microphone. The Mac asks you first | |

Sound is heard 32 ms after a program writes it.

**MIDI instruments** are off until you allow them: set `MAST_MIDI=all`, or the name of one.

## Controllers

| | |
| --- | --- |
| **Pads** | Up to four: Xbox, PlayStation and others that the Mac knows, and Steam and 8BitDo controllers |
| **Rumble** | In XInput and DirectInput |
| **Wheels and sticks** | Buttons and axes. No force feedback |

> [!NOTE]
> Tested with virtual controllers. Of real ones, a person has played with an Xbox One controller on a cable.

**Mast's app works with a controller, too.** Press its menu button while the app is in front, and [Big Picture](../app/README.md#big-picture) shows your games
over the whole screen.

## Video

H.264, HEVC, AAC, MP3 and other common formats play. **Windows Media (WMV, WMA, VC-1) doesn't**, as its licence isn't settled.

More: the [Full Mast Specification](specification.md#14-bridges-and-engines) on [sound](specification.md#sound), [video](specification.md#video) and [controllers](specification.md#controllers).

---

← [Graphics](graphics.md) · [Docs](../README.md#docs) · Next: [Windows and the desktop](windows.md) →
