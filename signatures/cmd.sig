# cmd.exe, the command interpreter. Its image has one function, where it starts; the runtime is the interpreter.
dll cmd.exe 0x140000000

module cmd https://learn.microsoft.com/en-us/windows-server/administration/windows-commands/cmd
CmdStart u32(ptr) implemented
