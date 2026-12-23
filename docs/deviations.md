# Where Mast's windows differ from Microsoft's pages, and why

`signatures/deviations` lists the differences that the conformance tests check. These are the ones they don't reach.

| What | What the page says | What Mast does | Why |
| --- | --- | --- | --- |
| comctl32's window classes | A program loads comctl32 and calls `InitCommonControlsEx` | `CreateWindowEx` with one of its class names loads it | Programs use the classes without loading it, and work on Windows |
| Owner-drawn tabs without `TCS_FIXEDWIDTH` | All one size, from `TCM_SETITEMSIZE` | As wide as their label, image and padding, and as high as that message says | Notepad++ sets a width of 60 and draws tabs that grow with the file's name |
| `SetWindowPlacement` | Sets the show state and the places, in no order it names | Shows a hidden window in its normal state before it places it, and places it first for the other states | Notepad++ lays out its toolbar when the size comes, and a hidden one measures 0 high |
| `IFileDialogEvents` | Called while the user is in the dialog | Called once the panel is done, before `Show` returns; a program's button closes the panel for the time of its event | The dialog is the Mac's own panel |
| `SHBrowseForFolder` with a function | The function hears of each choice in the dialog, and can hold back OK | It hears of the choice once the panel is done, and its window is never shown | The dialog is the Mac's own panel |
| Folders of the shell | Views, menus and the shell's own folders, as the bin | Those of files, and a desktop with the drives and what is in the Desktop folder | There is no Explorer |
| Assemblies side by side | A DLL is taken from `WinSxS` only if a manifest names its assembly | It is also taken, of the newest version, without a manifest: the Visual C++ runtimes of 2005 and 2008 before Mast's own, anything else once nothing else has the name. `FindActCtxSectionString` says the same | A game finds the C++ library that its redistributable installed |
| `SetDeviceGammaRamp` | The display has the ramp until another is set | Only while the program is in front in full screen | The rest of the Mac keeps its colors |
| `FlashWindowEx` | The title bar and the taskbar's button flash | The Dock icon bounces, once or until the program is in front | The Mac's way to say it |
| The `WNet` functions | Network connections | No network and no connections | The Mac mounts shares itself |
| User-mode scheduling | `EnterUmsSchedulingMode` and its kin | `ERROR_NOT_SUPPORTED` | Windows 11 has the same answer |
| `RichEdit20A`, `RichEdit20W` and `RICHEDIT` | From `riched20.dll` and `riched32.dll` of different versions | One implementation, after the pages for version 4.1, but for the ends of paragraphs (CR LF in `RICHEDIT`) and ANSI text in `RICHEDIT` and `RichEdit20A` | Programs tell them apart by little else |
| Tables in rich edit controls | Cells with borders, each with paragraphs of its own | A row is one paragraph with its cells at tabs | Licences only need them to be read |
| `EM_SETUNDOLIMIT`, `EM_UNDO` with embedded objects | Objects come back too | Nothing is undone while the text has an object | A change doesn't keep references to objects |
| DirectInput's force feedback on Xbox controllers | Windows' driver has vibration only in XInput | The motors are there in DirectInput too, as actuators on the X and Y axes | Older games have rumble only through DirectInput |
| `EnumEffects` | The effects of the device | No conditions (spring, damper, inertia, friction), and the direction of the others doesn't matter | Two motors can't push or resist |
| `SetActionMap` | Keeps the map for the user | The map lasts as long as the device object; `DIDSAM_FORCESAVE` gives `DI_SETTINGSNOTSAVED` | Nothing would show or change a kept one |
| `midiInGetNumDevs` | The MIDI inputs | 0, until `MAST_MIDI` names a source of the Mac's or is `all` | A program shouldn't listen to instruments that nobody meant for it |
| `cdaudio` in MCI | Fails to open without a drive | Opens as a drive without a disc: `media present` is `false`, and playing fails with `MCIERR_HARDWARE` | Games ask for the disc or go on without music |
| `set tempo` of MCI's sequencer | Changes the tempo | Changes the speed of the whole song in proportion, also where the file changes the tempo | One factor keeps the song's own changes |
| DirectSound's effects | Media objects of dsdmo.dll, and a place in hardware if there is one | Always in software, in the audio bridge; `SetFX` answers `DSFXR_LOCSOFTWARE` | There is no hardware for them |
