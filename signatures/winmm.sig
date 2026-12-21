# winmm.dll: its timers. Sound comes with M5.
dll winmm.dll 0x183200000

module winmm timeapi
timeGetTime u32() implemented
timeGetSystemTime u32(ptr,u32) implemented
timeBeginPeriod u32(u32) implemented
timeEndPeriod u32(u32) implemented
timeGetDevCaps u32(ptr,u32) implemented
