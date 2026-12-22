// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// Arithmetic of cryptography as programs for i686 do it: words of 32 bits multiplied and added with MMX's pmuludq and
// paddq, with SSE2's, and with mul and adc. `narrow.c` runs it in 32-bit mode and compares with the same C here. The
// answers are published ones: X25519 of RFC 7748, 5.2, P-256 of RFC 5903, 8.1, SHA-512 of "abc", and a power modulo the
// prime of RFC 3526's group 14, worked out with Python. The first number says how many of them came out.

typedef unsigned int u32;
typedef unsigned long long u64;
typedef unsigned char u8;

static const u32 CURVE[] = {0xFFFFFFED, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0x7FFFFFFF};
static const u32 SCALAR[] = {0x6BE346A5, 0x9D7C52F0, 0x4B15163B, 0xDD5E4682, 0x0A4C1462, 0x185AFCC1, 0x44226A50, 0xC49A44BA};
static const u32 POINT[] = {0x6768DBE6, 0xDB303058, 0xA4C19435, 0x7C5FB124, 0xEC246672, 0x3B35B326, 0xA603A910, 0x4C1CABD0};
static const u32 SHARED[] = {0x3755DAC3, 0x90C6E99D, 0x4DEA948E, 0x4F088DF2, 0x03CFEC32, 0xF7711C49, 0x5507B454, 0x5285A277};
static const u32 P256[] = {0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0x00000000, 0x00000000, 0x00000000, 0x00000001, 0xFFFFFFFF};
static const u32 GX[] = {0xD898C296, 0xF4A13945, 0x2DEB33A0, 0x77037D81, 0x63A440F2, 0xF8BCE6E5, 0xE12C4247, 0x6B17D1F2};
static const u32 GY[] = {0x37BF51F5, 0xCBB64068, 0x6B315ECE, 0x2BCE3357, 0x7C0F9E16, 0x8EE7EB4A, 0xFE1A7F9B, 0x4FE342E2};
static const u32 KEY[] = {0x862D1433, 0xC62A9C57, 0xAFE84049, 0x44E9AAB8, 0xA2316DE5, 0x70A292DA, 0x10D9AC3F, 0xC88F01F5};
static const u32 RX[] = {0x72581180, 0x945D0C37, 0xFC90B9EF, 0x98DFE637, 0xCA5787D0, 0xB051E1FE, 0x94221CF9, 0xDAD0B653};
static const u32 RY[] = {0xB8990BB3, 0x389E0577, 0xACCF5F58, 0xB1F45B33, 0x6FA3E59A, 0xD61F1C45, 0x1CDB8252, 0x5271A046};
static const u32 GROUP[] = {0xFFFFFFFF, 0xFFFFFFFF, 0x8AACAA68, 0x15728E5A, 0x98FA0510, 0x15D22618, 0xEA956AE5, 0x3995497C, 0x95581718, 0xDE2BCBF6,
    0x6F4C52C9, 0xB5C55DF0, 0xEC07A28F, 0x9B2783A2, 0x180E8603, 0xE39E772C, 0x2E36CE3B, 0x32905E46, 0xCA18217C, 0xF1746C08, 0x4ABC9804, 0x670C354E,
    0x7096966D, 0x9ED52907, 0x208552BB, 0x1C62F356, 0xDCA3AD96, 0x83655D23, 0xFD24CF5F, 0x69163FA8, 0x1C55D39A, 0x98DA4836, 0xA163BF05, 0xC2007CB8,
    0xECE45B3D, 0x49286651, 0x7C4B1FE6, 0xAE9F2411, 0x5A899FA5, 0xEE386BFB, 0xF406B7ED, 0x0BFF5CB6, 0xA637ED6B, 0xF44C42E9, 0x625E7EC6, 0xE485B576,
    0x6D51C245, 0x4FE1356D, 0xF25F1437, 0x302B0A6D, 0xCD3A431B, 0xEF9519B3, 0x8E3404DD, 0x514A0879, 0x3B139B22, 0x020BBEA6, 0x8A67CC74, 0x29024E08,
    0x80DC1CD1, 0xC4C6628B, 0x2168C234, 0xC90FDAA2, 0xFFFFFFFF, 0xFFFFFFFF};
