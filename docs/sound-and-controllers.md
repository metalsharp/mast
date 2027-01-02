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
| **Wheels and sticks** | Buttons and axes, and [force feedback](#force-feedback-of-wheels) for Logitech's wheels and those that follow USB's standard |

> [!NOTE]
> Tested with virtual controllers. Of real ones, a person has played with an Xbox One controller on a cable.

### Force feedback of wheels

Plug the wheel in before you start the game. Nothing has to be installed.

| Wheel | Force feedback |
| --- | --- |
| **Logitech G25, G27, G29, Driving Force GT and Pro, G923 for PlayStation** | Forces, springs and dampers. Friction on all but the G29 and the G923 |
| **Logitech G920, G923 for Xbox** | The same, and inertia. Only once the wheel is in its PC mode, which Mast can't switch it to |
| **Wheels that follow USB's standard** (PID 1.0) | What the wheel has |

Older Logitech wheels start as a simpler one, and the G29 and G923 may wait for a PlayStation. Mast tells them to show what they are, so a wheel
may turn up a moment after the game. The wheel's rotation stays as it is set.

**Other wheels** have a language of their own, which Mast doesn't speak. [Torqer](https://torqer.app) speaks some of them, a Mac app
of another maker with a free trial. Its own installer doesn't know Mast, so its DLL goes beside the game by hand:

1. Put Torqer into Applications. In the Finder, click it with the Control key, choose **Show Package Contents**, and open `Contents/Resources`.
2. Copy `dinput8_64.dll` into the folder of the game's program and name it `dinput8.dll`. For a 32-bit game it is `dinput8_32.dll`.
3. Start Torqer and connect the wheel, then start the game. To undo it, delete the DLL.

> [!NOTE]
> No real wheel was tried with any of this. Mast's part was tested with wheels that exist as files, byte by byte against Logitech's and USB's
> documents, and Torqer's DLL 8.1 with a program that plays forces: what it sends to its app was right. The app itself wasn't tried. If a wheel
> pulls the wrong way, switch the game's own option for inverted force feedback, and please open an issue.

**Mast's app works with a controller, too.** Press its menu button while the app is in front, and [Big Picture](../app/README.md#big-picture) shows your games
over the whole screen.

## Video

H.264, HEVC, AAC, MP3 and other common formats play. **Windows Media (WMV, WMA, VC-1) doesn't**, as its licence isn't settled.

More: the [Full Mast Specification](specification.md#14-bridges-and-engines) on [sound](specification.md#sound), [video](specification.md#video) and [controllers](specification.md#controllers).

---

← [Graphics](graphics.md) · [Docs](../README.md#docs) · Next: [Windows and the desktop](windows.md) →
