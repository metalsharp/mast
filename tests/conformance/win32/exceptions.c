// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// Exceptions and unwinding.

#include "../test.h"

static u32 code, flags, count; static u64 first, second; static void *where;
static i32 look(EXCEPTION_POINTERS *e, i32 answer) { code = e->record->code; flags = e->record->flags; count = e->record->count; first = e->record->information[0]; second = e->record->information[1]; where = e->record->address; return answer; }
#define CATCH(it) ({ code = 0; __try { it; } __except (look((EXCEPTION_POINTERS *)_exception_info(), 1)) {} code; })

static volatile int zero;
static int order[20], steps;
static void step(int i) { if (steps < 20) order[steps++] = i; }
static __declspec(noinline) void deep(int n) { __try { step(n); if (n == 3) RaiseException(0xE0000001, 0, 0, 0); else deep(n + 1); } __finally { step(10 * n + (_abnormal_termination() != 0)); } }
static __declspec(noinline) int leaves_early(void) { __try { return 5; } __finally { step(_abnormal_termination()); } }
static __declspec(noinline) void collides(void) { __try { __try { RaiseException(1, 0, 0, 0); } __finally { step(1); RaiseException(2, 0, 0, 0); } } __except (look((EXCEPTION_POINTERS *)_exception_info(), _exception_code() == 2)) { step(2); } }
#ifdef __aarch64__
#define REPAIRED 4
#define READS_NOTHING(r) ({ register u64 x0 __asm__("x0") = 0; __asm__ volatile("ldr x0, [x0]" : "+r"(x0)); r = x0; })
#else
#define REPAIRED 3
#define READS_NOTHING(r) __asm__ volatile("xorl %%eax, %%eax\n movq (%%rax), %%rax" : "=a"(r))
#endif
static i32 repair(EXCEPTION_POINTERS *e) { RESULT(*e->context) = 1234; PLACE(*e->context) += REPAIRED; return -1; }
static i32 vector_one(EXCEPTION_POINTERS *e) { step(1); return 0; }
static i32 vector_two(EXCEPTION_POINTERS *e) { step(2); return e->record->code == 0xE0000002 ? -1 : 0; }

static void search(void) {
    SEE("windows/win32/debug/getexceptioncode");
    FOR(RaiseException); CASE("what a handler sees"); u64 list[2] = {11, 22}; IS("code", CATCH(RaiseException(0xE1234567, 0, 2, list)), 0xE1234567); IS("flags", flags, 0); IS("count", count, 2); IS("first", first, 11); IS("second", second, 22); CASE("EXCEPTION_NONCONTINUABLE"); CATCH(RaiseException(0xE0000000, 1, 0, 0)); IS("flags", flags, 1); CASE("bit 28 of the code is cleared"); IS("code", CATCH(RaiseException(0xF0000001, 0, 0, 0)), 0xE0000001);
    FOR(RtlRaiseException); SEE("windows/win32/api/winnt/ns-winnt-exception_record"); CASE("a read of address 16"); IS("code", CATCH(zero = *(volatile int *)16), STATUS_ACCESS_VIOLATION); IS("count", count, 2); IS("reads", first, 0); IS("address", second, 16); CASE("a write"); CATCH(*(volatile int *)24 = 1); IS("writes", first, 1); IS("address", second, 24); CASE("running data"); static u8 data[16] = {0xC3}; CATCH(((void (*)(void))data)()); IS("DEP", first, 8); IS("address", second, data);
#ifdef __aarch64__
    CASE("a division by zero, as compilers tell of it"); IS("code", CATCH(__asm__ volatile("brk #0xF004")), STATUS_INTEGER_DIVIDE_BY_ZERO); CASE("udf"); IS("code", CATCH(__asm__ volatile("udf #0")), STATUS_ILLEGAL_INSTRUCTION); CASE("brk #0xF000"); IS("code", CATCH(__asm__ volatile("brk #0xF000")), STATUS_BREAKPOINT);
    CASE("a real division by zero"); IS("code", CATCH(({ u64 c = 0x200; __asm__ volatile("msr fpcr, %0\n fmov d0, #1.0\n movi d1, #0\n fdiv d0, d0, d1\n msr fpcr, xzr" :: "r"(c) : "d0", "d1"); })), STATUS_FLOAT_DIVIDE_BY_ZERO); __asm__ volatile("msr fpcr, xzr\n msr fpsr, xzr");
#else
    CASE("a division by zero"); IS("code", CATCH(__asm__ volatile("xorl %%ecx, %%ecx\n movl $1, %%eax\n cltd\n idivl %%ecx" ::: "eax", "ecx", "edx")), STATUS_INTEGER_DIVIDE_BY_ZERO); CASE("ud2"); IS("code", CATCH(__asm__ volatile("ud2")), STATUS_ILLEGAL_INSTRUCTION); CASE("hlt"); IS("code", CATCH(__asm__ volatile("hlt")), STATUS_PRIVILEGED_INSTRUCTION); CASE("int3"); IS("code", CATCH(__asm__ volatile("int3")), STATUS_BREAKPOINT); CASE("an x87 division by zero"); IS("code", CATCH(({ u16 c = 0x340; __asm__ volatile("fnclex\n fldcw %0\n fld1\n fldz\n fdivrp\n fwait\n" :: "m"(c) : "memory"); })), STATUS_FLOAT_DIVIDE_BY_ZERO); __asm__ volatile("fninit"); CASE("an SSE division by zero"); IS("code", CATCH(({ u32 c = 0x1D80; __asm__ volatile("ldmxcsr %0\n divsd %%xmm1, %%xmm0" :: "m"(c), "Yz"(1.0) : "xmm1", "memory"); })), STATUS_FLOAT_DIVIDE_BY_ZERO); u32 usual = 0x1F80; __asm__ volatile("ldmxcsr %0" :: "m"(usual));
#endif

    FOR(__C_specific_handler); SEE("cpp/try-finally-statement"); CASE("finally blocks run from the inside out"); steps = 0; __try { deep(1); } __except (look((EXCEPTION_POINTERS *)_exception_info(), 1)) { step(99); } static const int wanted[] = {1, 2, 3, 31, 21, 11, 99}; IS("steps", steps, 7); IS("in order", same_bytes(order, wanted, sizeof wanted), 1);
    CASE("return from a try block"); steps = 0; IS("result", leaves_early(), 5); IS("finally ran", steps, 1); CASE("an exception in a finally block"); steps = 0; __try { collides(); } __except (1) { step(3); } IS("steps", steps, 2); IS("code", code, 2); SEE("cpp/try-except-statement"); CASE("EXCEPTION_CONTINUE_EXECUTION"); u64 r = 0; __try { READS_NOTHING(r); } __except (repair((EXCEPTION_POINTERS *)_exception_info())) {} IS("goes on with the changed context", r, 1234);
    CASE("EXCEPTION_CONTINUE_EXECUTION of a noncontinuable one"); u32 outer = 0; __try { __try { RaiseException(5, 1, 0, 0); } __except (_exception_code() == 5 ? -1 : 0) {} } __except (outer = _exception_code(), 1) {} IS("STATUS_NONCONTINUABLE_EXCEPTION", outer, 0xC0000025);

    FOR(AddVectoredExceptionHandler); CASE("first and last"); void *two = AddVectoredExceptionHandler(0, (void *)vector_two), *one = AddVectoredExceptionHandler(1, (void *)vector_one); steps = 0; CATCH(RaiseException(0xE0000002, 0, 0, 0)); IS("steps", steps, 2); IS("order", order[0] * 10 + order[1], 12); IS("no frame sees what a handler continues", code, 0); CASE("before frames"); steps = 0; CATCH(RaiseException(0xE0000003, 0, 0, 0)); IS("steps", steps, 2); IS("code", code, 0xE0000003); FOR(RemoveVectoredExceptionHandler); CASE("one"); IS("result", RemoveVectoredExceptionHandler(one) != 0, 1); IS("again", RemoveVectoredExceptionHandler(one), 0); RemoveVectoredExceptionHandler(two);
}

