// ============================================================================
// File: src/support/numeric.hpp
// Purpose: Hand-written math helpers (no <cmath>)
// ============================================================================
#pragma once

#include <limits>

#include "types.hpp"

namespace zephyr {

/// Circle constant.
constexpr f64 pi_v = 3.14159265358979323846;
/// Full turn in radians.
constexpr f64 two_pi_v = 6.28318530717958647692;
/// Default comparison tolerance.
constexpr f64 epsilon_v = 1e-9;

/// Absolute value of a floating point number.
[[nodiscard]] constexpr f64 abs_f64(f64 value) noexcept {
    return value < 0.0 ? -value : value;
}

/// Floor of a floating point number (no <cmath>).
[[nodiscard]] constexpr f64 floor_f64(f64 value) noexcept {
    if (value >= 9.2e18 || value <= -9.2e18) {
        return value;
    }
    const auto truncated = static_cast<i64>(value);
    f64 result = static_cast<f64>(truncated);
    if (result > value) {
        result -= 1.0;
    }
    return result;
}

/// Square root via Newton-Raphson iterations.
[[nodiscard]] constexpr f64 sqrt_f64(f64 value) noexcept {
    if (value < 0.0) {
        return std::numeric_limits<f64>::quiet_NaN();
    }
    if (value == 0.0) {
        return 0.0;
    }
    f64 guess = value < 1.0 ? 1.0 : value;
    for (i32 iteration = 0; iteration < 64; ++iteration) {
        const f64 next = 0.5 * (guess + value / guess);
        const f64 delta = abs_f64(next - guess);
        guess = next;
        if (delta <= epsilon_v * abs_f64(next)) {
            break;
        }
    }
    return guess;
}

/// Integer power by exponentiation by squaring.
[[nodiscard]] constexpr i64 pow_i64(i64 base, u32 exponent) noexcept {
    i64 result = 1;
    i64 factor = base;
    u32 remaining = exponent;
    while (remaining != 0U) {
        if ((remaining & 1U) != 0U) {
            result *= factor;
        }
        factor *= factor;
        remaining >>= 1U;
    }
    return result;
}

/// Floating point power with an integer exponent.
[[nodiscard]] constexpr f64 pow_f64(f64 base, i32 exponent) noexcept {
    if (exponent == 0) {
        return 1.0;
    }
    const bool negative = exponent < 0;
    const u32 magnitude = negative ? static_cast<u32>(-static_cast<i64>(exponent))
                                   : static_cast<u32>(exponent);
    f64 factor = negative ? 1.0 / base : base;
    if (negative && base == 0.0) {
        return std::numeric_limits<f64>::infinity();
    }
    f64 result = 1.0;
    u32 remaining = magnitude;
    while (remaining != 0U) {
        if ((remaining & 1U) != 0U) {
            result *= factor;
        }
        factor *= factor;
        remaining >>= 1U;
    }
    return result;
}

/// Reduce an angle into [-pi, pi] without <cmath>.
[[nodiscard]] constexpr f64 reduce_angle(f64 angle) noexcept {
    f64 reduced = angle - two_pi_v * floor_f64(angle / two_pi_v);
    while (reduced > pi_v) {
        reduced -= two_pi_v;
    }
    while (reduced < -pi_v) {
        reduced += two_pi_v;
    }
    return reduced;
}

/// Sine via a bounded Taylor series.
[[nodiscard]] constexpr f64 sin_f64(f64 angle) noexcept {
    const f64 x = reduce_angle(angle);
    f64 term = x;
    f64 sum = x;
    for (i32 n = 1; n < 14; ++n) {
        term *= -x * x / static_cast<f64>(static_cast<i32>(2 * n * (2 * n + 1)));
        sum += term;
    }
    return sum;
}

/// Cosine via a bounded Taylor series.
[[nodiscard]] constexpr f64 cos_f64(f64 angle) noexcept {
    const f64 x = reduce_angle(angle);
    f64 term = 1.0;
    f64 sum = 1.0;
    for (i32 n = 1; n < 14; ++n) {
        term *= -x * x / static_cast<f64>(static_cast<i32>((2 * n - 1) * (2 * n)));
        sum += term;
    }
    return sum;
}

/// Approximate equality using a relative tolerance.
[[nodiscard]] constexpr bool nearly_equal(f64 lhs, f64 rhs,
                                          f64 tolerance = epsilon_v) noexcept {
    const f64 difference = abs_f64(lhs - rhs);
    if (difference <= tolerance) {
        return true;
    }
    return difference <= tolerance * (abs_f64(lhs) > abs_f64(rhs) ? abs_f64(lhs)
                                                                  : abs_f64(rhs));
}

/// Tangent: sin/cos with zero-guard.
[[nodiscard]] constexpr f64 tan_f64(f64 angle) noexcept {
    const f64 cosine = cos_f64(angle);
    return abs_f64(cosine) < epsilon_v ? 0.0 : sin_f64(angle) / cosine;
}

/// Natural exponential via range reduction and Taylor series.
[[nodiscard]] constexpr f64 exp_f64(f64 value) noexcept {
    constexpr f64 ln2 = 0.6931471805599453;
    const f64 scaled = value / ln2;
    const i64 exponent = static_cast<i64>(scaled);
    const f64 remainder = value - static_cast<f64>(exponent) * ln2;
    f64 term = 1.0;
    f64 sum = 1.0;
    for (i32 index = 1; index < 16; ++index) {
        term *= remainder / static_cast<f64>(index);
        sum += term;
    }
    return sum * pow_f64(2.0, static_cast<i32>(exponent));
}

/// Natural logarithm via atanh series and range reduction.
[[nodiscard]] constexpr f64 ln_f64(f64 value) noexcept {
    if (value <= 0.0) {
        return std::numeric_limits<f64>::quiet_NaN();
    }
    constexpr f64 ln2 = 0.6931471805599453;
    i32 shift = 0;
    f64 reduced = value;
    while (reduced >= 2.0) {
        reduced /= 2.0;
        ++shift;
    }
    while (reduced < 1.0) {
        reduced *= 2.0;
        --shift;
    }
    const f64 numerator = reduced - 1.0;
    const f64 denominator = reduced + 1.0;
    const f64 z = numerator / denominator;
    f64 term = z;
    f64 sum = 0.0;
    for (i32 index = 1; index < 32; index += 2) {
        sum += term / static_cast<f64>(index);
        term *= z * z;
    }
    return 2.0 * sum + static_cast<f64>(shift) * ln2;
}

/// Single-argument arctangent via reduced Taylor series.
[[nodiscard]] constexpr f64 atan_f64(f64 value) noexcept {
    const bool negative = value < 0.0;
    f64 reduced = negative ? -value : value;
    const bool invert = reduced > 1.0;
    if (invert) {
        reduced = 1.0 / reduced;
    }
    f64 term = reduced;
    f64 sum = reduced;
    const f64 squared = reduced * reduced;
    for (i32 index = 1; index < 24; ++index) {
        term *= -squared;
        sum += term / static_cast<f64>(2 * index + 1);
    }
    f64 result = sum;
    if (invert) {
        result = pi_v / 2.0 - result;
    }
    return negative ? -result : result;
}

/// Two-argument arctangent without <cmath>.
[[nodiscard]] constexpr f64 atan2_f64(f64 y, f64 x) noexcept {
    if (x > 0.0) {
        return atan_f64(y / x);
    }
    if (x < 0.0 && y >= 0.0) {
        return atan_f64(y / x) + pi_v;
    }
    if (x < 0.0 && y < 0.0) {
        return atan_f64(y / x) - pi_v;
    }
    if (x == 0.0 && y > 0.0) {
        return pi_v / 2.0;
    }
    if (x == 0.0 && y < 0.0) {
        return -pi_v / 2.0;
    }
    return 0.0;
}

/// Clamp a value into [low, high].
[[nodiscard]] constexpr f64 clamp_f64(f64 value, f64 low, f64 high) noexcept {
    return value < low ? low : (value > high ? high : value);
}

/// Euclidean distance without <cmath>.
[[nodiscard]] constexpr f64 hypot_f64(f64 a, f64 b) noexcept {
    return sqrt_f64(a * a + b * b);
}

} // namespace zephyr
