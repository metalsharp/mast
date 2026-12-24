<sub>[Mast](../README.md) / [Docs](../README.md#docs) / VoiceOver</sub>

# VoiceOver and other assistive apps

**VoiceOver can read Windows programs and use them.** There is nothing to turn on. It was tested by program, not yet with VoiceOver itself.

<a href="../assets/docs/voiceover-light.svg"><picture>
  <source media="(prefers-color-scheme: dark)" srcset="../assets/docs/voiceover-dark.svg">
  <img src="../assets/docs/voiceover-light.svg" width="100%" alt="How VoiceOver learns what is in a window. It asks in the Mac's own way, with nothing to turn on; the window's thread is asked in the program; the answer has names, roles, values, places and actions. Who answers, the first that knows: UI Automation of the program, an IAccessible, or Mast's own controls. Changes of the focus, values, selections and menus are told as they change.">
</picture></a>

## What it can read and do

● works in tests · ◐ written, not tested · – not there

| | Name, state, place | Value | Act |
| --- | :-: | :-: | :-: |
| Buttons, check boxes, radio buttons, group boxes | ● | ● | ● |
| Texts and the links in them | ● | ● | ● |
| Edit fields: text, selection, lines; a password only as a field | ● | ● | ● |
| Lists, list views, combo boxes, tabs, toolbars | ● | ● | ● |
| Tree views, with their levels and open branches | ● | ● | ● |
| Sliders, up-down controls | ● | ● | ● |
| Progress bars, status bars, column headers | ● | ● | – |
| Rich edit fields, split buttons, and the field of a date, a time, a hot key or an address: written, not tested | ◐ | ◐ | ◐ |
| Menu bars and menus, with the keys of an item | ● | ● | ● |
| What a program's own `IAccessible` or provider says | ● | ● | ● |
| Scroll bars, tooltips, animations, the days of a month's calendar | – | – | – |
| Windows that another process has inside of this one's, and windows embedded in an app | – | – | – |
| A program that draws all itself and says nothing, as most games | The window's title | – | – |

- **A game in full screen** is one element with the game's title.
- **It costs nothing** until an assistive app asks.

## Trying it by hand

1. Start a program with ordinary dialogs, such as Notepad++, and press ⌘F5. The window's title is spoken.
2. ⌃⌥→ goes through a dialog: each control has its name, role and value, and VoiceOver's frame is on it, on a scaled display too.
3. ⌃⌥Space presses a button and a check box, and the new state is spoken.
4. In an edit field, letters and what Shift and the arrows select are spoken.
5. The arrows go through a menu, a list and a tree, and each item is spoken.
6. A game in full screen is one element with its title, and doesn't stutter.
7. macOS asks for no permission at any time.

More: [Full Mast Specification, VoiceOver](specification.md#voiceover).

---

← [What a program may do](safety.md) · [Docs](../README.md#docs) · Next: [Graphics](graphics.md) →
