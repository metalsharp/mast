-- Copyright 2026 MetalSharp
-- SPDX-License-Identifier: AGPL-3.0-only
-- LuaJIT's trace compiler at work: loops, tables, strings and closures, with answers that are known.
local t0 = os.clock()
local s = 0
for i = 1, 20000000 do s = s + (i % 7) * (i % 13) end
print("loop", s)
local t = {}
for i = 1, 200000 do t[i] = (i * 7919) % 100003 end
table.sort(t)
print("sort", t[1], t[100000], t[200000])
local parts = {}
for i = 1, 20000 do parts[#parts + 1] = tostring(i) end
local str = table.concat(parts, ",")
print("string", #str, select(2, str:gsub(",", ",")))
local function fib(n) if n < 2 then return n end return fib(n - 1) + fib(n - 2) end
print("fib", fib(30))
local co = coroutine.wrap(function() for i = 1, 100000 do coroutine.yield(i) end end)
local c = 0
for _ = 1, 100000 do c = c + co() end
print("coroutine", c)
local ffi = require("ffi")
if ffi.os == "Windows" then
  ffi.cdef("unsigned long GetCurrentProcessId(void);")
  print("ffi", ffi.C.GetCurrentProcessId() > 0)
else
  ffi.cdef("int getpid(void);")
  print("ffi", ffi.C.getpid() > 0)
end
print("time", string.format("%.2f", os.clock() - t0))
