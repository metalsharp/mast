<sub>[Mast](../README.md) / [Docs](../README.md#docs) / The translator</sub>

# The translator

**Windows programs are x86 code, and your Mac is arm64.** Mast turns one into the other, in small blocks, as the program runs. It doesn't use Rosetta.

<a href="../assets/docs/translator-block-light.svg"><picture>
  <source media="(prefers-color-scheme: dark)" srcset="../assets/docs/translator-block-dark.svg">
  <img src="../assets/docs/translator-block-light.svg" width="100%" alt="What happens to a block of x86 code. Look up the address in the table of blocks, decode to the jump that ends the block, emit a template for each instruction, chain it to the blocks around it, and run it with x86's registers in arm64's. Then look up again for the next jump whose target isn't chained yet. When something is in the way: an instruction without a template goes to the interpreter; a page that isn't allowed fails the check before the access, and the interpreter raises the fault; blocks of a page that was written are forgotten and made again; and each block looks at a flag where a thread can be stopped safely.">
</picture></a>

## In short

1. **A block at a time.** Mast translates up to the next jump, runs that, and goes on.
2. **Only once.** Blocks are linked to each other, so code that runs again isn't translated again.
3. **Kept for next time.** What a program ran is saved, at most 1 GB for all programs. Later starts take it from there.
4. **Nothing left out.** An instruction without a translation is run by an interpreter, which knows them all.

## What it knows

| | |
| --- | --- |
| SSE to SSE4.2, AVX, AVX2, FMA, AES, SHA | ● |
| x87, the arithmetic of old games, exact to the last bit | ● |
| Programs that write code while they run, such as browsers | ● |
| AVX-512 | – |

## Is it right?

Part of it is proved: for the arithmetic between registers there is a mathematical proof that both processors end with the same result. The
rest is tested against a model of the x86 processor, with over two million random runs.

<a href="../assets/docs/proof-theorem-light.svg"><picture>
  <source media="(prefers-color-scheme: dark)" srcset="../assets/docs/proof-theorem-dark.svg">
  <img src="../assets/docs/proof-theorem-light.svg" width="100%" alt="What the theorem says. Given an x86 state and an arm64 state that are related, with the same registers and flags in their homes: running the instructions by the x86 model, and running their templates by the arm64 model, ends in states that are related again. Proved for add, or, and, sub, xor, cmp, mov, test and xchg between registers, neg and not, in 32 and 64 bits, and any straight run of them; all 4,672 forms that the translator writes are decoded and compared. Tested only: memory and its checks, constants, 8 and 16 bits, adc, sbb, inc, dec, shifts, multiplication, SSE, x87, jumps, chaining and the cache.">
</picture></a>

## Is it fast?

Most code runs at nearly the speed of native code: see [Speed](speed.md).

More, in the Full Mast Specification: [The translator](specification.md#5-the-translator) and [Proof and tests](specification.md#19-proof-and-tests).

---

← [Kinds of programs](programs.md) · [Docs](../README.md#docs) · Next: [Speed](speed.md) →
