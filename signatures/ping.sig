# ping.exe, see runtime/src/tools.rt.
dll ping.exe 0x140000000

module tools https://learn.microsoft.com/en-us/windows-server/administration/windows-commands/ping
PingStart u32(ptr) partial