static const u32 BASE[] = {0xBAA6BA04, 0xE612014A, 0x895E8B24, 0x86478993, 0x591AEDAC, 0xC6786B13, 0x90EB7670, 0xA5D72122, 0xD1563A45, 0xD1176D44,
    0x68B4CD33, 0x6BEB98F7, 0x71F0EEDC, 0x2F7A4070, 0x7DDF94AA, 0xE45BF581, 0x8F69DCCA, 0x29CF01CA, 0x2760F735, 0xE6B45485, 0x3945351F, 0x45BBA575,
    0x15039038, 0x5B48C89B, 0x81DD1870, 0x23CCD952, 0x91DDE9B6, 0x0B3807B1, 0xBFDD149D, 0xEE37C09C, 0xB657A853, 0xFAB848C9, 0x36D9E339, 0xAA1EE3C6,
    0xCFCF8FC0, 0x3444BBE7, 0x0B1CC660, 0x0844B7D5, 0x5AC3BCC8, 0x576F8D6B, 0xDECDBD00, 0x6A464BAA, 0xB68F5FE6, 0x62CA677F, 0x9E1434DC, 0x13D2441D,
    0x36C1FBDD, 0x7B54B668, 0xE36910EE, 0xC38438F0, 0x2557D4E5, 0x4A842334, 0xEB293C32, 0x6370DE4C, 0x71C3580B, 0x704A802A, 0xD9351D22, 0x2C246E50,
    0x19FF1494, 0xD63D282E, 0xF8EFA4CA, 0xAF7B456A, 0x8981D693, 0xB8244D02};
static const u32 POWER[] = {0x1B6D02FC, 0x4D58CD11, 0xD6883470, 0x62EB5D39, 0xC8770BA8, 0xCF2351F2, 0xF3A2F3AD, 0x6B377417, 0x2BFBED44, 0x36D36042,
    0x153D3282, 0x4B2583D0, 0x9D0075CF, 0x5E885D48, 0x61620C12, 0x1EE2A81B, 0x616E1734, 0x8F7C6AE6, 0xD9BACE5B, 0xEADA9631, 0xF3ABE376, 0x5D9D3F30,
    0x1CEA4548, 0x35E34055, 0xA1F84DFF, 0x38E671AB, 0x4E9FFDEF, 0x8C777779, 0xA8341F23, 0x4377F47B, 0xBA08DFBB, 0xE72EB149, 0xF164C856, 0x1DF3FC13,
    0x80069218, 0x9C6AA9F8, 0x4A26ED51, 0x1C8DED6C, 0x1DBD50D0, 0x02C45AF9, 0xAF0B2086, 0xFF2E796A, 0x0274F34A, 0xB1F9AB8E, 0x01F9D765, 0xC3E2ACBC,
    0x774A82DF, 0xAD439011, 0xD9C02A1D, 0xB7958C22, 0x3B72000D, 0x338B7AB9, 0xACF494E5, 0x990B3FFD, 0x551BE611, 0x9E0E4B2D, 0xF766E08E, 0x6E2FF5D4,
    0xEACB38D0, 0x8CB22E78, 0xBF4B1CDE, 0x8A768DDC, 0xF103A05F, 0x5E06024D};
