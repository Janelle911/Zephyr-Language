// ============================================================================
// File: tests/support_smoke.cpp
// Purpose: Compile-and-run smoke test for every support header
// ============================================================================

#include <iostream>
#include <string>
#include <string_view>

#include "support/assert.hpp"
#include "support/format.hpp"
#include "support/http_client.hpp"
#include "support/io.hpp"
#include "support/memory.hpp"
#include "support/numeric.hpp"
#include "support/result.hpp"
#include "support/types.hpp"

namespace {

int failures = 0;

void check(bool condition, std::string_view name) {
    if (!condition) {
        ++failures;
        std::cout << "FAIL: " << name << '\n';
    }
}

} // namespace

int main() {
    using namespace zephyr;

    static_assert(sizeof(i32) == 4);
    static_assert(sizeof(i64) == 8);
    static_assert(sizeof(f64) == 8);

    check(nearly_equal(sqrt_f64(4.0), 2.0), "sqrt_f64(4) == 2");
    check(nearly_equal(sqrt_f64(2.0), 1.4142135623730951), "sqrt_f64(2)");
    check(pow_i64(2, 10) == 1024, "pow_i64");
    check(nearly_equal(pow_f64(2.0, -2), 0.25), "pow_f64 negative exponent");
    check(nearly_equal(sin_f64(0.0), 0.0), "sin_f64(0)");
    check(nearly_equal(cos_f64(0.0), 1.0), "cos_f64(0)");

    const Result<i32, IoError> ok_result{42};
    check(ok_result.has_value() && ok_result.value() == 42, "Result success");

    const Result<i32, IoError> error_result{err(IoError{"a.zy", "boom"})};
    check(!error_result.has_value() && error_result.error().message == "boom", "Result error");

    const Result<void, IoError> void_ok{};
    check(void_ok.has_value(), "Result<void> success");

    const Result<void, IoError> void_error{err(IoError{"b.zy", "bad"})};
    check(!void_error.has_value() && void_error.error().message == "bad", "Result<void> error");

    Arena arena{1024U};
    auto& number = arena.create<i32>(7);
    auto& text = arena.create<std::string>("arena");
    check(number == 7 && text == "arena" && arena.live_count() == 2, "Arena create");
    arena.reset();
    check(arena.live_count() == 0, "Arena reset");

    check(format("{} + {} = {}", 1, 2, 3) == "1 + 2 = 3", "format placeholders");
    check(format("plain") == "plain", "format without args");

    const auto missing = read_file("definitely_missing_file.zy");
    check(!missing.has_value(), "read_file reports error");

    const HttpClient client;
    check(client.get("http://example.com").status == 501U, "http shim selected");
    check(client.get("https://example.com").status == 501U, "https shim selected");

    bool caught = false;
    try {
        ZEPHYR_ASSERT(false, "expected failure");
    } catch (const InternalError&) {
        caught = true;
    }
    check(caught, "ZEPHYR_ASSERT throws");

    if (failures == 0) {
        std::cout << "support_smoke: all checks passed\n";
    }
    return failures == 0 ? 0 : 1;
}
