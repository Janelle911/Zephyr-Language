// ============================================================================
// File: src/support/types.hpp
// Purpose: Fixed-width scalar aliases without <cstdint> / <cstddef>
// ============================================================================
#pragma once

namespace zephyr {

/// Signed 8-bit integer.
using i8 = signed char;
/// Signed 16-bit integer.
using i16 = short;
/// Signed 32-bit integer.
using i32 = int;
/// Signed 64-bit integer.
using i64 = long long;
/// Unsigned 8-bit integer.
using u8 = unsigned char;
/// Unsigned 16-bit integer.
using u16 = unsigned short;
/// Unsigned 32-bit integer.
using u32 = unsigned int;
/// Unsigned 64-bit integer.
using u64 = unsigned long long;
/// 32-bit floating point.
using f32 = float;
/// 64-bit floating point.
using f64 = double;
/// Address-sized unsigned integer, derived without <cstddef>.
using usize = decltype(sizeof(int));

static_assert(sizeof(i8) == 1, "zephyr::i8 must be 1 byte");
static_assert(sizeof(i16) == 2, "zephyr::i16 must be 2 bytes");
static_assert(sizeof(i32) == 4, "zephyr::i32 must be 4 bytes");
static_assert(sizeof(i64) == 8, "zephyr::i64 must be 8 bytes");
static_assert(sizeof(u8) == 1, "zephyr::u8 must be 1 byte");
static_assert(sizeof(u16) == 2, "zephyr::u16 must be 2 bytes");
static_assert(sizeof(u32) == 4, "zephyr::u32 must be 4 bytes");
static_assert(sizeof(u64) == 8, "zephyr::u64 must be 8 bytes");
static_assert(sizeof(f32) == 4, "zephyr::f32 must be 4 bytes");
static_assert(sizeof(f64) == 8, "zephyr::f64 must be 8 bytes");
static_assert(sizeof(usize) >= sizeof(void*), "usize must hold a pointer");
static_assert(static_cast<i8>(-1) < i8{0}, "i8 must be signed");
static_assert(static_cast<u8>(255) == u8{255}, "u8 must be unsigned");

} // namespace zephyr