static const u64 K[] = {0x428A2F98D728AE22ull, 0x7137449123EF65CDull, 0xB5C0FBCFEC4D3B2Full, 0xE9B5DBA58189DBBCull, 0x3956C25BF348B538ull,
    0x59F111F1B605D019ull, 0x923F82A4AF194F9Bull, 0xAB1C5ED5DA6D8118ull, 0xD807AA98A3030242ull, 0x12835B0145706FBEull, 0x243185BE4EE4B28Cull,
    0x550C7DC3D5FFB4E2ull, 0x72BE5D74F27B896Full, 0x80DEB1FE3B1696B1ull, 0x9BDC06A725C71235ull, 0xC19BF174CF692694ull, 0xE49B69C19EF14AD2ull,
    0xEFBE4786384F25E3ull, 0x0FC19DC68B8CD5B5ull, 0x240CA1CC77AC9C65ull, 0x2DE92C6F592B0275ull, 0x4A7484AA6EA6E483ull, 0x5CB0A9DCBD41FBD4ull,
    0x76F988DA831153B5ull, 0x983E5152EE66DFABull, 0xA831C66D2DB43210ull, 0xB00327C898FB213Full, 0xBF597FC7BEEF0EE4ull, 0xC6E00BF33DA88FC2ull,
    0xD5A79147930AA725ull, 0x06CA6351E003826Full, 0x142929670A0E6E70ull, 0x27B70A8546D22FFCull, 0x2E1B21385C26C926ull, 0x4D2C6DFC5AC42AEDull,
    0x53380D139D95B3DFull, 0x650A73548BAF63DEull, 0x766A0ABB3C77B2A8ull, 0x81C2C92E47EDAEE6ull, 0x92722C851482353Bull, 0xA2BFE8A14CF10364ull,
    0xA81A664BBC423001ull, 0xC24B8B70D0F89791ull, 0xC76C51A30654BE30ull, 0xD192E819D6EF5218ull, 0xD69906245565A910ull, 0xF40E35855771202Aull,
    0x106AA07032BBD1B8ull, 0x19A4C116B8D2D0C8ull, 0x1E376C085141AB53ull, 0x2748774CDF8EEB99ull, 0x34B0BCB5E19B48A8ull, 0x391C0CB3C5C95A63ull,
    0x4ED8AA4AE3418ACBull, 0x5B9CCA4F7763E373ull, 0x682E6FF3D6B2B8A3ull, 0x748F82EE5DEFB2FCull, 0x78A5636F43172F60ull, 0x84C87814A1F0AB72ull,
    0x8CC702081A6439ECull, 0x90BEFFFA23631E28ull, 0xA4506CEBDE82BDE9ull, 0xBEF9A3F7B2C67915ull, 0xC67178F2E372532Bull, 0xCA273ECEEA26619Cull,
    0xD186B8C721C0C207ull, 0xEADA7DD6CDE0EB1Eull, 0xF57D4F7FEE6ED178ull, 0x06F067AA72176FBAull, 0x0A637DC5A2C898A6ull, 0x113F9804BEF90DAEull,
    0x1B710B35131C471Bull, 0x28DB77F523047D84ull, 0x32CAAB7B40C72493ull, 0x3C9EBE0A15C9BEBCull, 0x431D67C49C100D4Cull, 0x4CC5D4BECB3E42B6ull,
    0x597F299CFC657E2Aull, 0x5FCB6FAB3AD6FAECull, 0x6C44198C4A475817ull};
static const u64 H[] = {0x6A09E667F3BCC908ull, 0xBB67AE8584CAA73Bull, 0x3C6EF372FE94F82Bull, 0xA54FF53A5F1D36F1ull, 0x510E527FADE682D1ull,
    0x9B05688C2B3E6C1Full, 0x1F83D9ABFB41BD6Bull, 0x5BE0CD19137E2179ull};
static const u64 ABC[] = {0xDDAF35A193617ABAull, 0xCC417349AE204131ull, 0x12E6FA4E89A97EA2ull, 0x0A9EEEE64B55D39Aull, 0x2192992A274FC1A8ull,
    0x36BA3C23A3FEEBBDull, 0x454D4423643CE80Eull, 0x2A9AC94FA54CA49Full};

