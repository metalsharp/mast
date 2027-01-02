# gamingtcui.dll: Xbox's own windows over a game, for picking players and showing a profile. There are none: E_NOTIMPL, and none
# that a game would have to wait for. Forza Horizon 5 names them and doesn't load without.
dll gamingtcui.dll 0x197800000

module everyday gamingtcui
ProcessPendingGameUI i32(bool) implemented
ShowPlayerPickerUI i32(ptr,ptr,u64,ptr,u64,u64,u64,ptr,ptr) stub 0x80004001 -
ShowProfileCardUI i32(ptr,ptr,ptr) stub 0x80004001 -
