# netsh.exe, see runtime/src/tools.rt.
dll netsh.exe 0x140000000

module tools https://learn.microsoft.com/en-us/windows-server/administration/windows-commands/netsh
NetshStart u32(ptr) partial
