# Zephyr

Trình biên dịch C++20 cho ngôn ngữ `Zephyr` (cú pháp lai Rust/Python). Toàn bộ
pipeline được viết bằng C++20

## Build

```bash
cmake -B build -DCMAKE_CXX_STANDARD=20 \
  -DCMAKE_CXX_FLAGS="-Wall -Wextra -Wpedantic -Werror"
cmake --build build
ctest --test-dir build --output-on-failure
```

## Sử dụng

```bash
./build/zephyr run examples/hello.zy     # in: Hello, Zephyr!
./build/zephyr check examples/hello.zy   # in: OK
./build/zephyr ast examples/hello.zy     # dump AST
./build/zephyr ir examples/hello.zy      # dump HIR/MIR/LIR
./build/zephyr build examples/hello.zy   # tạo hello.wat và hello.s
./build/zephyr --help
```

`build` tạo `.wat` (text), `.wasm` (binary tự encode) và `.s` (assembly AT&T kèm
runtime `print_value` tự-contained). `run` dùng interpreter LIR nội bộ nên không
cần process/tool ngoài — phù hợp với môi trường không cho phép gọi `std::system`
(nằm trong `<cstdlib>` bị cấm).

## Học ngôn ngữ

Xem [`docs/LANGUAGE.md`](docs/LANGUAGE.md) — hướng dẫn + reference đầy đủ về
cú pháp, kiểu, toán tử, control flow, builtin và các giới hạn hiện tại.

## Ngôn ngữ Zephyr (tóm tắt tập con được hỗ trợ)

- OOP đầy đủ hơn: visibility enforce, `class extends`, `Self`, constructor,
  static method, trait bound `T: Draw`, associated type/const, operator
  overloading, trait default method, `dyn Trait` dispatch; checker enforce chữ ký.
- `let` / `let mut`, gán lại, compound assign, `if`/`else`, `while`, `loop`,
  `for x in 0..n`, `break`/`continue`, `match` với pattern + variant binding.
- Literal: int (hex `0x`, bin `0b`, oct `0o`, `_` separator), float (runtime `f64`
  thật + `as` cast), string với escape `\n \t \r \xNN \uNNNN`, char, bool;
  array `[1,2,3]` + `a[i]`.
- Toán tử Pratt đầy đủ + unary `- ! & *`; closure capture `|x| x + base`,
  `await`, cast `as`, struct literal, enum variant.
- Unicode identifier (UTF-8 hand-written decoder).
- Builtin: `print(value)` nhận mọi kiểu, `len(string)` và các hàm math/string/array/map.

Ví dụ chạy được: `examples/hello.zy`, `arithmetic.zy`, `if_expr.zy`,
`match.zy`, `for_loop.zy`, `array.zy`, `struct_enum.zy`, `closure_method.zy`,
`float.zy`, `oop.zy`, `trait_dyn.zy`, `builtins.zy`, `modern_syntax.zy`,
`oop_full.zy`.

Built-in: `print/input/read_file/write_file`, math (`abs/min/max/sqrt/pow/
floor/ceil/round`, convert), string (`len/concat/contains/starts_with/
ends_with/upper/lower/trim/char_at`), array (`array_push/array_len`), Map
(`map_new/put/get/len/contains`), `assert`. Cú pháp: `if let`, `for .. in`
range hoặc array, `match` guard, `&&`/`||` ngắn mạch.

Ví dụ:

```zephyr
fn add(a: i32, b: i32) -> i32 { a + b }

fn main() {
    let x = add(1, 2);
    print("sum is ready");
}
```

## Cấu trúc

```
src/
  support/     types, Result, format, io, arena, numeric, diagnostic, visitor
  lexer/       token.hpp, lexer.hpp/.cpp
  ast/         ast.hpp (variant), pretty.hpp/.cpp
  parser/      parser.hpp/.cpp, expr.cpp (Pratt)
  typecheck/   types, unifier (HM + occurs check), infer (suggestion engine)
  ir/          hir, mir (SSA), lir, dump
  optimize/    pass manager + 5 passes
  codegen/     VM, WAT, x86-64, linear-scan regalloc
  cli/         args.hpp/.cpp (tự implement), main.cpp
tests/         harness + unit + integration (ctest)
```

Xem `ARCHITECTURE.md` cho chi tiết thiết kế và các giới hạn hiện tại.

## Tuân thủ ràng buộc

- Không `#include` header `<c*>` hay header C (`*.h`), trừ 2 shim local
  `<http>` / `<https>` do chính project cung cấp trong `include/`.
- Không `printf`/`malloc`/`memcpy`/`strlen`/`sqrt`/`pow`/`std::system`/`std::abort`.
- Dùng `std::format`, `std::string_view`, `std::span`, `std::variant` +
  `std::visit`, `std::optional`/`Result`, smart pointer.
- Mọi public API có comment Doxygen; mỗi file ≤ 500 dòng; không
  `using namespace std;` trong header; zero warning với `-Werror`.
