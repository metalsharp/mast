# schtasks.exe, see runtime/src/programs.rt.
dll schtasks.exe 0x140000000

module programs https://learn.microsoft.com/en-us/windows-server/administration/windows-commands/schtasks
SchtasksStart u32(ptr) partial
