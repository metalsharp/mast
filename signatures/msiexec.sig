# msiexec.exe, the installer as a program, see runtime/src/msi_main.rt. Its image has one function, where it starts.
dll msiexec.exe 0x140000000

module msi_main https://learn.microsoft.com/en-us/windows-server/administration/windows-commands/msiexec
MsiExecStart u32(ptr) implemented
