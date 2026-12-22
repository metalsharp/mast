# msftedit.dll: version 4.1 of the rich edit control, the class RICHEDIT50W, see runtime/src/rich.rt.
dll msftedit.dll 0x18C400000

module rich richedit
MastRichEdit50Proc i64(handle,u32,u64,i64) implemented -
RichEditANSIWndProc = riched20.RichEditANSIWndProc
RichEdit10ANSIWndProc = riched20.RichEdit10ANSIWndProc
REExtendedRegisterClass = riched20.REExtendedRegisterClass
CreateTextServices = riched20.CreateTextServices
data IID_IRichEditOle 16
data IID_IRichEditOleCallback 16
