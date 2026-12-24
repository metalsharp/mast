# msctf.dll: the Text Services Framework, which isn't there. Programs then take what is typed from their messages.
dll msctf.dll 0x18EE00000

module small msctf
TF_CreateThreadMgr i32(ptr) stub 0x80004001 -
TF_GetThreadMgr i32(ptr) stub 1 -
TF_CreateInputProcessorProfiles i32(ptr) stub 0x80004001 -
TF_CreateDisplayAttributeMgr i32(ptr) stub 0x80004001 -
TF_CreateLangBarMgr i32(ptr) stub 0x80004001 -
TF_CreateLangBarItemMgr i32(ptr) stub 0x80004001 -
TF_CreateCategoryMgr i32(ptr) stub 0x80004001 -
TF_InvalidAssemblyListCacheIfExist i32() stub 0 -
