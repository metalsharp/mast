# coremessaging.dll: the function that gives a thread a dispatcher queue of the Windows Runtime's. The queue is in runtime/src/winqueue.rt.
dll coremessaging.dll 0x190E00000

module winqueue
# The first argument is a structure of 12 bytes, which 32-bit code passes as three.
CreateDispatcherQueueController i32(ptr,ptr,ptr,ptr) partial https://learn.microsoft.com/en-us/windows/win32/api/dispatcherqueue/nf-dispatcherqueue-createdispatcherqueuecontroller