// r += a * w over n words, and the carry. How: 0 with MMX, 1 with SSE2, 2 with mul and adc.
static int how;
static u32 multiply_add(u32 *r, const u32 *a, int n, u32 w) {
#ifdef __i386__
    u32 carry = 0;
    if (how == 0) {
        __asm__ volatile("movd %4, %%mm0\n pxor %%mm1, %%mm1\n"
                         "1: movd (%1), %%mm3\n paddq %%mm3, %%mm1\n movd (%2), %%mm2\n pmuludq %%mm0, %%mm2\n paddq %%mm2, %%mm1\n movd %%mm1, (%1)\n"
                         "psrlq $32, %%mm1\n lea 4(%1), %1\n lea 4(%2), %2\n dec %3\n jnz 1b\n movd %%mm1, %0\n emms"
                         : "=r"(carry), "+r"(r), "+r"(a), "+r"(n) : "m"(w) : "memory", "cc", "mm0", "mm1", "mm2", "mm3");
    } else if (how == 1) {
        __asm__ volatile("movd %4, %%xmm0\n pxor %%xmm1, %%xmm1\n"
                         "1: movd (%1), %%xmm3\n paddq %%xmm3, %%xmm1\n movd (%2), %%xmm2\n pmuludq %%xmm0, %%xmm2\n paddq %%xmm2, %%xmm1\n movd %%xmm1, (%1)\n"
                         "psrlq $32, %%xmm1\n lea 4(%1), %1\n lea 4(%2), %2\n dec %3\n jnz 1b\n movd %%xmm1, %0"
                         : "=r"(carry), "+r"(r), "+r"(a), "+r"(n) : "m"(w) : "memory", "cc", "xmm0", "xmm1", "xmm2", "xmm3");
    } else {
        for (int i = 0; i < n; i++) {
            u32 low = a[i], high;
            __asm__("mull %3\n addl %4, %0\n adcl $0, %1\n addl %0, %2\n adcl $0, %1" : "+a"(low), "=&d"(high), "+m"(r[i]) : "rm"(w), "r"(carry) : "cc");
            carry = high;
        }
    }
    return carry;
#else
    u64 carry = 0;
    for (int i = 0; i < n; i++) { carry += (u64)a[i] * w + r[i]; r[i] = (u32)carry; carry >>= 32; }
    return (u32)carry;
#endif
}
static u32 add_words(u32 *r, const u32 *a, const u32 *b, int n) {
    u64 c = 0;
    for (int i = 0; i < n; i++) { c += (u64)a[i] + b[i]; r[i] = (u32)c; c >>= 32; }
    return (u32)c;
}
static u32 sub_words(u32 *r, const u32 *a, const u32 *b, int n) {
    u64 c = 0;
    for (int i = 0; i < n; i++) { c = (u64)a[i] - b[i] - c; r[i] = (u32)c; c = c >> 32 & 1; }
    return (u32)c;
}
static void copy(u32 *r, const u32 *a, int n) { for (int i = 0; i < n; i++) r[i] = a[i]; }

// Montgomery's multiplication modulo `m` of `size` words.
static const u32 *m;
static int size;
static u32 inverse, square[64], unit[64];
static void product(u32 *r, const u32 *a, const u32 *b) {
    static u32 t[130], less[64];
    for (int i = 0; i < 2 * size + 1; i++) t[i] = 0;
    u32 top = 0;
    for (int i = 0; i < size; i++) t[i + size] = multiply_add(t + i, a, size, b[i]);
    for (int i = 0; i < size; i++) {
        u32 carry = multiply_add(t + i, m, size, t[i] * inverse);
        u64 sum = (u64)t[i + size] + carry + top;
        t[i + size] = (u32)sum;
        top = (u32)(sum >> 32);
    }
    u32 borrow = sub_words(less, t + size, m, size);
    copy(r, top || !borrow ? less : t + size, size);
}
static void plus(u32 *r, const u32 *a, const u32 *b) {
    u32 t[8], less[8], carry = add_words(t, a, b, 8);
    copy(r, sub_words(less, t, m, 8) && !carry ? t : less, 8);
}
static void minus(u32 *r, const u32 *a, const u32 *b) {
    u32 t[8];
    if (sub_words(t, a, b, 8)) add_words(t, t, m, 8);
    copy(r, t, 8);
}
static void modulo(const u32 *modulus, int words) {
    m = modulus;
    size = words;
    u32 x = 1;
    for (int i = 0; i < 5; i++) x *= 2 - m[0] * x;
    inverse = 0 - x;
    // 1 doubled as often as Montgomery's form and its square need.
    static u32 t[64], less[64];
    for (int i = 0; i < words; i++) t[i] = i == 0;
    for (int i = 0; i < 64 * words; i++) {
        if (i == 32 * words) copy(unit, t, words);
        u32 carry = add_words(t, t, t, words);
        if (!sub_words(less, t, m, words) || carry) copy(t, less, words);
    }
    copy(square, t, words);
}
static void enter(u32 *r, const u32 *a) { product(r, a, square); }
static void leave(u32 *r, const u32 *a) {
    static u32 one[64];
    one[0] = 1;
    product(r, a, one);
}
static void power(u32 *r, const u32 *a, const u32 *e, int bits) {
    static u32 x[64], base[64];
    copy(base, a, size);
    copy(x, unit, size);
    for (int i = bits - 1; i >= 0; i--) {
        product(x, x, x);
        if (e[i >> 5] >> (i & 31) & 1) product(x, x, base);
    }
    copy(r, x, size);
}
static void invert(u32 *r, const u32 *a) {
    u32 e[8];
    copy(e, m, 8);
    e[0] -= 2;  // neither prime borrows
    power(r, a, e, 256);
}

