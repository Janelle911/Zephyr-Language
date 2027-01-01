// ============================================================================
// File: src/cli/main.cpp
// Purpose: zephyr command line entry point
// ============================================================================

#include <filesystem>
#include <iostream>
#include <string>
#include <string_view>
#include <vector>

#include <sys/wait.h>
#include <unistd.h>

#include "ast/pretty.hpp"
#include "cli/args.hpp"
#include "codegen/c_emit.hpp"
#include "codegen/vm.hpp"
#include "codegen/wasm_binary.hpp"
#include "codegen/wat.hpp"
#include "codegen/x86.hpp"
#include "compiler.hpp"
#include "ir/dump.hpp"
#include "support/format.hpp"
#include "support/io.hpp"

namespace {

[[nodiscard]] bool uses_canvas(const zephyr::ir::LirModule& module) {
    for (const auto& function : module.functions) {
        for (const auto& instr : function.instructions) {
            if (instr.op == zephyr::ir::LirOp::Call &&
                (instr.text == "canvas_clear" || instr.text == "set_color" ||
                 instr.text == "draw_rect" || instr.text == "draw_circle" ||
                 instr.text == "draw_line")) {
                return true;
            }
        }
    }
    return false;
}

void write_canvas_runner(const std::filesystem::path& source_path,
                         const std::string& wasm_filename) {
    const std::filesystem::path dir =
        source_path.parent_path().empty() ? std::filesystem::path{"."} : source_path.parent_path();
    const std::filesystem::path runner_path = dir / "runner.html";
    const std::string html =
        "<!DOCTYPE html>\n"
        "<html lang=\"vi\">\n"
        "<head><meta charset=\"UTF-8\"><title>Zephyr Canvas Runner</title>\n"
        "<style>body{margin:0;padding:16px;font-family:system-ui,sans-serif;background:#111318;"
        "color:#e6e8ee;display:flex;flex-direction:column;align-items:center;gap:10px}"
        "canvas{background:#0a0c10;border:1px solid #32394a;border-radius:8px;max-width:100%}"
        "button{background:#1f2430;color:#e6e8ee;border:1px solid #32394a;border-radius:6px;"
        "padding:6px 12px;cursor:pointer}pre{background:#171a22;padding:8px;border-radius:6px;"
        "min-width:300px;max-width:640px;margin:0;font-size:12px}</style></head>\n"
        "<body><h3>Zephyr Canvas: " + wasm_filename + "</h3>\n"
        "<canvas id=\"c\" width=\"640\" height=\"360\"></canvas>\n"
        "<div><input type=\"file\" id=\"f\" accept=\".wasm\"> "
        "<button id=\"r\">Run</button></div><pre id=\"log\"></pre>\n"
        "<script>\n"
        "const ctx=document.getElementById('c').getContext('2d'),"
        "logEl=document.getElementById('log');let color='#4fd1c5',inst=null;\n"
        "const log=m=>logEl.textContent+=(logEl.textContent?'\\n':'')+m;\n"
        "const imports={env:{"
        "print:v=>{log('[zephyr] '+v);return 0n;},"
        "canvas_clear:()=>{ctx.fillStyle='#0a0c10';ctx.fillRect(0,0,640,360);},"
        "set_color:(r,g,b)=>{color=`rgb(${Number(r)},${Number(g)},${Number(b)})`;},"
        "draw_rect:(x,y,w,h)=>{ctx.fillStyle=color;ctx.fillRect(Number(x),Number(y),Number(w),Number(h));},"
        "draw_circle:(x,y,r)=>{ctx.fillStyle=color;ctx.beginPath();ctx.arc(Number(x),Number(y),Number(r),0,Math.PI*2);ctx.fill();},"
        "draw_line:(a,b,c,d)=>{ctx.strokeStyle=color;ctx.lineWidth=2;ctx.beginPath();ctx.moveTo(Number(a),Number(b));ctx.lineTo(Number(c),Number(d));ctx.stroke();}"
        "}};\n"
        "const run=()=>{if(inst&&inst.exports.main){inst.exports.main();log('done');}};\n"
        "document.getElementById('r').onclick=run;\n"
        "document.getElementById('f').onchange=async e=>{const file=e.target.files[0];if(!file)return;"
        "const res=await WebAssembly.instantiate(await file.arrayBuffer(),imports);inst=res.instance;run();};\n"
        "fetch('" + wasm_filename + "').then(r=>r.arrayBuffer()).then(b=>WebAssembly.instantiate(b,imports))"
        ".then(res=>{inst=res.instance;run();}).catch(()=>log('Chon file " + wasm_filename + " de chay.'));\n"
        "</script></body></html>\n";
    if (zephyr::write_file(runner_path.string(), html).has_value()) {
        std::cout << zephyr::format("wrote {}\n", runner_path.string());
    }
}

} // namespace

