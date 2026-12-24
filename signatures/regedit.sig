# regedit.exe, see runtime/src/regtools.rt.
dll regedit.exe 0x140000000

module regtools https://learn.microsoft.com/en-us/windows-server/administration/windows-commands/regedit
RegeditStart u32(ptr) partial
