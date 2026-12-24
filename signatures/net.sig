# net.exe, see runtime/src/tools.rt.
dll net.exe 0x140000000

module tools https://learn.microsoft.com/en-us/windows-server/administration/windows-commands/net-commands-on-windows
NetStart u32(ptr) partial
