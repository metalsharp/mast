<sub>[Mast](../README.md) / [Docs](../README.md#docs) / Windows and the desktop</sub>

# Windows and the desktop

**A Windows program looks like a Mac app.** Each of its windows is a Mac window, and it uses the Mac's dialogs, clipboard, menu bar and Dock.

<a href="../assets/docs/window-light.svg"><picture>
  <source media="(prefers-color-scheme: dark)" srcset="../assets/docs/window-dark.svg">
  <img src="../assets/docs/window-light.svg" width="100%" alt="How a window works, in four parts. Input: an AppKit event on the process's main thread becomes a message, such as WM_KEYDOWN, in Windows' order, in the queue of the thread that made the window. Program: on a thread of its own GetMessage takes the next message, the window procedure is x86 code of the program, and DefWindowProc and the controls are Mast's. Picture: GDI draws lines, text and bitmaps to a surface in memory, which an NSWindow shows, one for each top-level window, with children drawn inside it. Mac: panels, the clipboard and dragging both ways, notification icons in the menu bar, and the program's icon and name in the Dock.">
</picture></a>

## What becomes what

| On Windows | On the Mac |
| --- | --- |
| Open, save, folder, color and font dialogs | The Mac's own panels |
| The taskbar's button | The Dock icon. It bounces when the program wants you, and shows progress |
| Icons beside the clock | Icons in the menu bar |
| Balloons | Notifications |
| Copy, paste, drag and drop | The same, both ways |
| Printing | The Mac's printers and print panel |
| Control+C and its kin | [⌘C and the Mac's other shortcuts](launching.md#mac-shortcuts) |
| Programs in the Start menu | [Apps in `~/Applications/Mast`](launching.md) |

## Full screen

- A game that covers the screen gets a full-screen space of its own.
- A game may choose another resolution. The picture is scaled, and your display keeps its mode.
- With several displays, the pointer stays in the game.

## Language and keyboard

Programs use your Mac's region, language and keyboard layout. On other layouts than the US one, the right Option key is AltGr.

## Not there yet

- Dark mode for programs.
- Text in printed pages can't be searched, as each page is a picture. No real printer was tried.
- Programs without Unicode show only Western letters.

More: [Full Mast Specification, Windows and the desktop](specification.md#11-windows-and-the-desktop), and [where Mast differs from Windows](deviations.md).

---

← [Sound, video and controllers](sound-and-controllers.md) · [Docs](../README.md#docs) · Next: [Installers and launchers](installers.md) →