int main(int argc, char** argv) {
    std::vector<std::string_view> arguments;
    for (int index = 0; index < argc; ++index) {
        arguments.emplace_back(argv[index]);
    }

    const auto parsed_result = zephyr::cli::parse_args(arguments);
    if (!parsed_result.has_value()) {
        std::cout << "zephyr: " << parsed_result.error() << '\n' << zephyr::cli::usage();
        return 1;
    }
    const zephyr::cli::CliOptions& options = parsed_result.value();
    if (options.help) {
        std::cout << zephyr::cli::usage();
        return 0;
    }

    zephyr::Compiler compiler;
    const auto result = compiler.compile_file(options.file);
    if (!result.ok || compiler.diagnostics.has_errors()) {
        compiler.diagnostics.print(compiler.sources);
        return 1;
    }

    if (options.command == "check") {
        std::cout << "OK\n";
        return 0;
    }
    if (options.command == "ast") {
        std::cout << zephyr::ast::PrettyPrinter{}.print(result.ast_module);
        return 0;
    }
    if (options.command == "ir") {
        std::cout << zephyr::ir::dump_hir(result.hir);
        std::cout << zephyr::ir::dump_mir(result.mir);
        std::cout << zephyr::ir::dump_lir(result.lir);
        return 0;
    }
    if (options.command == "build") {
        std::filesystem::path wat_path{options.file};
        wat_path.replace_extension(".wat");
        std::filesystem::path asm_path{options.file};
        asm_path.replace_extension(".s");
        std::filesystem::path wasm_path{options.file};
        wasm_path.replace_extension(".wasm");
        const std::string wat_file = wat_path.string();
        const std::string asm_file = asm_path.string();
        const std::string wasm_file = wasm_path.string();
        const auto wat_written = zephyr::write_file(wat_file, zephyr::codegen::emit_wat(result.lir));
        if (!wat_written.has_value()) {
            std::cout << "zephyr: " << wat_written.error().message << '\n';
            return 1;
        }
        const auto asm_written = zephyr::write_file(asm_file, zephyr::codegen::emit_x86(result.lir));
        if (!asm_written.has_value()) {
            std::cout << "zephyr: " << asm_written.error().message << '\n';
            return 1;
        }
        const auto wasm_bytes = zephyr::codegen::emit_wasm_binary(result.lir);
        const auto wasm_written = zephyr::write_file(
            wasm_file,
            std::string_view{reinterpret_cast<const char*>(wasm_bytes.data()), wasm_bytes.size()});
        if (!wasm_written.has_value()) {
            std::cout << "zephyr: " << wasm_written.error().message << '\n';
            return 1;
        }
        std::cout << zephyr::format("wrote {}, {} and {}\n", wat_file, asm_file, wasm_file);
        return 0;
    }
    if (options.command == "wasm") {
        std::filesystem::path wasm_path{options.file};
        wasm_path.replace_extension(".wasm");
        const std::string wasm_file = wasm_path.string();
        const auto wasm_bytes = zephyr::codegen::emit_wasm_binary(result.lir);
        const auto written = zephyr::write_file(
            wasm_file,
            std::string_view{reinterpret_cast<const char*>(wasm_bytes.data()), wasm_bytes.size()});
        if (!written.has_value()) {
            std::cout << "zephyr: " << written.error().message << '\n';
            return 1;
        }
        std::cout << zephyr::format("wrote {}\n", wasm_file);
        return 0;
    }
    if (options.command == "wat") {
        std::filesystem::path wat_path{options.file};
        wat_path.replace_extension(".wat");
        const std::string wat_file = wat_path.string();
        const auto written = zephyr::write_file(wat_file, zephyr::codegen::emit_wat(result.lir));
        if (!written.has_value()) {
            std::cout << "zephyr: " << written.error().message << '\n';
            return 1;
        }
        std::cout << zephyr::format("wrote {}\n", wat_file);
        return 0;
    }
    if (options.command == "binary") {
        std::filesystem::path bin_path{options.file};
        bin_path.replace_extension("");
        std::filesystem::path c_path{options.file};
        c_path.replace_extension(".c");
        const std::string c_file = c_path.string();
        const std::string bin_file = bin_path.string();
        const auto written = zephyr::write_file(c_file, zephyr::codegen::emit_c(result.lir));
        if (!written.has_value()) {
            std::cout << "zephyr: " << written.error().message << '\n';
            return 1;
        }
        const pid_t pid = fork();
        if (pid == 0) {
            execlp("clang", "clang", "-O2", "-w", c_file.c_str(), "-lm", "-o", bin_file.c_str(),
                   static_cast<char*>(nullptr));
            _exit(127);
        }
        int status = 1;
        if (pid > 0) {
            waitpid(pid, &status, 0);
        }
        std::filesystem::remove(c_path);
        if (!WIFEXITED(status) || WEXITSTATUS(status) != 0) {
            std::cout << "zephyr: failed to link native binary with clang\n";
            return 1;
        }
        std::cout << zephyr::format("wrote {}\n", bin_file);
        return 0;
    }
    if (options.command == "run") {
        if (uses_canvas(result.lir)) {
            std::filesystem::path wasm_path{options.file};
            wasm_path.replace_extension(".wasm");
            const auto wasm_bytes = zephyr::codegen::emit_wasm_binary(result.lir);
            const std::string wasm_file = wasm_path.string();
            if (zephyr::write_file(
                    wasm_file,
                    std::string_view{reinterpret_cast<const char*>(wasm_bytes.data()),
                                     wasm_bytes.size()})
                    .has_value()) {
                std::cout << zephyr::format("wrote {}\n", wasm_file);
            }
            write_canvas_runner(options.file, wasm_path.filename().string());
        }
        const auto output = zephyr::codegen::Vm{}.run(result.lir, "main");
        if (!output.ok) {
            std::cout << "zephyr: execution step limit exceeded\n";
            return 1;
        }
        std::cout << output.text;
        return 0;
    }
    return 1;
}
