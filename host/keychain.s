// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// mast_keychain_names(out): the constants that a Keychain query is made of, for runtime/src/translations.rt, which
// can't read data symbols itself. In order: kSecClass, kSecClassGenericPassword, kSecAttrService, kSecAttrAccount,
// kSecReturnData, kSecValueData, kCFBooleanTrue, and the addresses of kCFTypeDictionaryKeyCallBacks and
// kCFTypeDictionaryValueCallBacks.

.macro value symbol, slot
    adrp x1, \symbol@GOTPAGE
    ldr x1, [x1, \symbol@GOTPAGEOFF]
    ldr x1, [x1]
    str x1, [x0, #\slot]
.endm
.macro address symbol, slot
    adrp x1, \symbol@GOTPAGE
    ldr x1, [x1, \symbol@GOTPAGEOFF]
    str x1, [x0, #\slot]
.endm

.text
.p2align 2
.globl _mast_keychain_names
_mast_keychain_names:
    value _kSecClass, 0
    value _kSecClassGenericPassword, 8
    value _kSecAttrService, 16
    value _kSecAttrAccount, 24
    value _kSecReturnData, 32
    value _kSecValueData, 40
    value _kCFBooleanTrue, 48
    address _kCFTypeDictionaryKeyCallBacks, 56
    address _kCFTypeDictionaryValueCallBacks, 64
    mov x0, #0
    ret
