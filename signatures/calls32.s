// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// calls32.s: calls.s for 32-bit programs, whose arguments are all on the stack, above the return address. The record has cells of 4 bytes
// and is on a multiple of 64 KB: host/calls.c puts the upper half of its address where 0x5AA5 is. Only eax, ecx and edx change.

.intel_syntax noprefix
.text

.set RECORD, 0x5AA50000
.set CONTEXT, 0
.set HITS, 4
.set RING, 1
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
.set VIEWPORTS, 160
.set SCISSORS, 257
.set BUFFERS, 336
.set SAMPLERS, 432
.set VIEWS, 528
.set AWAKE, 1296

.macro BEGIN name, kind
.globl \name
\name:
    cmp dword ptr ds:[RECORD + 4 * (AWAKE + \kind)], 0
    je 9f
.endm
// At the end, as in calls.s.
.macro ITS_OWN
    mov eax, [esp + 4]
    cmp ds:[RECORD + 4 * CONTEXT], eax
    jne 9f
.endm
.macro END kind, bytes
    ITS_OWN
    add dword ptr ds:[RECORD + 4 * (HITS + \kind)], 1
    ret \bytes
9:
.endm
// The argument `at` is what the record has in `cell`.
.macro SAME at, cell
    mov eax, [esp + 4 * \at]
    cmp ds:[RECORD + 4 * (\cell)], eax
    jne 9f
.endm
// `list`, the argument `at`, has the record's from `cell` + start on. The count is the third argument. esi was pushed.
.macro LIST at, cell
    mov ecx, [esp + 4 * \at + 4]
    test ecx, ecx
    jz 8f
    mov esi, [esp + 16]
    mov edx, [esp + 12]
    lea edx, [edx * 4 + RECORD + 4 * (\cell)]
1:  mov eax, [ecx + 4 * esi - 4]
    cmp [edx + 4 * esi - 4], eax
    jne 8f
    sub esi, 1
    jnz 1b
.endm
.macro BOUNDS most
    mov edx, [esp + 8]
    cmp edx, \most
    jae 9f
    mov ecx, [esp + 12]
    lea eax, [ecx - 1]
    cmp eax, \most
    jae 9f
    add ecx, edx
    cmp ecx, \most
    ja 9f
    push esi
.endm

.macro PLACES name, kind, first, most
BEGIN \name, \kind
    BOUNDS \most
    LIST 4, \first
    pop esi
    ITS_OWN
    add dword ptr ds:[RECORD + 4 * (HITS + \kind)], 1
    ret 16
8:  pop esi
9:
.endm

.macro ONE name, kind, at
BEGIN \name, \kind
    SAME 2, \at
END \kind, 8
.endm

.macro SHADER name, kind, stage
BEGIN \name, \kind
    SAME 2, (SHADERS + \stage)
    cmp dword ptr [esp + 16], 0
    jne 9f
END \kind, 16
.endm

.macro SHAPES name, kind, first, each
BEGIN \name, \kind
    mov edx, [esp + 8]
    lea eax, [edx - 1]
    cmp eax, 16
    jae 9f
    cmp ds:[RECORD + 4 * \first], edx
    jne 9f
    mov ecx, [esp + 12]
    test ecx, ecx
    jz 9f
.if \each == 6
    lea edx, [edx + 2 * edx]
    add edx, edx
.else
    shl edx, 2
.endif
1:  mov eax, [ecx + 4 * edx - 4]
    cmp [4 * edx + RECORD + 4 * \first], eax
    jne 9f
    sub edx, 1
    jnz 1b
END \kind, 12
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
ONE IASetPrimitiveTopology, 26, TOPOLOGY

BEGIN OMSetDepthStencilState, 27
    SAME 2, DEPTH
    SAME 3, REF
END 27, 12

BEGIN IASetIndexBuffer, 28
    SAME 2, INDEX
    SAME 3, FORMAT
    SAME 4, FIRST
END 28, 16

BEGIN OMSetBlendState, 29
    SAME 2, BLEND
    SAME 4, MASK
    mov ecx, [esp + 12]
    test ecx, ecx
    jz 2f
.irp n, 0, 1, 2, 3
    mov eax, [ecx + 4 * \n]
    cmp ds:[RECORD + 4 * (FACTOR + \n)], eax
    jne 9f
.endr
    jmp 3f
2:  mov eax, 0x3F800000
.irp n, 0, 1, 2, 3
    cmp ds:[RECORD + 4 * (FACTOR + \n)], eax
    jne 9f
.endr
3:
END 29, 16

SHAPES RSSetViewports, 30, VIEWPORTS, 6
SHAPES RSSetScissorRects, 31, SCISSORS, 4

BEGIN IASetVertexBuffers, 32
    BOUNDS 32
    LIST 4, VERTEX
    LIST 5, STRIDES
    LIST 6, OFFSETS
    pop esi
    ITS_OWN
    add dword ptr ds:[RECORD + 4 * (HITS + 32)], 1
    ret 24
8:  pop esi
9:

// The same list as in calls.s.
.macro DRAW name, count
.globl \name
\name:
    mov edx, ds:[RECORD + 4 * RING]
    mov eax, [esp + 4]
    cmp [edx], eax
    jne 9f
    mov ecx, [edx + 8]
    mov eax, ecx
    sub eax, [edx + 16]
    cmp eax, 64
    jae 9f
    and ecx, 63
    shl ecx, 5
    add ecx, edx
    mov dword ptr [ecx + 64], 0xC35AC35A
    mov eax, [esp + 8]
    mov [ecx + 68], eax
    mov eax, [esp + 12]
    mov [ecx + 72], eax
.if \count > 2
    mov eax, [esp + 16]
    mov [ecx + 76], eax
.endif
.if \count > 3
    mov eax, [esp + 20]
    mov [ecx + 80], eax
.endif
.if \count > 4
    mov eax, [esp + 24]
    mov [ecx + 84], eax
.endif
    add dword ptr [edx + 8], 1
    ret 4 * (\count + 1)
9:
.endm
DRAW Draw, 2
DRAW DrawIndexed, 3
DRAW DrawInstanced, 4
DRAW DrawIndexedInstanced, 5
DRAW Dispatch, 3
