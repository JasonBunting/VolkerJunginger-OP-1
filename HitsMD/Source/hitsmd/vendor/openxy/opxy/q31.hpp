#pragma once
#include "types.hpp"

namespace opxy { namespace q31 {
// SDK-owned platform boundary. Engine source always calls the same operations.
const i32 maximum = 2147483647;
// Full signed 32 x 32 product, without a shift or saturation.
inline i64 wide(i32 a, i32 b) {
return static_cast<i64>(a) * b;
}
// BF524 supports two 40-bit accumulators, not OP-XY's wide multiply. The
// extraction `Rd = (A0 += A1)` saturates to signed 32 bits (see GCC's
// bfin.md sum_of_accumulators and libgcc's signed high-word implementation).
// Let a=ah*65536+al and b=bh*65536+bl, with signed high and unsigned low.
// floor(a*b/2^31) = 2*ah*bh + floor((ah*bl+bh*al+floor(al*bl/65536))/32768).
// All intermediates fit 40 bits. Keeping cross products together in A1
// preserves the bit-15 carry rather than truncating each separately.
#if defined(__bfin__) && !defined(HM_PORTABLE_BF524_MUL)
__attribute__((always_inline))
#endif
inline i32 multiply(i32 a, i32 b) {
    // Constant powers of two need no MAC at all, with identical floor rounding.
    // Keep this compile-time only; dynamic products must not gain a branch.
#if defined(__GNUC__) || defined(__clang__)
    if (__builtin_constant_p(b)) {
        if (b == 0) return 0;
        if (b > 0 && !(static_cast<u32>(b) & (static_cast<u32>(b) - 1)))
            return a >> (31 - __builtin_ctz(static_cast<u32>(b)));
    }
    if (__builtin_constant_p(a)) {
        if (a == 0) return 0;
        if (a > 0 && !(static_cast<u32>(a) & (static_cast<u32>(a) - 1)))
            return b >> (31 - __builtin_ctz(static_cast<u32>(a)));
    }
#endif
#if defined(__bfin__) && !defined(HM_PORTABLE_BF524_MUL)
    i32 result;
    // A coefficient with zero low word needs only the high and cross MAC.
    // Also accepts MIN: the accumulator extraction saturates MIN*MIN.
    if (__builtin_constant_p(a) && !(static_cast<u32>(a) & 65535u)) {
        __asm__("A0 = %1.H * %2.H, A1 = %1.H * %2.L (IS,M);\n\t"
                "A1 = A1 >>> 15;\n\t"
                "A0 = A0 << 1;\n\t"
                "%0 = (A0 += A1);" : "=d"(result) : "d"(a), "d"(b)
                : "A0", "A1", "ASTAT", "CC");
        return result;
    }
    if (__builtin_constant_p(b) && !(static_cast<u32>(b) & 65535u)) {
        __asm__("A0 = %2.H * %1.H, A1 = %2.H * %1.L (IS,M);\n\t"
                "A1 = A1 >>> 15;\n\t"
                "A0 = A0 << 1;\n\t"
                "%0 = (A0 += A1);" : "=d"(result) : "d"(a), "d"(b)
                : "A0", "A1", "ASTAT", "CC");
        return result;
    }
    __asm__("A1 = %1.L * %2.L (FU);\n\t"
            "A1 = A1 >> 16;\n\t"
            "A0 = %1.H * %2.H, A1 += %1.H * %2.L (IS,M);\n\t"
            "A1 += %2.H * %1.L (IS,M);\n\t"
            "A1 = A1 >>> 15;\n\t"
            "A0 = A0 << 1;\n\t"
            "%0 = (A0 += A1);" : "=d"(result) : "d"(a), "d"(b)
            : "A0", "A1", "ASTAT", "CC");
    return result;
#elif defined(HM_TEST_BF524_MAC)
    // Host model of the exact 40-bit accumulator sequence, not ISA execution.
    const i32 ah = a >> 16, bh = b >> 16;
    const u32 al = static_cast<u16>(a), bl = static_cast<u16>(b);
    const i64 a1 = (al * bl >> 16) + static_cast<i64>(ah) * bl + static_cast<i64>(bh) * al;
    const i64 result = 2 * static_cast<i64>(ah) * bh + (a1 >> 15);
    return result > maximum ? maximum : static_cast<i32>(result);
#elif defined(__bfin__) || defined(HM_TEST_BF524_MUL)
    // Original Blackfin (BF524), not the BF70x ISA used by OP-XY.
    // 16-bit partial products, with exact floor rounding and only MIN*MIN saturating.
    const i32 ah = a >> 16, bh = b >> 16;
    const u32 al = static_cast<u16>(a), bl = static_cast<u16>(b);
    const i32 cross1 = ah * static_cast<i32>(bl);
    const i32 cross2 = bh * static_cast<i32>(al);
    const u32 carry = (al * bl >> 16) + (static_cast<u32>(cross1) & 65535u)
                    + (static_cast<u32>(cross2) & 65535u);
    const i32 high = ah * bh + (cross1 >> 16) + (cross2 >> 16) + static_cast<i32>(carry >> 16);
    if (high == 0x40000000) return maximum;
    return high * 2 + static_cast<i32>((carry >> 15) & 1u);
#else
    // C++17 permits implementation-defined signed right shift. Both supported
    // GCC/Clang hosts use arithmetic shift; C++20 defines the same floor rounding.
    // Avoid two divisions/rounding corrections in the host inner loop.
    const i64 result = (static_cast<i64>(a) * b) >> 31;
    return result > maximum ? maximum : static_cast<i32>(result);
#endif
}

// Saturating addition (SDK 1.7): the sum, held within the Q31 range.
inline i32 add(i32 a, i32 b) {
#if defined(__bfin__)
    // Blackfin's saturating add: the same result as the portable path below in one instruction.
    // Unlike the other helpers it declares only ASTAT changed, as it has since SDK 1.7, and keeps
    // that so machines built with it keep their code. The others declare CC as well, alike.
    i32 result;
    __asm__("%0 = %1 + %2 (S);" : "=d"(result) : "d"(a), "d"(b) : "ASTAT");
    return result;
#else
    const i64 sum = static_cast<i64>(a) + b;
    return sum > maximum ? maximum : sum < -maximum - 1 ? -maximum - 1 : static_cast<i32>(sum);
#endif
}

// Saturating left shift (SDK 1.16): value * 2^count, held within the Q31 range;
// count 0..31.
inline i32 shift_left(i32 value, u32 count) {
#if defined(__bfin__)
    // Blackfin's saturating shift: the same result as the portable path below in one instruction.
    i32 result;
    __asm__("%0 = ASHIFT %1 BY %2.L (S);" : "=d"(result) : "d"(value), "d"(count) : "ASTAT", "CC");
    return result;
#else
    const i64 shifted = static_cast<i64>(value) * (static_cast<i64>(1) << count);
    return shifted > maximum ? maximum : shifted < -maximum - 1 ? -maximum - 1 : static_cast<i32>(shifted);
#endif
}

inline i32 half(i32 value) {
#if defined(__bfin__)
    i32 result;
    __asm__("%0 = %1 >>> 1;" : "=d"(result) : "d"(value) : "ASTAT", "CC");
    return result;
#else
    return value / 2 - (value < 0 && value % 2 != 0);
#endif
}

// Like the helpers above, these update the arithmetic flags on the device but
// never read, write or save ASTAT.
const i32 minimum = -maximum - 1;

// A 64-bit value held within the Q31 range.
inline i32 saturate(i64 value) {
    return value > maximum ? maximum : value < minimum ? minimum : static_cast<i32>(value);
}

// Saturating subtraction: a - b, held within the Q31 range.
inline i32 subtract(i32 a, i32 b) {
#if defined(__bfin__)
    i32 result;
    __asm__("%0 = %1 - %2 (S);" : "=d"(result) : "d"(a), "d"(b) : "ASTAT", "CC");
    return result;
#else
    return saturate(static_cast<i64>(a) - b);
#endif
}

// Arithmetic right shift: value / 2^count rounded toward minus infinity, as a
// sign-filling shift does; count 0..31. Other counts are undefined and differ
// between host and device.
inline i32 shift_right(i32 value, u32 count) {
#if defined(__bfin__)
    i32 result;
    __asm__("%0 >>>= %2;" : "=d"(result) : "0"(value), "d"(count) : "ASTAT", "CC");
    return result;
#else
    const i64 divisor = static_cast<i64>(1) << count;
    return static_cast<i32>(value >= 0 ? value / divisor : -1 - (-1 - static_cast<i64>(value)) / divisor);
#endif
}

// Arithmetic shift by a signed count (SDK 1.29), the processor's ASHIFT: for a
// count of -31..-1, shift_right by -count; for 0..31, value * 2^count wrapped
// to 32 bits, as an unsigned shift wraps (shift_left is the saturating one). Other counts are
// undefined and differ between host and device. One instruction on the device
// whichever way the count goes; like the helpers above, it never reads, writes
// or saves ASTAT.
__attribute__((always_inline)) inline i32 shift(i32 value, i32 count) {
#if defined(__bfin__)
    i32 result;
    __asm__("%0 = ASHIFT %1 BY %2.L;" : "=d"(result) : "d"(value), "d"(count) : "ASTAT", "CC");
    return result;
#else
    if (count < 0) return shift_right(value, static_cast<u32>(-count));
    const u32 bits = static_cast<u32>(value) << count;
    return bits > static_cast<u32>(maximum) ? -static_cast<i32>(~bits) - 1 : static_cast<i32>(bits);
#endif
}

}} // namespace opxy::q31
