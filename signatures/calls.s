// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// calls.s: what a program runs in front of the setters of a Direct3D 11 context, see host/calls.c. Each compares the arguments with what
// the context has, in Mast's record of it, and returns if nothing would change. Else it runs into the method's stub at its end, with all
// registers and the stack as they came. tools/signatures.py makes build/calls.h of it, and host/calls.c puts the record's address where
// 0x5AA55AA55AA55AA5 is. The draws at the end write themselves down instead of going to the engine, and the method's number is where
// 0xC35AC35A is.
//
// They are leaves without unwind data: only rax, r10, r11, xmm4 and xmm5 change, and the stack doesn't.

.intel_syntax noprefix
.text

// The record: cells of 8 bytes. host/calls.c has the same numbers. A pointer that isn't certain to be there has bit 0 set, and so no
// argument is equal to it.
.set CONTEXT, 0             // the context that all this is of, or 0 while nothing is known
.set HITS, 4                // how many calls each kind saved
.set RING, 1                // the address of the list of draws, see DRAW
.set TOPOLOGY, 40
.set LAYOUT, 41
.set RASTER, 42
.set BLEND, 43
.set FACTOR, 44
.set MASK, 48
.set DEPTH, 49
.set REF, 50
.set INDEX, 51
.set FORMAT, 52
.set FIRST, 53
.set SHADERS, 54
.set VERTEX, 64
.set STRIDES, 96
.set OFFSETS, 128
.set VIEWPORTS, 160         // how many, and their numbers behind
.set SCISSORS, 257
.set BUFFERS, 336           // 16 cells for each kind of shader
.set SAMPLERS, 432          // 16
.set VIEWS, 528             // 128
.set AWAKE, 1296            // for each kind, whether its places are kept: 0 for one whose calls hardly ever repeat

.macro BEGIN name, kind
.globl \name
\name:
    movabs r10, 0x5AA55AA55AA55AA5
    cmp dword ptr [r10 + 8 * (AWAKE + \kind)], 0
    je 9f
.endm
// Whether the record is of this context, once all else was compared: another thread may give it to a context of its own at any time, and
// writes there only when it is no longer this one's. Only the thread that has a context gives the record to it.
.macro ITS_OWN
    cmp [r10 + 8 * CONTEXT], rcx
    jne 9f
.endm
// `kind` is the method's among the counts.
.macro END kind
    ITS_OWN
    add dword ptr [r10 + 8 * (HITS + \kind)], 1
    ret
9:
.endm

// (context, start, count, pointers): some of `most` places from `first`.
.macro PLACES name, kind, first, most
BEGIN \name, \kind
    cmp edx, \most
    jae 9f
    lea r11d, [r8 - 1]
    cmp r11d, \most
    jae 9f
    lea eax, [rdx + r8]
    cmp eax, \most
    ja 9f
    test r9, r9
    jz 9f
    // The last place first.
    lea eax, [rdx + r11]
    lea r10, [r10 + 8 * rax]
1:  mov rax, [r9 + 8 * r11]
    cmp rax, [r10 + 8 * \first]
    jne 9f
    sub r10, 8
    sub r11d, 1
    jnc 1b
    movabs r10, 0x5AA55AA55AA55AA5
END \kind
.endm

// (context, object)
.macro ONE name, kind, at
BEGIN \name, \kind
    cmp [r10 + 8 * \at], rdx
    jne 9f
END \kind
.endm

// (context, shader, instances, their count)
.macro SHADER name, kind, stage
BEGIN \name, \kind
    cmp [r10 + 8 * (SHADERS + \stage)], rdx
    jne 9f
    test r9d, r9d
    jnz 9f
END \kind
.endm

// (context, count, structures of `each` numbers of 4 bytes)
.macro SHAPES name, kind, first, each
BEGIN \name, \kind
    lea eax, [rdx - 1]
    cmp eax, 16
    jae 9f
    cmp [r10 + 8 * \first], edx
    jne 9f
    test r8, r8
    jz 9f
    lea r11d, [rdx * 2]
.if \each == 6
    add r11d, edx
.endif
    add r11d, r11d
1:  mov eax, [r8 + 4 * r11 - 4]
    cmp [r10 + 8 * r11 + 8 * \first], eax
    jne 9f
    sub r11d, 1
    jnz 1b
END \kind
.endm

PLACES VSSetConstantBuffers, 0, BUFFERS, 14
PLACES PSSetConstantBuffers, 1, (BUFFERS + 16), 14
PLACES GSSetConstantBuffers, 2, (BUFFERS + 32), 14
PLACES HSSetConstantBuffers, 3, (BUFFERS + 48), 14
PLACES DSSetConstantBuffers, 4, (BUFFERS + 64), 14
PLACES CSSetConstantBuffers, 5, (BUFFERS + 80), 14
PLACES VSSetSamplers, 6, SAMPLERS, 16
PLACES PSSetSamplers, 7, (SAMPLERS + 16), 16
PLACES GSSetSamplers, 8, (SAMPLERS + 32), 16
PLACES HSSetSamplers, 9, (SAMPLERS + 48), 16
PLACES DSSetSamplers, 10, (SAMPLERS + 64), 16
PLACES CSSetSamplers, 11, (SAMPLERS + 80), 16
PLACES VSSetShaderResources, 12, VIEWS, 128
PLACES PSSetShaderResources, 13, (VIEWS + 128), 128
PLACES GSSetShaderResources, 14, (VIEWS + 256), 128
PLACES HSSetShaderResources, 15, (VIEWS + 384), 128
PLACES DSSetShaderResources, 16, (VIEWS + 512), 128
PLACES CSSetShaderResources, 17, (VIEWS + 640), 128
SHADER VSSetShader, 18, 0
SHADER PSSetShader, 19, 1
SHADER GSSetShader, 20, 2
SHADER HSSetShader, 21, 3
SHADER DSSetShader, 22, 4
SHADER CSSetShader, 23, 5
ONE IASetInputLayout, 24, LAYOUT
ONE RSSetState, 25, RASTER

