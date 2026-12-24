# timeout.exe, see runtime/src/tools.rt.
dll timeout.exe 0x140000000

module tools https://learn.microsoft.com/en-us/windows-server/administration/windows-commands/timeout
TimeoutStart u32(ptr) partial
