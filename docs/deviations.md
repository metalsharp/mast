# Where Mast's windows differ from Microsoft's pages, and why

`signatures/deviations` lists the differences that the conformance tests check. These are the ones they don't reach.

| What | What the page says | What Mast does | Why |
| --- | --- | --- | --- |
| comctl32's window classes | A program loads comctl32 and calls `InitCommonControlsEx` | `CreateWindowEx` with one of its class names loads it | Programs use the classes without loading it, and work on Windows |
| Owner-drawn tabs without `TCS_FIXEDWIDTH` | All one size, from `TCM_SETITEMSIZE` | As wide as their label, image and padding, and as high as that message says | Notepad++ sets a width of 60 and draws tabs that grow with the file's name |
| `SetWindowPlacement` | Sets the show state and the places, in no order it names | Shows a hidden window in its normal state before it places it, and places it first for the other states | Notepad++ lays out its toolbar when the size comes, and a hidden one measures 0 high |
| `IFileDialogCustomize` | Controls in the dialog | The controls and their values are kept and answered, and not shown | The dialog is the Mac's own panel |
| `FindFirstChangeNotification` | The handle is signalled when the folder changes | The folder is checked, and the handle is never signalled | Not done yet; `ReadDirectoryChangesW` says it isn't supported, as for a file system without it |
| `SHGetDesktopFolder` | The desktop's `IShellFolder` | `E_NOTIMPL` | The shell's namespace isn't there |
| The `WNet` functions | Network connections | No network and no connections | The Mac mounts shares itself |
| User-mode scheduling | `EnterUmsSchedulingMode` and its kin | `ERROR_NOT_SUPPORTED` | Windows 11 has the same answer |
| `RichEdit20A`, `RichEdit20W` and `RICHEDIT` | From `riched20.dll` and `riched32.dll` of different versions | One implementation, after the pages for version 4.1, but for the ends of paragraphs (CR LF in `RICHEDIT`) and ANSI text in `RICHEDIT` and `RichEdit20A` | Programs tell them apart by little else |
| Tables in rich edit controls | Cells with borders, each with paragraphs of its own | A row is one paragraph with its cells at tabs | Licences only need them to be read |
| `EM_SETUNDOLIMIT`, `EM_UNDO` with embedded objects | Objects come back too | Nothing is undone while the text has an object | A change doesn't keep references to objects |
