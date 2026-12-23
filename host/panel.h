// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// host/panel.m's functions, for host/ui.m.

#include <stdint.h>

// Texts are UTF-16 with a count of units, unless they are said to be C strings, which are UTF-8. runtime/src/panel.rt has the same.
typedef struct { uint64_t text, count; } PanelText;
// A kind of files: its name, and its extensions separated by ';' in a C string, or 0 for any.
typedef struct { PanelText name; uint64_t extensions; } PanelType;
// A control of the program's: what it is; whether it can be used and is shown; its label; an edit box's text; whether a check box is
// on, or the item that is chosen, from 0 on, or -1; its items; room for an edit box's new text, in units, and its count.
enum { CONTROL_DROPDOWN = 1, CONTROL_MENU, CONTROL_BUTTON, CONTROL_COMBO, CONTROL_RADIO, CONTROL_CHECK, CONTROL_EDIT, CONTROL_SEPARATOR, CONTROL_TEXT, CONTROL_GROUP };
typedef struct { uint64_t kind, enabled, shown; PanelText label, text; int64_t value; uint64_t items, item_count, room_at, room, count; } PanelControl;
// What UI_PANEL gets: 0 to open, 1 to save, 2 for a folder; the title; the folder to start in and the file's name, C strings; whether
// several can be chosen; where the chosen paths go (C strings, then an empty one) and its room; the answer: 1 chosen, 2 a button of the
// program's was pressed, 0 neither; the kinds of files and which is chosen, from 1 on; the labels of the panel's button and of the
// name's field; the program's controls, and the number of the one that was pressed.
typedef struct {
    uint64_t kind; PanelText title; uint64_t folder, name, many, to, room, answer, types, type_count, chosen;
    PanelText accept, name_label; uint64_t controls, control_count, pressed;
} Panel;

// Shows it and waits, with the runtime's lock let go; the answer.
uint64_t mast_panel_show(Panel *panel);
// For tests, MAST_PANEL_ANSWER has the paths chosen, separated by ';', or is empty for Cancel; with '|' between them, an answer for
// each panel in turn, and Cancel after the last. An answer may begin with steps in brackets: [type=2] chooses a kind of files,
// [3=text] sets the program's control 3, counted from 0, and [press=3] presses it. MAST_PANEL_LOG gets a line of what each panel asked,
// and MAST_PANEL_PICTURES, a folder, a picture of what each adds to the Mac's panel. Whether it is so.
int mast_panel_scripted(Panel *panel);
