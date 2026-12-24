# tasklist.exe, see runtime/src/tools.rt.
dll tasklist.exe 0x140000000

module tools https://learn.microsoft.com/en-us/windows-server/administration/windows-commands/tasklist
TasklistStart u32(ptr) partial
