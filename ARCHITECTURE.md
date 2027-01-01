# Kiến trúc Zephyr

## Pipeline

```
.zy → Lexer → Token stream → Parser → AST → Type Checker → Typed AST
    → HIR → MIR (SSA) → [Optimizer] → LIR → Codegen → WAT / x86-64 / VM
```

`Compiler` (`src/compiler.hpp`) sở hữu `SourceManager` và `DiagnosticBag`, điều
phối toàn bộ pipeline. Mọi stage đều nhận span gốc nên lỗi luôn kèm
`file:line:col` + snippet + caret + gợi ý.

## 1. Lexer (`src/lexer/`)

Hand-written, không dùng `<regex>`. UTF-8 decoder tự viết (không `<cctype>`),
identifier Unicode. Number parser hỗ trợ hex/bin/oct và digit separator.
String/char escape được decode lại bằng `unescape()` / `unescape_char()`.
Comment `//` và `/* */` có nested. Mọi token giữ `Span{offset,length,line,col}`.

## 2. AST (`src/ast/`)

Immutable-style: `std::variant` + `std::visit` (`Overloaded` helper ở
`src/support/visitor.hpp`), **không virtual**. Con trỏ con dùng `unique_ptr`;
`tagged id` (`ExprId`) cho phép type checker lưu type theo node mà không sửa AST.
Pretty printer là visitor riêng.

## 3. Parser (`src/parser/`)

Recursive descent + Pratt expression parser. Precedence 1..11, assignment
right-assoc. Error recovery qua `synchronize()` tới `;`/`}`/item keyword.
Statement cuối block không có `;` trở thành tail expression (giống Rust).
`await` là keyword nên `.await` và `expr.await` đều được xử lý riêng.

## 4. Type Checker (`src/typecheck/`)

Hindley-Milner-style: `Type` variant-like struct, `Unifier` với substitution
map + occurs check. `Result<void, TypeError>` (fallback C++20 / alias
`std::expected` C++23). Inference gán type cho từng `ExprId`; function signature
được đăng ký global, generic params là inference variable. Suggestion engine
dùng Levenshtein ≤ 2 trên binding scope.

## 5. IR (`src/ir/`)

- **HIR**: cây expression gần AST, có metadata `typecheck::Type` + `Span`.
- **MIR**: SSA, flat instruction list với `MirLabel`; mọi `result` là value id
  duy nhất (0 reserved = no result). `if` merge dùng `MirPhi` với cặp
  `(value, predecessor label)`.
- **LIR**: machine giả stack + virtual slot; jump target là instruction index
  được patch sau khi hạ MIR. Phi được hiện thực bằng `Load`+`Store` trên cạnh
  (incoming edge) trước lệnh `Jump`.

## 6. Optimizer (`src/optimize/`)

`PassManager` sắp xếp topological theo `dependencies`, phát hiện cycle và
dependency không tồn tại bằng `InternalError`. Pipeline mặc định:

```
constant_fold → cse → inline → licm → dce
```

- constant folding: gộp `MirBinary(const,const)` (có chia 0 guard).
- CSE: reset map tại label/jump/branch, reuse computation trong cùng block.
- inline: clone function ≤12 instrs, không control flow, remap value id.
- LICM: đưa binary invariant ra ngay sau label của loop header.
- DCE: fixpoint xóa SSA resultunused + xóa code sau terminator.

## 7. Codegen (`src/codegen/`)

- **WAT**: `(module ...)` với local declaration, `i64.*`, `call $print`.
- **x86-64**: AT&T, prologue/epilogue, stack evaluation, `linear_scan()` gán
  8 register `rcx/rdx/rsi/rdi/r8/r9/r10/r11`, slot vượt quá bị spill ra frame.
- **VM**: interpreter LIR, value = `{i64, string}`, step limit 1,000,000. Đây là
  cách `zephyr run` thực thi mà không gọi process ngoài.

## 8. CLI (`src/cli/`)

Arg parser tự viết với `std::span<const string_view>`. Năm subcommand:
`build`, `check`, `run`, `ast`, `ir`. File I/O qua `support/io.hpp`.

## Giới hạn đã biết

(WASM binary chưa bảo đảm validate cho mọi vòng lặp phức tạp; dùng
`wasm-validate`. `zephyr run`/VM là chuẩn thực thi.)

- Biến `let mut` được hạ thành mutable cell (`MirAlloc`/`MirLoadCell`/
  `MirStoreCell`, VM `shared_ptr<Value>`), nên gán lại trong loop chạy đúng.
  Các binding immutable vẫn giữ SSA value id.
- `for .. in` được desugar trong HIR thành `let mut idx` + `while` + increment;
  `break`/`continue` là jump tới exit/header label của loop stack.
- Closure capture dùng free-variable analysis, inline entry trong cùng function
  và slot base riêng; method `impl` được mangle thành `Type::method`.
- `build` phát thêm `.wasm` nhị phân (`src/codegen/wasm_binary.cpp`, LEB128 +
  section type/import/function/export/code). Structured control flow sinh
  `block`, `if/else`, `br` (`src/codegen/wasm_control.cpp`); opcode i64/i32 đúng;
  đã validate bằng `wasm-validate`. Float dùng reinterpret giữa i64 slot và
  f64. Chạy thật dùng VM.
- x86 emitter sinh sẵn `print_value` trong cùng file assembly (syscall Linux),
  không cần runtime ngoài; float dùng SSE `addsd/.../ucomisd`.
- Optimizer có pass `cell_promotion` đưa cell không escape về SSA value.
- `<http>`/`<https>` là shim project-local, trả status 501 (transport không
  được hiện thực — đúng yêu cầu "header tự định nghĩa, giả định có sẵn").
