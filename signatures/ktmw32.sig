# ktmw32.dll: transactions, partial: what is done with one is done at once.
dll ktmw32.dll 0x187400000

module small ktmw32
CreateTransaction handle(ptr,ptr,u32,u32,u32,u32,wstr) partial
CommitTransaction bool(handle) partial
RollbackTransaction bool(handle) stub 0 50