static __declspec(noinline) void *caller(void) { return __builtin_return_address(0); }
static void unwinding(void) {
    static CONTEXT c; u64 base = 0, frame = 0; void *data = 0; void *back[10]; static volatile int round; round = 0;
    FOR(RtlCaptureContext); CASE("rip is where the call returns"); RtlCaptureContext(&c); IS("in this function", PLACE(c) - (u64)unwinding < 4096, 1); TRUE_("rsp", STACK(c) - (u64)&base + 8192 < 16384);
    FOR(RtlPcToFileHeader); CASE("the program's code"); void *image; IS("result", RtlPcToFileHeader((void *)unwinding, &image), GetModuleHandleA(0)); CASE("no module"); IS("result", RtlPcToFileHeader((void *)16, &image), 0);
    FOR(RtlLookupFunctionEntry); CASE("a function with a frame"); u32 *e = RtlLookupFunctionEntry(PLACE(c), &base, 0); TRUE_("result", e); IS("base", base, GetModuleHandleA(0)); IS("holds the address", e && PLACE(c) - base >= e[0] && PLACE(c) - base < e[1], 1); FOR(RtlVirtualUnwind); CASE("one frame"); u64 rsp = STACK(c); RtlVirtualUnwind(0, base, PLACE(c), e, &c, &data, &frame, 0); TRUE_("the caller is above", STACK(c) > rsp); TRUE_("and in the program", RtlPcToFileHeader((void *)PLACE(c), &image));
    FOR(RtlCaptureStackBackTrace); CASE("this thread"); count = (u16)RtlCaptureStackBackTrace(0, 10, back, 0); TRUE_("frames", count >= 2); IS("the first is here", (u64)back[0] - (u64)unwinding < 4096, 1); FOR(RtlRestoreContext); CASE("goes back to the capture"); RtlCaptureContext(&c); round++; if (round < 3) RtlRestoreContext(&c, 0); IS("rounds", round, 3); (void)caller;
}

static i32 last_filter(EXCEPTION_POINTERS *e) { return 1; }
void test(void) {
    search(); unwinding();
    FOR(SetUnhandledExceptionFilter); CASE("gives the one before"); SetUnhandledExceptionFilter((void *)last_filter); IS("result", SetUnhandledExceptionFilter(0), last_filter);
    FOR(SetErrorMode); CASE("gives the mode before"); SetErrorMode(1); IS("result", SetErrorMode(0x8001), 1); FOR(GetErrorMode); CASE("after it"); IS("result", GetErrorMode(), 0x8001); SetErrorMode(0);
}
