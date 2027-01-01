// ============================================================================
// File: src/compiler.cpp
// Purpose: Pipeline driver implementation
// ============================================================================

#include "compiler.hpp"

#include <algorithm>
#include <filesystem>
#include <string>
#include <unordered_set>
#include <utility>
#include <vector>

#include "lexer/lexer.hpp"
#include "parser/parser.hpp"
#include "support/io.hpp"

namespace zephyr {
namespace {

[[nodiscard]] ast::Module parse_source(SourceManager& sources, DiagnosticBag& diagnostics,
                                       std::string_view source, std::string_view name) {
    const FileId file = sources.add(std::string{name}, std::string{source});
    lexer::Lexer lexer{sources, file};
    const auto tokens = lexer.tokenize(diagnostics);
    parser::Parser parser{tokens, file, diagnostics};
    return parser.parse_module().value_or(ast::Module{});
}

void prefix_module(ast::Module& module, std::string_view prefix) {
    const std::string p{prefix};
    for (ast::Item& item : module.items) {
        if (auto* fn = std::get_if<ast::FnItem>(&item.node)) {
            fn->name = p + "::" + fn->name;
        } else if (auto* structure = std::get_if<ast::StructItem>(&item.node)) {
            structure->name = p + "::" + structure->name;
        } else if (auto* enumeration = std::get_if<ast::EnumItem>(&item.node)) {
            enumeration->name = p + "::" + enumeration->name;
        } else if (auto* trait = std::get_if<ast::TraitItem>(&item.node)) {
            trait->name = p + "::" + trait->name;
        } else if (auto* implementation = std::get_if<ast::ImplItem>(&item.node)) {
            implementation->target = p + "::" + implementation->target;
        }
    }
}

[[nodiscard]] std::filesystem::path module_path_from_parts(
    const std::filesystem::path& directory, const std::vector<std::string>& parts) {
    std::filesystem::path result = directory;
    for (const std::string& part : parts) {
        result /= part;
    }
    result += ".zy";
    return result;
}

[[nodiscard]] std::string join_module_parts(const std::vector<std::string>& parts) {
    std::string result;
    for (usize i = 0; i < parts.size(); ++i) {
        if (i > 0) {
            result += "::";
        }
        result += parts[i];
    }
    return result;
}

void merge_file_modules(SourceManager& sources, DiagnosticBag& diagnostics, ast::Module& module,
                        const std::filesystem::path& directory,
                        std::unordered_set<std::string>& loaded) {
    auto load_one = [&](const std::filesystem::path& child_path, const std::string& prefix,
                        Span span, std::vector<ast::Item>& out) {
        const std::string key = child_path.lexically_normal().string();
        if (loaded.contains(key)) {
            return;
        }
        const auto source = read_file(child_path.string());
        if (!source.has_value()) {
            diagnostics.error(0U, span, "cannot open module file '" + child_path.string() + "'");
            return;
        }
        loaded.insert(key);
        ast::Module child = parse_source(sources, diagnostics, source.value(), child_path.string());
        merge_file_modules(sources, diagnostics, child,
                           child_path.parent_path().empty() ? directory : child_path.parent_path(),
                           loaded);
        prefix_module(child, prefix);
        for (ast::Item& child_item : child.items) {
            out.push_back(std::move(child_item));
        }
    };

    std::vector<ast::Item> merged;
    for (ast::Item& item : module.items) {
        if (const auto* marker = std::get_if<ast::ModItem>(&item.node)) {
            load_one(directory / (marker->name + ".zy"), marker->name, item.span, merged);
            continue;
        }
        if (const auto* import_item = std::get_if<ast::ImportItem>(&item.node)) {
            if (!import_item->path.empty()) {
                const std::string prefix = join_module_parts(import_item->path);
                load_one(module_path_from_parts(directory, import_item->path), prefix, item.span,
                         merged);
            }
            merged.push_back(std::move(item));
            continue;
        }
        if (const auto* from_item = std::get_if<ast::FromItem>(&item.node)) {
            if (!from_item->path.empty()) {
                const std::string prefix = join_module_parts(from_item->path);
                load_one(module_path_from_parts(directory, from_item->path), prefix, item.span,
                         merged);
            }
            merged.push_back(std::move(item));
            continue;
        }
        merged.push_back(std::move(item));
    }
    module.items = std::move(merged);
}

[[nodiscard]] CompileResult compile_module(SourceManager& sources, DiagnosticBag& diagnostics,
                                           ast::Module module, FileId file) {
    CompileResult result;
    result.ast_module = std::move(module);
    typecheck::TypeChecker checker{sources, file, diagnostics};
    result.typed = checker.check(result.ast_module);
    if (diagnostics.has_errors()) {
        return result;
    }
    result.hir = ir::lower_to_hir(result.ast_module, result.typed);
    result.mir = ir::lower_to_mir(result.hir);
    result.lir = ir::lower_to_lir(result.mir);
    result.ok = true;
    return result;
}

} // namespace

CompileResult Compiler::compile_source(std::string_view source, std::string_view name) {
    CompileResult result;
    diagnostics.clear();
    const FileId file = sources.add(std::string{name}, std::string{source});
    lexer::Lexer lexer{sources, file};
    const auto tokens = lexer.tokenize(diagnostics);
    parser::Parser parser{tokens, file, diagnostics};
    result.ast_module = parser.parse_module().value_or(ast::Module{});
    result = compile_module(sources, diagnostics, std::move(result.ast_module), file);
    return result;
}

CompileResult Compiler::compile_file(std::string_view path) {
    CompileResult result;
    diagnostics.clear();
    const auto source = read_file(path);
    if (!source.has_value()) {
        diagnostics.error(sources.add(std::string{path}, ""), Span{}, source.error().message);
        return result;
    }
    const FileId file = sources.add(std::string{path}, source.value());
    const std::filesystem::path file_path{std::string{path}};
    const std::filesystem::path directory = file_path.parent_path().empty()
                                                ? std::filesystem::path{"."}
                                                : file_path.parent_path();
    ast::Module module;
    {
        lexer::Lexer lexer{sources, file};
        const auto tokens = lexer.tokenize(diagnostics);
        parser::Parser parser{tokens, file, diagnostics};
        module = parser.parse_module().value_or(ast::Module{});
    }
    std::unordered_set<std::string> loaded;
    loaded.insert(file_path.lexically_normal().string());
    merge_file_modules(sources, diagnostics, module, directory, loaded);
    result = compile_module(sources, diagnostics, std::move(module), file);
    return result;
}

} // namespace zephyr
