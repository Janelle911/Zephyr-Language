// ============================================================================
// File: src/cli/args.cpp
// Purpose: Command line parser implementation
// ============================================================================

#include "args.hpp"

#include <algorithm>
#include <array>
#include <string>
#include <vector>

#include "../support/format.hpp"
#include "../support/types.hpp"

namespace zephyr::cli {

std::string_view usage() noexcept {
    return "zephyr - the Zephyr compiler\n"
           "\n"
           "Usage:\n"
           "  zephyr build <file.zy>   emit WAT, x86-64 assembly and WASM\n"
           "  zephyr wasm <file.zy>    emit <file>.wasm next to source\n"
           "  zephyr wat <file.zy>     emit <file>.wat next to source\n"
           "  zephyr binary <file.zy>  emit <file>.s assembly next to source\n"
           "  zephyr check <file.zy>   type check only\n"
           "  zephyr run <file.zy>     compile and interpret\n"
           "  zephyr ast <file.zy>     dump the AST\n"
           "  zephyr ir <file.zy>      dump HIR/MIR/LIR\n"
           "  zephyr --help            show this message\n";
}

Result<CliOptions, std::string> parse_args(std::span<const std::string_view> arguments) {
    if (arguments.size() <= 1U || arguments[1] == "--help" || arguments[1] == "-h" ||
        arguments[1] == "help") {
        CliOptions options;
        options.help = true;
        return options;
    }

    constexpr std::array<std::string_view, 8> commands = {
        "build", "wasm", "wat", "binary", "check", "run", "ast", "ir"};
    const std::string_view command = arguments[1];
    if (std::find(commands.begin(), commands.end(), command) == commands.end()) {
        return err(zephyr::format("unknown command '{}'", command));
    }
    if (arguments.size() < 3U) {
        return err(zephyr::format("command '{}' needs an input file", command));
    }

    CliOptions options;
    options.command = std::string{command};
    options.file = std::string{arguments[2]};
    for (usize index = 3U; index < arguments.size(); ++index) {
        if (arguments[index] == "--help" || arguments[index] == "-h") {
            options.help = true;
        } else {
            return err(zephyr::format("unexpected argument '{}'", arguments[index]));
        }
    }
    return options;
}

} // namespace zephyr::cli