// (context, topology), a number
BEGIN IASetPrimitiveTopology, 26
    mov eax, edx
    cmp [r10 + 8 * TOPOLOGY], rax
    jne 9f
END 26

// (context, state, reference value)
BEGIN OMSetDepthStencilState, 27
    cmp [r10 + 8 * DEPTH], rdx
    jne 9f
    cmp [r10 + 8 * REF], r8d
    jne 9f
END 27

// (context, buffer, format, offset)
BEGIN IASetIndexBuffer, 28
    cmp [r10 + 8 * INDEX], rdx
    jne 9f
    cmp [r10 + 8 * FORMAT], r8d
    jne 9f
    cmp [r10 + 8 * FIRST], r9d
    jne 9f
END 28

// (context, state, four factors or null for ones, mask)
BEGIN OMSetBlendState, 29
    cmp [r10 + 8 * BLEND], rdx
    jne 9f
    cmp [r10 + 8 * MASK], r9d
    jne 9f
    test r8, r8
    jz 2f
.irp n, 0, 1, 2, 3
    mov eax, [r8 + 4 * \n]
    cmp [r10 + 8 * (FACTOR + \n)], eax
    jne 9f
.endr
    jmp 3f
2:  mov eax, 0x3F800000
.irp n, 0, 1, 2, 3
    cmp [r10 + 8 * (FACTOR + \n)], eax
    jne 9f
.endr
3:
END 29

SHAPES RSSetViewports, 30, VIEWPORTS, 6
SHAPES RSSetScissorRects, 31, SCISSORS, 4

// (context, start, count, buffers, strides, offsets)
BEGIN IASetVertexBuffers, 32
    cmp edx, 32
    jae 9f
    lea r11d, [r8 - 1]
    cmp r11d, 32
    jae 9f
    lea eax, [rdx + r8]
    cmp eax, 32
    ja 9f
    test r9, r9
    jz 9f
    mov eax, edx
    lea r10, [r10 + 8 * rax]
    // The strides' and the offsets' addresses take turns in r9.
    movq xmm4, r9
1:  mov rax, [r9 + 8 * r11]
    cmp rax, [r10 + 8 * r11 + 8 * VERTEX]
    jne 8f
    sub r11d, 1
    jnc 1b
.irp list, STRIDES, OFFSETS
.ifc \list, STRIDES
    mov r9, [rsp + 0x28]
.else
    mov r9, [rsp + 0x30]
.endif
    test r9, r9
    jz 8f
    lea r11d, [r8 - 1]
2:  mov eax, [r9 + 4 * r11]
    cmp eax, [r10 + 8 * r11 + 8 * \list]
    jne 8f
    sub r11d, 1
    jnc 2b
.endr
    movq r9, xmm4
    movabs r10, 0x5AA55AA55AA55AA5
    ITS_OWN
    add dword ptr [r10 + 8 * (HITS + 32)], 1
    ret
8:  movq r9, xmm4
9:

// (context, numbers): a line of the list, if there is room. The list has its context, how many lines were ever written, how many of these the
// engine has had, each on 8 bytes, and from 64 on 64 lines of 32 bytes: the method's number and what it was given. The count goes up last, so
// that who reads the list on another thread sees whole lines.
.macro DRAW name, count
.globl \name
\name:
    movabs r10, 0x5AA55AA55AA55AA5
    mov r10, [r10 + 8 * RING]
    cmp [r10], rcx
    jne 9f
    mov r11d, [r10 + 8]
    mov eax, r11d
    sub eax, [r10 + 16]
    cmp eax, 64
    jae 9f
    and r11d, 63
    shl r11d, 5
    mov dword ptr [r10 + r11 + 64], 0xC35AC35A
    mov [r10 + r11 + 68], edx
    mov [r10 + r11 + 72], r8d
.if \count > 2
    mov [r10 + r11 + 76], r9d
.endif
.if \count > 3
    mov eax, [rsp + 0x28]
    mov [r10 + r11 + 80], eax
.endif
.if \count > 4
    mov eax, [rsp + 0x30]
    mov [r10 + r11 + 84], eax
.endif
    add dword ptr [r10 + 8], 1
    ret
9:
.endm
DRAW Draw, 2
DRAW DrawIndexed, 3
DRAW DrawInstanced, 4
DRAW DrawIndexedInstanced, 5
DRAW Dispatch, 3
