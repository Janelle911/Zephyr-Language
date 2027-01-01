// ============================================================================
// File: src/support/visitor.hpp
// Purpose: Overload helper for std::visit on std::variant
// ============================================================================
#pragma once

namespace zephyr {

/// Combine several callables into one visitor for std::visit.
template <class... Callables>
struct Overloaded : Callables... {
    using Callables::operator()...;
};

/// Deduction guide for Overloaded.
template <class... Callables>
Overloaded(Callables...) -> Overloaded<Callables...>;

} // namespace zephyr