static void x25519(u32 *r, const u32 *scalar, const u32 *point) {
    u32 k[8], x1[8], x2[8], z2[8], x3[8], z3[8], a[8], b[8], c[8], d[8], e[8], da[8], cb[8], aa[8], bb[8], factor[8] = {121665}, t[8];
    modulo(CURVE, 8);
    copy(k, scalar, 8);
    k[0] &= ~7u;
    k[7] = (k[7] & 0x7FFFFFFF) | 0x40000000;
    enter(x1, point);
    enter(factor, factor);
    copy(x2, unit, 8);
    for (int i = 0; i < 8; i++) z2[i] = 0;
    copy(x3, x1, 8);
    copy(z3, unit, 8);
    u32 swapped = 0;
    for (int i = 254; i >= 0; i--) {
        u32 bit = k[i >> 5] >> (i & 31) & 1;
        if (bit != swapped) { copy(t, x2, 8); copy(x2, x3, 8); copy(x3, t, 8); copy(t, z2, 8); copy(z2, z3, 8); copy(z3, t, 8); }
        swapped = bit;
        plus(a, x2, z2); product(aa, a, a); minus(b, x2, z2); product(bb, b, b); minus(e, aa, bb);
        plus(c, x3, z3); minus(d, x3, z3); product(da, d, a); product(cb, c, b);
        plus(x3, da, cb); product(x3, x3, x3);
        minus(z3, da, cb); product(z3, z3, z3); product(z3, z3, x1);
        product(x2, aa, bb);
        product(z2, factor, e); plus(z2, z2, aa); product(z2, z2, e);
    }
    if (swapped) { copy(x2, x3, 8); copy(z2, z3, 8); }
    invert(z2, z2);
    product(x2, x2, z2);
    leave(r, x2);
}

// Points of P-256 as X/Z^2 and Y/Z^3. None of the sums here is of equal points or of the one at infinity.
struct point { u32 x[8], y[8], z[8]; };
static void twice(struct point *p) {
    u32 a[8], b[8], c[8], d[8], t[8], z[8];
    product(z, p->z, p->z); minus(a, p->x, z); plus(t, p->x, z); product(a, a, t); plus(t, a, a); plus(a, t, a);
    product(b, p->y, p->y); product(c, p->x, b); plus(c, c, c); plus(c, c, c);
    product(p->z, p->y, p->z); plus(p->z, p->z, p->z);
    product(p->x, a, a); minus(p->x, p->x, c); minus(p->x, p->x, c);
    product(d, b, b); plus(d, d, d); plus(d, d, d); plus(d, d, d);
    minus(t, c, p->x); product(t, a, t); minus(p->y, t, d);
}
static void sum(struct point *p, const u32 *x, const u32 *y) {
    u32 zz[8], h[8], r[8], hh[8], hhh[8], v[8], t[8];
    product(zz, p->z, p->z); product(h, x, zz); minus(h, h, p->x);
    product(t, zz, p->z); product(r, y, t); minus(r, r, p->y);
    product(hh, h, h); product(hhh, hh, h); product(v, p->x, hh);
    product(p->z, p->z, h);
    product(p->x, r, r); minus(p->x, p->x, hhh); minus(p->x, p->x, v); minus(p->x, p->x, v);
    minus(t, v, p->x); product(t, r, t); product(hhh, hhh, p->y); minus(p->y, t, hhh);
}
static void p256(u32 *x, u32 *y, const u32 *k) {
    u32 gx[8], gy[8], z[8], zz[8];
    struct point p;
    modulo(P256, 8);
    enter(gx, GX);
    enter(gy, GY);
    int i = 255;
    while (!(k[i >> 5] >> (i & 31) & 1)) i--;
    copy(p.x, gx, 8);
    copy(p.y, gy, 8);
    copy(p.z, unit, 8);
    while (--i >= 0) {
        twice(&p);
        if (k[i >> 5] >> (i & 31) & 1) sum(&p, gx, gy);
    }
    invert(z, p.z);
    product(zz, z, z);
    product(p.x, p.x, zz);
    product(zz, zz, z);
    product(p.y, p.y, zz);
    leave(x, p.x);
    leave(y, p.y);
}

