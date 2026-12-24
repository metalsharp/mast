# ddraw.dll: DirectDraw and Direct3D up to 7, which no engine of Mast's has. A program that can draw another way does.
dll ddraw.dll 0x18FC00000

module small ddraw
# DDERR_NODIRECTDRAWHW.
DirectDrawCreate i32(ptr,ptr,ptr) stub 0x88760230 -
DirectDrawCreateEx i32(ptr,ptr,ptr,ptr) stub 0x88760230 -
DirectDrawCreateClipper i32(u32,ptr,ptr) stub 0x88760230 -
DirectDrawEnumerateW i32(ptr,ptr) stub 0 -
DirectDrawEnumerateA i32(ptr,ptr) stub 0 -
DirectDrawEnumerateExW i32(ptr,ptr,u32) stub 0 -
DirectDrawEnumerateExA i32(ptr,ptr,u32) stub 0 -
