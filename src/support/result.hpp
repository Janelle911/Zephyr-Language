// ============================================================================
// File: src/support/result.hpp
// Purpose: Result<T, E> with C++20 fallback and std::expected alias on C++23
// ============================================================================
#pragma once

#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <variant>

#if __has_include(<expected>)
#  include <expected>
#endif

namespace zephyr {

/// Thrown when value() or error() is called on the wrong alternative.
class BadResultAccess : public std::runtime_error {
public:
    /// Construct with a diagnostic message.
    explicit BadResultAccess(const std::string& message) : std::runtime_error(message) {}
};

#if __has_include(<expected>) && defined(__cpp_lib_expected) && __cpp_lib_expected >= 202202L

/// Expected-compatible result type (C++23 toolchains).
template <class T, class E>
using Result = std::expected<T, E>;

/// Build an error alternative compatible with Result<T, E>.
template <class E>
[[nodiscard]] constexpr auto err(E&& error) {
    return std::unexpected<std::decay_t<E>>(std::forward<E>(error));
}

#else

/// Error alternative implicitly convertible to Result<T, E> for any T.
template <class E>
class Failure {
public:
    /// Store the error value.
    constexpr explicit Failure(E error) : error_(std::move(error)) {}

    /// Read the stored error.
    [[nodiscard]] constexpr const E& error() const noexcept { return error_; }

    /// Mutate the stored error.
    [[nodiscard]] constexpr E& error() noexcept { return error_; }

private:
    E error_;
};

/// Build an error alternative compatible with Result<T, E>.
template <class E>
[[nodiscard]] constexpr Failure<std::decay_t<E>> err(E&& error) {
    return Failure<std::decay_t<E>>(std::forward<E>(error));
}

/// Lightweight std::expected replacement for C++20 toolchains.
template <class T, class E>
class [[nodiscard]] Result {
public:
    /// Type of the success value.
    using value_type = T;
    /// Type of the error value.
    using error_type = E;

    /// Construct from a copy of the success value.
    constexpr Result(const T& value) : data_(value) {}

    /// Construct by moving the success value.
    constexpr Result(T&& value) : data_(std::move(value)) {}

    /// Construct from an error alternative.
    constexpr Result(Failure<E> failure) : data_(std::move(failure.error())) {}

    /// True when the success value is present.
    [[nodiscard]] constexpr bool has_value() const noexcept { return data_.index() == 0; }

    /// True when the success value is present.
    [[nodiscard]] constexpr explicit operator bool() const noexcept { return has_value(); }

    /// Access the success value (lvalue).
    [[nodiscard]] constexpr T& value() & {
        check_value();
        return std::get<0>(data_);
    }

    /// Access the success value (const lvalue).
    [[nodiscard]] constexpr const T& value() const& {
        check_value();
        return std::get<0>(data_);
    }

    /// Access the success value (rvalue).
    [[nodiscard]] constexpr T&& value() && {
        check_value();
        return std::get<0>(std::move(data_));
    }

    /// Access the error value (lvalue).
    [[nodiscard]] constexpr E& error() & {
        check_error();
        return std::get<1>(data_);
    }

    /// Access the error value (const lvalue).
    [[nodiscard]] constexpr const E& error() const& {
        check_error();
        return std::get<1>(data_);
    }

    /// Return the success value or a fallback.
    [[nodiscard]] constexpr T value_or(const T& fallback) const& {
        return has_value() ? std::get<0>(data_) : fallback;
    }

private:
    constexpr void check_value() const {
        if (!has_value()) {
            throw BadResultAccess("Result does not contain a value");
        }
    }

    constexpr void check_error() const {
        if (has_value()) {
            throw BadResultAccess("Result does not contain an error");
        }
    }

    std::variant<T, E> data_;
};

/// Result specialization for void success values.
template <class E>
class [[nodiscard]] Result<void, E> {
public:
    /// Type of the success value.
    using value_type = void;
    /// Type of the error value.
    using error_type = E;

    /// Construct a successful empty result.
    constexpr Result() noexcept = default;

    /// Construct from an error alternative.
    constexpr Result(Failure<E> failure) : error_(std::move(failure.error())) {}

    /// True when no error is present.
    [[nodiscard]] constexpr bool has_value() const noexcept { return !error_.has_value(); }

    /// True when no error is present.
    [[nodiscard]] constexpr explicit operator bool() const noexcept { return has_value(); }

    /// Validate success; throws BadResultAccess when an error is present.
    constexpr void value() const { check_value(); }

    /// Access the error value (lvalue).
    [[nodiscard]] constexpr E& error() & {
        check_error();
        return *error_;
    }

    /// Access the error value (const lvalue).
    [[nodiscard]] constexpr const E& error() const& {
        check_error();
        return *error_;
    }

private:
    constexpr void check_value() const {
        if (!has_value()) {
            throw BadResultAccess("Result does not contain a value");
        }
    }

    constexpr void check_error() const {
        if (has_value()) {
            throw BadResultAccess("Result does not contain an error");
        }
    }

    std::optional<E> error_;
};

#endif

} // namespace zephyr