// SHA-512's sums of three rotations, or two and a shift, in MMX registers where there are any.
static u64 mix(u64 x, int a, int b, int c, int shift) {
#ifdef __i386__
    u64 r;
    int n[] = {a, 0, 64 - a, 0, b, 0, 64 - b, 0, c, 0, 64 - c, 0};
    __asm__ volatile("movq %1, %%mm0\n movq %%mm0, %%mm1\n movq %%mm0, %%mm2\n movq %%mm0, %%mm3\n movq %%mm0, %%mm4\n movq %%mm0, %%mm5\n"
                     "psrlq (%2), %%mm0\n psllq 8(%2), %%mm1\n psrlq 16(%2), %%mm2\n psllq 24(%2), %%mm3\n psrlq 32(%2), %%mm4\n psllq 40(%2), %%mm5\n"
                     "pxor %%mm1, %%mm0\n pxor %%mm2, %%mm0\n por %%mm3, %%mm3\n pxor %%mm3, %%mm0\n pxor %%mm4, %%mm0\n test %3, %3\n jnz 1f\n"
                     "pxor %%mm5, %%mm0\n 1: movq %%mm0, %0\n emms" : "=m"(r) : "m"(x), "r"(n), "r"(shift) : "memory", "cc", "mm0", "mm1", "mm2", "mm3", "mm4", "mm5");
    return r;
#else
    return (x >> a | x << (64 - a)) ^ (x >> b | x << (64 - b)) ^ (x >> c | (shift ? 0 : x << (64 - c)));
#endif
}
static void sha512(u64 *h) {
    static u64 w[80];
    u64 s[8];
    for (int i = 0; i < 16; i++) w[i] = i == 0 ? 0x6162638000000000ull : i == 15 ? 24 : 0;
    for (int i = 16; i < 80; i++) w[i] = mix(w[i - 2], 19, 61, 6, 1) + w[i - 7] + mix(w[i - 15], 1, 8, 7, 1) + w[i - 16];
    for (int i = 0; i < 8; i++) s[i] = H[i];
    for (int i = 0; i < 80; i++) {
        u64 t = s[7] + mix(s[4], 14, 18, 41, 0) + ((s[4] & s[5]) ^ (~s[4] & s[6])) + K[i] + w[i];
        u64 u = mix(s[0], 28, 34, 39, 0) + ((s[0] & s[1]) ^ (s[0] & s[2]) ^ (s[1] & s[2]));
        for (int j = 7; j > 0; j--) s[j] = s[j - 1];
        s[4] += t;
        s[0] = t + u;
    }
    for (int i = 0; i < 8; i++) h[i] = H[i] + s[i];
}

static u32 *tell(u32 *out, const u32 *got, const u32 *want, int n, u32 *right) {
    u32 good = 1;
    for (int i = 0; i < n; i++) { if (got[i] != want[i]) good = 0; if (i < 8) *out++ = got[i]; }
    *right += good;
    return out;
}

#ifndef WAYS
#define WAYS 3
#endif
u32 entry(u32 *out) {
    static u32 a[64], b[64], e[2] = {0xDEADBEEF, 0xC3A5F00D};
    u32 *first = out++, right = 0;
    for (how = 0; how < WAYS; how++) {
        x25519(a, SCALAR, POINT);
        out = tell(out, a, SHARED, 8, &right);
#ifndef SHORT
        p256(a, b, KEY);
        out = tell(out, a, RX, 8, &right);
        out = tell(out, b, RY, 8, &right);
        modulo(GROUP, 64);
        enter(a, BASE);
        power(a, a, e, 64);
        leave(a, a);
        out = tell(out, a, POWER, 64, &right);
#endif
    }
    u64 h[8];
    sha512(h);
    for (int i = 0; i < 16; i++) a[i] = (u32)(h[i >> 1] >> (i & 1 ? 32 : 0)), b[i] = (u32)(ABC[i >> 1] >> (i & 1 ? 32 : 0));
    out = tell(out, a, b, 16, &right);
    *first = right;
    return (u32)(out - first);
}
