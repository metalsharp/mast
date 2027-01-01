<sub>[Mast](../README.md) / [Docs](../README.md#docs) / Differences from Windows</sub>

# Where Mast's windows differ from Microsoft's pages, and why

**The places where Mast chooses another way on purpose.** `signatures/deviations` lists the differences that the conformance tests check. These are the ones they don't reach.

Most have one of three reasons:

- **The Mac has its own way.** File dialogs are the Mac's panels, and the taskbar's button is the Dock icon.
- **Programs count on more than the page says.** Then Mast does what the programs expect.
- **There is nothing to do it with,** such as a CD drive or sound hardware with effects.

**On this page:** [Windows and controls](#windows-and-controls) · [Dialogs and the shell](#dialogs-and-the-shell) · [Rich text](#rich-text) · [Controllers](#controllers) · [Sound](#sound) · [System](#system)

## Windows and controls

| What | What the page says | What Mast does | Why |
| --- | --- | --- | --- |
| comctl32's window classes | A program loads comctl32 and calls `InitCommonControlsEx` | `CreateWindowEx` with one of its class names loads it | Programs use the classes without loading it, and work on Windows |
| Owner-drawn tabs without `TCS_FIXEDWIDTH` | All one size, from `TCM_SETITEMSIZE` | As wide as their label, image and padding, and as high as that message says | Notepad++ sets a width of 60 and draws tabs that grow with the file's name |
| `SetWindowPlacement` | Sets the show state and the places, in no order it names | Shows a hidden window in its normal state before it places it, and places it first for the other states | Notepad++ lays out its toolbar when the size comes, and a hidden one measures 0 high |
| A swap chain of no size for a window with no client area | DXGI takes the width and height from the window's client area | A graphics engine hears of a client area of at least 1 x 1, so such a swap chain is 1 x 1 | The engines refuse a size of 0, and the Epic Games Launcher's notification windows are 0 x 1: it took that for a lost device and restarted without end |
| `FlashWindowEx` | The title bar and the taskbar's button flash | The Dock icon bounces, once or until the program is in front | The Mac's way to say it |
| `SetDeviceGammaRamp` | The display has the ramp until another is set | Only while the program is in front in full screen | The rest of the Mac keeps its colors |
| `SystemParametersInfo`'s mouse, double click and accessibility keys | They change for the whole session | The program that sets them finds them again, and nothing else changes | A game shouldn't change how the Mac's own mouse and keyboard work |
| `AddClipboardFormatListener` | Hears of each change | Hears of what the program itself copies at once, and of others' when the person comes back to the program | Nothing asks the Mac's clipboard over and over |
| `PBT_APMSUSPEND` | The system waits up to two seconds for the programs | The Mac doesn't wait for them | They only hear that it sleeps |

## Dialogs and the shell

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="../assets/docs/deviations-dialog-dark.svg">
  <img src="../assets/docs/deviations-dialog-light.svg" width="100%" alt="A file dialog with IFileDialogEvents. On Windows: Show, the user looks, the choice changes, OK, Show returns, and the program hears of the change and of OK as they happen. In Mast: Show, the Mac's own panel, the user is done, then the events in order, then Show returns. The program can still refuse the choice at OK, and the panel opens again.">
</picture>

| What | What the page says | What Mast does | Why |
| --- | --- | --- | --- |
| `IFileDialogEvents` | Called while the user is in the dialog | Called once the panel is done, before `Show` returns; a program's button closes the panel for the time of its event | The dialog is the Mac's own panel |
| `SHBrowseForFolder` with a function | The function hears of each choice in the dialog, and can hold back OK | It hears of the choice once the panel is done, and its window is never shown | The dialog is the Mac's own panel |
| Folders of the shell | Views, menus and the shell's own folders, as the bin | Those of files, and a desktop with the drives and what is in the Desktop folder. `explorer.exe` shows folders and files in Finder | There is no Explorer |

## Rich text

| What | What the page says | What Mast does | Why |
| --- | --- | --- | --- |
| `RichEdit20A`, `RichEdit20W` and `RICHEDIT` | From `riched20.dll` and `riched32.dll` of different versions | One implementation, after the pages for version 4.1, but for the ends of paragraphs (CR LF in `RICHEDIT`) and ANSI text in `RICHEDIT` and `RichEdit20A` | Programs tell them apart by little else |
| Tables in rich edit controls | Cells with borders, each with paragraphs of its own | A row is one paragraph with its cells at tabs | Licences only need them to be read |
| `EM_SETUNDOLIMIT`, `EM_UNDO` with embedded objects | Objects come back too | Nothing is undone while the text has an object | A change doesn't keep references to objects |

## Controllers

| What | What the page says | What Mast does | Why |
| --- | --- | --- | --- |
| DirectInput's force feedback on Xbox controllers | Windows' driver has vibration only in XInput | The motors are there in DirectInput too, as actuators on the X and Y axes | Older games have rumble only through DirectInput |
| `EnumEffects` | The effects of the device | No conditions (spring, damper, inertia, friction), and the direction of the others doesn't matter | Two motors can't push or resist |
| `SetActionMap` | Keeps the map for the user | The map lasts as long as the device object; `DIDSAM_FORCESAVE` gives `DI_SETTINGSNOTSAVED` | Nothing would show or change a kept one |

## Sound

| What | What the page says | What Mast does | Why |
| --- | --- | --- | --- |
| `midiInGetNumDevs` | The MIDI inputs | 0, until `MAST_MIDI` names a source of the Mac's or is `all` | A program shouldn't listen to instruments that nobody meant for it |
| `cdaudio` in MCI | Fails to open without a drive | Opens as a drive without a disc: `media present` is `false`, and playing fails with `MCIERR_HARDWARE` | Games ask for the disc or go on without music |
| `set tempo` of MCI's sequencer | Changes the tempo | Changes the speed of the whole song in proportion, also where the file changes the tempo | One factor keeps the song's own changes |
| DirectSound's effects | Media objects of dsdmo.dll, and a place in hardware if there is one | Always in software, in the audio bridge; `SetFX` answers `DSFXR_LOCSOFTWARE` | There is no hardware for them |

## System

| What | What the page says | What Mast does | Why |
| --- | --- | --- | --- |
| `SetNamedSecurityInfo` and `SetSecurityInfo` with a DACL whose header is all zeros | `pDacl` is a DACL, which `IsValidAcl` checks by its revision and size | It counts as an empty DACL | WiX's Burn passes one, with `UNPROTECTED_DACL_SECURITY_INFORMATION`, to have a file it caches inherit its folder's permissions, and installs on Windows (the Paradox Launcher's installer) |
| Assemblies side by side | A DLL is taken from `WinSxS` only if a manifest names its assembly | It is also taken, of the newest version, without a manifest: the Visual C++ runtimes of 2005 and 2008 before Mast's own, anything else once nothing else has the name. `FindActCtxSectionString` says the same | A game finds the C++ library that its redistributable installed |
| A bare copy of a Visual C++ runtime of 2005 or 2008 beside a program | It ends the program with "R6034": only an installed one, or one with its manifest beside it, runs | Mast installs the copy in the container's `WinSxS` and takes it from there | Games bring them so, and count on a setup that ran before |
| The `WNet` functions | Network connections | No network and no connections | The Mac mounts shares itself |
| `SetThreadAffinityMask` | It fails if the mask has a processor that isn't the process's | Such processors don't count, and it fails if no other is left | Wwise, the sound engine of many games, gives all 32 bits for any processor. When that fails it doesn't start, and a game ended for it |
| User-mode scheduling | `EnterUmsSchedulingMode` and its kin | `ERROR_NOT_SUPPORTED` | Windows 11 has the same answer |

---

← [Platform facts](platform-facts.md) · [Docs](../README.md#docs) · Next: [Clean-room rules](../CLEANROOM.md) →
