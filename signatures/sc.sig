# sc.exe, see runtime/src/tools.rt.
dll sc.exe 0x140000000

module tools https://learn.microsoft.com/en-us/windows-server/administration/windows-commands/sc-create
ScStart u32(ptr) partial
