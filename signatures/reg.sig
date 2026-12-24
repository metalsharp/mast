# reg.exe, see runtime/src/regtools.rt.
dll reg.exe 0x140000000

module regtools https://learn.microsoft.com/en-us/windows-server/administration/windows-commands/reg
RegStart u32(ptr) partial
