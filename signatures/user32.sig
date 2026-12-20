# user32.dll: its functions of text so far, which programs without windows use too. Windows come at M4.
dll user32.dll 0x181C00000

module user winuser
CharUpperW ptr(ptr) implemented
CharLowerW ptr(ptr) implemented
CharNextW ptr(ptr) implemented
CharPrevW ptr(ptr,ptr) implemented
CharPrevExA ptr(u16,ptr,ptr,u32) partial
