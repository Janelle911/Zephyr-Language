// ============================================================================
// File: src/codegen/builtins.cpp
// Purpose: Built-in functions implemented by the VM
// ============================================================================

#include "vm.hpp"

#include <algorithm>
#include <iostream>
#include <limits>
#include <random>
#include <string>
#include <vector>

#include "../support/format.hpp"
#include "../support/http_client.hpp"
#include "../support/io.hpp"
#include "../support/numeric.hpp"

namespace zephyr::codegen {
namespace {

[[nodiscard]] i64 as_number(const Vm::Value& value) {
    if (value.is_ref && value.cell != nullptr) {
        return as_number(*value.cell);
    }
    return value.is_text ? 0 : value.number;
}

[[nodiscard]] f64 as_float(const Vm::Value& value) {
    if (value.is_ref && value.cell != nullptr) {
        return as_float(*value.cell);
    }
    return value.is_float ? value.real : static_cast<f64>(value.number);
}

[[nodiscard]] std::string as_text(const Vm::Value& value) {
    if (value.is_text) {
        return value.text;
    }
    if (value.is_float) {
        return zephyr::format("{}", value.real);
    }
    return std::to_string(value.number);
}

} // namespace

Vm::Value Vm::builtin(const std::string& name, const std::vector<Value>& arguments) {
    const auto at = [&](usize index) -> Value {
        return index < arguments.size() ? arguments[index] : Value{};
    };
    const auto integer = [&](i64 value) {
        return Value{value, "", false, false, nullptr, {}, nullptr, 0.0, false};
    };
    const auto real = [&](f64 value) {
        return Value{0, "", false, false, nullptr, {}, nullptr, value, true};
    };
    const auto text = [&](std::string value) {
        return Value{0, std::move(value), true, false, nullptr, {}, nullptr, 0.0, false};
    };

    if (name == "http_get") {
        const auto response = HttpClient{}.get(as_text(at(0)));
        return text(response.body);
    }
    if (name == "http_post") {
        const auto response = HttpClient{}.post(as_text(at(0)), as_text(at(1)));
        return text(response.body);
    }
    if (name == "canvas_clear" || name == "set_color" || name == "draw_rect" ||
        name == "draw_circle" || name == "draw_line") {
        // Graphics builtins are provided by the WASM HTML5 Canvas host;
        // in the headless VM interpreter they are safe no-ops.
        return integer(0);
    }
    if (name == "abs") {
        const i64 value = as_number(at(0));
        return integer(value < 0 ? -value : value);
    }
    if (name == "min") {
        return integer(std::min(as_number(at(0)), as_number(at(1))));
    }
    if (name == "max") {
        return integer(std::max(as_number(at(0)), as_number(at(1))));
    }
    if (name == "sqrt") {
        return real(sqrt_f64(as_float(at(0))));
    }
    if (name == "pow") {
        return real(pow_f64(as_float(at(0)), static_cast<i32>(as_number(at(1)))));
    }
    if (name == "floor") {
        return real(floor_f64(as_float(at(0))));
    }
    if (name == "ceil") {
        return real(-floor_f64(-as_float(at(0))));
    }
    if (name == "round") {
        return real(floor_f64(as_float(at(0)) + 0.5));
    }
    if (name == "to_string") {
        return text(zephyr::format("{}", as_number(at(0))));
    }
    if (name == "contains") {
        return integer(as_text(at(0)).find(as_text(at(1))) != std::string::npos ? 1 : 0);
    }
    if (name == "starts_with") {
        const std::string value = as_text(at(0));
        const std::string prefix = as_text(at(1));
        return integer(value.size() >= prefix.size() && value.compare(0, prefix.size(), prefix) == 0
                           ? 1
                           : 0);
    }
    if (name == "ends_with") {
        const std::string value = as_text(at(0));
        const std::string suffix = as_text(at(1));
        return integer(value.size() >= suffix.size() &&
                               value.compare(value.size() - suffix.size(), suffix.size(), suffix) == 0
                           ? 1
                           : 0);
    }
    if (name == "upper" || name == "lower") {
        std::string value = as_text(at(0));
        for (char& character : value) {
            if (name == "upper" && character >= 'a' && character <= 'z') {
                character = static_cast<char>(character - 'a' + 'A');
            } else if (name == "lower" && character >= 'A' && character <= 'Z') {
                character = static_cast<char>(character - 'A' + 'a');
            }
        }
        return text(std::move(value));
    }
    if (name == "trim") {
        const std::string value = as_text(at(0));
        usize begin = 0;
        usize end = value.size();
        while (begin < end && (value[begin] == ' ' || value[begin] == '\t' || value[begin] == '\n')) {
            ++begin;
        }
        while (end > begin &&
               (value[end - 1U] == ' ' || value[end - 1U] == '\t' || value[end - 1U] == '\n')) {
            --end;
        }
        return text(value.substr(begin, end - begin));
    }
    if (name == "concat") {
        return text(as_text(at(0)) + as_text(at(1)));
    }
    if (name == "char_at") {
        const std::string value = as_text(at(0));
        const i64 index = as_number(at(1));
        if (index >= 0 && static_cast<usize>(index) < value.size()) {
            return integer(static_cast<u8>(value[static_cast<usize>(index)]));
        }
        return integer(0);
    }
    if (name == "i32") {
        return integer(static_cast<i64>(as_float(at(0))));
    }
    if (name == "f64") {
        return real(as_float(at(0)));
    }
    if (name == "bool") {
        return integer(as_number(at(0)) != 0 ? 1 : 0);
    }
    if (name == "assert") {
        if (as_number(at(0)) == 0) {
            output_ += "assertion failed\n";
        }
        return Value{};
    }
    if (name == "array_push") {
        Value array = at(0);
        array.elements.push_back(at(1));
        return array;
    }
    if (name == "array_len") {
        return integer(static_cast<i64>(at(0).elements.size()));
    }
    if (name == "input") {
        std::string line;
        std::getline(std::cin, line);
        return text(std::move(line));
    }
    if (name == "read_file") {
        const auto source = read_file(as_text(at(0)));
        return source.has_value() ? text(source.value()) : text("");
    }
    if (name == "write_file") {
        (void)write_file(as_text(at(0)), as_text(at(1)));
        return Value{};
    }
    if (name == "sin") {
        return real(sin_f64(as_float(at(0))));
    }
    if (name == "cos") {
        return real(cos_f64(as_float(at(0))));
    }
    if (name == "tan") {
        return real(tan_f64(as_float(at(0))));
    }
    if (name == "exp") {
        return real(exp_f64(as_float(at(0))));
    }
    if (name == "ln") {
        return real(ln_f64(as_float(at(0))));
    }
    if (name == "atan2") {
        return real(atan2_f64(as_float(at(0)), as_float(at(1))));
    }
    if (name == "clamp") {
        return real(clamp_f64(as_float(at(0)), as_float(at(1)), as_float(at(2))));
    }
    if (name == "hypot") {
        return real(hypot_f64(as_float(at(0)), as_float(at(1))));
    }
    if (name == "fabs") {
        return real(abs_f64(as_float(at(0))));
    }
    if (name == "random") {
        static std::mt19937_64 engine{42U};
        static std::uniform_real_distribution<f64> dist{0.0, 1.0};
        return real(dist(engine));
    }
    if (name == "array_push_f64") {
        Value array = at(0);
        array.elements.push_back(Value{0, "", false, false, nullptr, {}, nullptr, as_float(at(1)),
                                       true});
        return array;
    }
    if (name == "array_get_f64") {
        const Value array = at(0);
        const i64 index = as_number(at(1));
        if (index >= 0 && static_cast<usize>(index) < array.elements.size()) {
            return real(as_float(array.elements[static_cast<usize>(index)]));
        }
        return real(0.0);
    }
    if (name == "array_set_f64") {
        Value array = at(0);
        const i64 index = as_number(at(1));
        if (index >= 0 && static_cast<usize>(index) < array.elements.size()) {
            array.elements[static_cast<usize>(index)] =
                Value{0, "", false, false, nullptr, {}, nullptr, as_float(at(2)), true};
        }
        return array;
    }
    if (name == "dot") {
        const Value lhs = at(0);
        const Value rhs = at(1);
        f64 result = 0.0;
        const usize count = std::min(lhs.elements.size(), rhs.elements.size());
        for (usize index = 0; index < count; ++index) {
            result += as_float(lhs.elements[index]) * as_float(rhs.elements[index]);
        }
        return real(result);
    }
    if (name == "array_len_f64") {
        return integer(static_cast<i64>(at(0).elements.size()));
    }
    if (name == "min_f64") {
        return real(std::min(as_float(at(0)), as_float(at(1))));
    }
    if (name == "max_f64") {
        return real(std::max(as_float(at(0)), as_float(at(1))));
    }
    if (name == "is_nan") {
        const f64 value = as_float(at(0));
        return integer(value != value ? 1 : 0);
    }
    if (name == "is_finite") {
        const f64 value = as_float(at(0));
        return integer(value == value &&
                               value != std::numeric_limits<f64>::infinity() &&
                               value != -std::numeric_limits<f64>::infinity()
                           ? 1
                           : 0);
    }
    if (name == "lerp") {
        const f64 start = as_float(at(0));
        const f64 end = as_float(at(1));
        const f64 amount = as_float(at(2));
        return real(start + (end - start) * amount);
    }
    if (name == "reverse_f64") {
        Value array = at(0);
        std::reverse(array.elements.begin(), array.elements.end());
        return array;
    }
    if (name == "map_new") {
        auto aggregate = std::make_shared<Aggregate>();
        aggregate->tag = "Map";
        aggregate->fields.emplace_back("keys", Value{});
        aggregate->fields.emplace_back("values", Value{});
        return Value{0, "", false, false, nullptr, {}, aggregate, 0.0, false};
    }
    if (name == "map_put" || name == "map_get" || name == "map_len" ||
        name == "map_contains") {
        const Value map_value = at(0);
        std::vector<Value> keys;
        std::vector<Value> values;
        if (map_value.aggregate != nullptr) {
            for (const auto& [field_name, field_value] : map_value.aggregate->fields) {
                if (field_name == "keys") {
                    keys = field_value.elements;
                } else if (field_name == "values") {
                    values = field_value.elements;
                }
            }
        }
        if (name == "map_put") {
            keys.push_back(at(1));
            values.push_back(at(2));
            auto aggregate = std::make_shared<Aggregate>();
            aggregate->tag = "Map";
            aggregate->fields.emplace_back("keys",
                                           Value{0, "", false, false, nullptr, std::move(keys),
                                                 nullptr, 0.0, false});
            aggregate->fields.emplace_back("values",
                                           Value{0, "", false, false, nullptr, std::move(values),
                                                 nullptr, 0.0, false});
            return Value{0, "", false, false, nullptr, {}, aggregate, 0.0, false};
        }
        if (name == "map_len") {
            return integer(static_cast<i64>(keys.size()));
        }
        const i64 key = as_number(at(1));
        for (usize index = 0; index < keys.size() && index < values.size(); ++index) {
            if (as_number(keys[index]) == key) {
                return name == "map_contains" ? integer(1) : values[index];
            }
        }
        return name == "map_contains" ? integer(0) : integer(0);
    }
    return Value{};
}


} // namespace zephyr::codegen
