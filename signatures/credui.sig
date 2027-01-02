# credui.dll: the dialogs for names and passwords, which are answered with Cancel.
dll credui.dll 0x188A00000

module small wincred
CredUIPromptForCredentialsW u32(ptr,wstr,ptr,u32,ptr,u32,ptr,u32,ptr,u32) partial
CredUIPromptForWindowsCredentialsW u32(ptr,u32,ptr,ptr,u32,ptr,ptr,ptr,u32) partial

module small wincred
CredUIParseUserNameW u32(wstr,ptr,u32,ptr,u32) implemented

module small sspi
SspiPromptForCredentialsW u32(wstr,ptr,u32,wstr,ptr,ptr,ptr,u32) stub 1223 -
