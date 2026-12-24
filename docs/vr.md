<sub>[Mast](../README.md) / [Docs](../README.md#docs) / VR</sub>

# VR headsets

**Mast's app has a page for a headset.** It installs [MetalVR](https://github.com/metalsharp/MetalVR), which connects the headset to the Mac, and sets up SteamVR in Mast.

> [!NOTE]
> No headset has been tried with Mast yet. What was tried is MetalVR 0.4.0 with its made-up headset: it starts, shows Mast's window in its home, and takes a
> controller's clicks there.

## Set it up

Open **VR headset** in the app, choose yours, and follow the steps. They differ by headset; these are the same for all:

| Step | What happens |
| --- | --- |
| Install MetalVR | A download of 37 MB from its page on GitHub. Mast checks that it is complete, and keeps it in its own folder |
| Connect the headset | By Wi-Fi with the ALVR app, or by its cables. The page says which |
| Get SteamVR | Steam in Mast installs it. Start it once and close it again |
| Set up SteamVR | With Steam closed. Mast tells SteamVR and OpenXR games about the headset |
| Play | Start the headset on the page, then SteamVR, then the game |

While the headset is on, a game's page has **Play in VR**. Between games the headset shows Mast's app, and a controller points and clicks in it.

## Where things are

| | |
| --- | --- |
| MetalVR | `~/Library/Application Support/Mast/MetalVR` |
| Its log | `~/Library/Logs/Mast/metalvr.log` |
| Its part for Windows programs | `C:\Program Files\MetalVR` in Steam's container |

---

← [Graphics](graphics.md) · [Docs](../README.md#docs) · Next: [Sound, video and controllers](sound-and-controllers.md) →
