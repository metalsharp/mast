# shcore.dll: the scale of monitors, and what shlwapi and shell32 have of it too.
dll shcore.dll 0x186A00000

module small shellscalingapi
GetDpiForMonitor i32(handle,u32,ptr,ptr) implemented
GetScaleFactorForMonitor i32(handle,ptr) implemented
GetScaleFactorForDevice u32(u32) implemented
GetDpiForShellUIComponent u32(u32) implemented
SetProcessDpiAwareness i32(u32) implemented
GetProcessDpiAwareness i32(handle,ptr) partial
RegisterScaleChangeEvent i32(handle,ptr) implemented
UnregisterScaleChangeEvent i32(u64) implemented
CommandLineToArgvW = shell32.CommandLineToArgvW
GetCurrentProcessExplicitAppUserModelID = shell32.GetCurrentProcessExplicitAppUserModelID
IsOS = shlwapi.IsOS
SHCreateMemStream = shlwapi.SHCreateMemStream
SHCreateStreamOnFileA = shlwapi.SHCreateStreamOnFileA
SHCreateStreamOnFileEx = shlwapi.SHCreateStreamOnFileEx
SHCreateStreamOnFileW = shlwapi.SHCreateStreamOnFileW
SHDeleteKeyW = shlwapi.SHDeleteKeyW
SHDeleteValueW = shlwapi.SHDeleteValueW
SHGetValueA = shlwapi.SHGetValueA
SHGetValueW = shlwapi.SHGetValueW
SHRegGetValueW = shlwapi.SHRegGetValueW
SHSetValueW = shlwapi.SHSetValueW
SHStrDupA = shlwapi.SHStrDupA
SHStrDupW = shlwapi.SHStrDupW
SetCurrentProcessExplicitAppUserModelID = shell32.SetCurrentProcessExplicitAppUserModelID
