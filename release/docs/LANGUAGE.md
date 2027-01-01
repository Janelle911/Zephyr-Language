# Hướng dẫn ngôn ngữ Zephyr

Tài liệu mô tả **tập con Zephyr do compiler hiện tại hỗ trợ**, kèm ví dụ đã
chạy qua `zephyr check` và `zephyr run`. Cú pháp chịu ảnh hưởng của Rust
(`fn`, `let`, `match`, `impl`, pattern) và Python (dễ đọc, expression-oriented).

## 1. Chương trình đầu tiên

```zephyr
fn main() {
    print("Hello, Zephyr!");
}
```

```bash
./build/zephyr run examples/hello.zy   # Hello, Zephyr!
./build/zephyr check examples/hello.zy # OK
```

Entry point là `main`. Mỗi file là một module gồm các item ở top-level.

## 2. Lexical

Comment `// ...`, `/* ... */` (có thể lồng). Identifier bắt đầu bằng chữ/`_`/
Unicode, theo sau là chữ/số/`_`. Keyword:

```
fn let mut struct enum trait impl if else while for in loop match
return break continue true false as async await pub Self self _
```

Literal: `42`, `0xFF`, `0b1010`, `0o77`, `1_000`, `3.14`, `1e5`, `true`,
`false`, `'a'`, `"hello\n"`. Escape: `\n \t \r \0 \\ \" \' \xNN \uNNNN`.

## 3. Kiểu

| Zephyr | Ý nghĩa | Alias |
|---|---|---|
| `i32` / `i64` | số nguyên | `int` |
| `f64` | số thực | `float` |
| `bool`, `string`, `char`, `unit` | cơ bản | `str`, `void` |

Struct/enum tạo named type; generic `<T>` và `Vec<T>` được giữ dạng tên + args.

## 4. Biến và mutation

```zephyr
fn main() {
    let x = 1;
    let y: i32 = 2;
    let mut total = 0;
    total = total + x + y;   // gán lại biến mut
    total += 1;              // compound assignment
}
```

Statement cuối block **không có `;`** là tail expression. Biến `let` thường là
immutable; gán vào biến không `mut` là lỗi trong Rust nhưng hiện compiler vẫn
cho phép (sẽ kiểm tra dần ở bước sau).

## 5. Hàm

```zephyr
fn add(a: i32, b: i32) -> i32 { a + b }
fn noop() {}
pub async fn fetch<T>(url: string) -> string { download(url).await }
```

Generic, `pub`, `async`, `.await` và `as T` đều được hỗ trợ.

## 6. Toán tử

Ưu tiên từ thấp đến cao:

```
= += -= *= /=          (right-assoc)
||  &&  == !=  < > <= >=
|   &   << >>  + -  * / %
-unary: - ! * &        (prefix)
call, index, .field, as, .await   (postfix)
```

Unary có ngữ nghĩa runtime: `-` phủ định, `!` đảo bool, `&` tạo reference,
`*` dereference.

## 7. Điều khiển luồng

### if / else

```zephyr
fn classify(x: i32) -> i32 { if x > 0 { 1 } else { 0 } }
```

`else if` được hỗ trợ; điều kiện phải có kiểu `bool`.
`if let` cũng được hỗ trợ:

```zephyr
if let Some(v) = maybe { print("found"); } else { print("none"); }
```

`&&` và `||` **ngắn mạch**: RHS chỉ được hạ/execute khi cần (HIR/MIR dùng
branch + phi).

### while / loop / break / continue

```zephyr
fn main() {
    let mut i = 0;
    while true {
        i += 1;
        if i == 3 { break; }
    }
    if i == 3 { print("broke"); }
}
```

`break` thoát label exit của loop hiện tại; `continue` nhảy về header.

### for ... in và range

```zephyr
fn sum() -> i32 {
    let mut total = 0;
    for i in 0..5 { total += i; }   // 0,1,2,3,4
    total
}
```

`0..=5` là range bao gồm cả 5. `for value in [1, 2, 3]` duyệt array. `for`
được hạ thành `let mut idx` + `while` + increment (với array dùng
`array_len(arr)` làm bound), nên vẫn dùng được `break`/`continue`.

### match

```zephyr
enum Color { Red, Blue(i32) }
fn label(c: Color) -> string {
    match c {
        Red => "red",
        Blue(v) => if v == 7 { "seven" } else { "blue" },
    }
}
```

Pattern: `_`, literal, identifier binding, `Variant(a, b)`. Với variant có
payload, bindings lấy part theo thứ tự; tag kiểm tra qua field ảo `$tag`.
Guard: `Some(v) if v > 0 => ...` — guard được kiểm tra kiểu `bool` và được
AND với điều kiện pattern.

## 8. Mảng và index

```zephyr
fn main() {
    let a = [10, 20, 30];
    a[1] = 42;
    if a[1] == 42 { print("ok"); }
}
```

Array literal `[...]` và tuple `(1, 2)` đều tạo array value; `a[i]` đọc/ghi
được. Index ngoài phạm vi trả unit.

## 9. Struct và enum

```zephyr
struct Point { x: i32, y: i32 }
enum Color { Red, Blue(i32) }

fn main() {
    let p = Point { x: 1, y: 2 };
    let c = Color::Blue(7);
}
```

Struct literal chỉ nhận identifier bắt đầu bằng chữ hoa để phân biệt với block.
Field access `p.x` được kiểm tra kiểu dựa trên khai báo struct.

## 10. Closure (capture)

```zephyr
fn main() {
    let base = 10;
    let add = |x| x + base;   // capture 'base'
    if add(5) == 15 { print("closure ok"); }
}
```

Compiler thu thập free variable, tạo closure value mang theo captured values,
và hạ thân closure thành một entry inline trong cùng hàm (slot base riêng).

## 11. Trait / impl

```zephyr
trait Draw { fn draw(&self, x: i32) -> i32; }
struct Counter { value: i32 }
impl Draw for Counter {
    fn draw(self: Counter, x: i32) -> i32 { self.value + x }
}
fn main() {
    let c = Counter { value: 7 };
    if c.draw(1) == 8 { print("trait ok"); }
}
```

Method trong `impl Trait for T` mặc định **public** (không cần `pub`); method
trong `impl T` chỉ public khi có `pub`. Phương thức được đăng ký dưới tên nội
bộ `Counter::draw`; lời gọi
`c.draw(...)` được rewrite thành hàm đó với receiver làm đối số đầu. Type
checker kiểm tra impl có đủ method, đúng chữ ký; method có body trong trait
là **default method** nên không bắt buộc implement.

Constructor/static và `Self`:

```zephyr
struct Point { pub x: i32, y: i32 }
impl Point {
    fn new(x: i32, y: i32) -> Self { Point { x: x, y: y } }
    fn twice(self) -> i32 { self.get() + self.get() }
}
fn main() { let p = Point::new(1, 2); }
```

`pub` trên field/method được **enforce**: field private chỉ truy cập được trong
impl của chính type đó; method private tương tự. `self` không cần annotation
type; `Self` trong return type resolve về target impl.

Trait bound, associated type, associated const và operator overloading:

```zephyr
trait Draw { type Item; const MAX: i32 = 5; fn draw(self) -> i32 { 1 } }
impl Draw for Base { type Item = i32; const MAX: i32 = 5; }
fn useit<T: Draw>(value: T) -> i32 { 1 }
let value = Base::MAX;                 // associated const
let sum = a + b;                       // gọi Base::add nếu a là type
```

Class-style inheritance:

```zephyr
class Child extends Base { y: i32 }
impl Child { pub fn sum(self: Child) -> i32 { self.x + self.y } }
```

Field/method của `Base` được tìm qua chain parent; VM dispatch cũng đi lần
lượt `Child`, `Base`, rồi default trait.

Dynamic dispatch với trait object:

```zephyr
let d: dyn Draw = square;
if d.area() == 9 { ... }
```

VM đọc tag concrete của receiver để gọi `Concrete::method`; nếu impl không có
method, fallback sang `Trait::method` (default).

## 12. Builtin

| Nhóm | Hàm |
|---|---|
| I/O | `print(value)` **không xuống hàng**, `println(value)` **xuống hàng** (mọi kiểu), `input() -> string`, `read_file(string) -> string`, `write_file(string, string)` |
| Mạng (HTTP/HTTPS) | `http_get(url: string) -> string`, `http_post(url: string, body: string) -> string` (POSIX socket + OpenSSL) |
| Đồ họa (Canvas / WASM) | `canvas_clear()`, `set_color(r, g, b)`, `draw_rect(x, y, w, h)`, `draw_circle(x, y, r)`, `draw_line(x1, y1, x2, y2)` (no-op trên VM headless; chạy thật trên `runner.html` qua WASM) |
| Math | `abs(i32)`, `min/max(i32,i32)`, `sqrt(f64)`, `pow(f64,i32)`, `floor/ceil/round(f64)`, `sin/cos/tan/exp/ln/fabs(f64)`, `atan2/hypot/min_f64/max_f64(f64,f64)`, `clamp/lerp(f64,f64,f64)`, `is_nan/is_finite(f64)`, `random() -> f64`, `i32(f64)`, `f64(i32)`, `bool(i32)` |
| String | `len`, `to_string(i32)`, `concat`, `contains`, `starts_with`, `ends_with`, `upper`, `lower`, `trim`, `char_at(string,i32)` |
| Array | `array_push([i32], i32) -> [i32]`, `array_len([i32]) -> i32`, `array_push_f64`, `array_get_f64`, `array_set_f64`, `array_len_f64`, `dot`, `reverse_f64` |
| Map | `map_new()`, `map_put`, `map_get`, `map_len`, `map_contains` |
| Kiểm tra | `assert(bool)` (VM ghi `assertion failed` khi sai) |

Kiểu mảng `[T]` (ví dụ `[i32]`, `[f64]`, `[[i32]]`) đã được hỗ trợ đầy đủ trong cả parser và type checker.

## 13. Thư viện chuẩn (`std/`)

Tất cả module nằm trong thư mục `std/` và được viết bằng Zephyr thuần:

| Module | Nội dung chính |
|---|---|
| `std/math.zy` | `abs_i32`, `min_i32`, `max_i32`, `clamp_i32`, `square`, `cube` |
| `std/color.zy` | struct `Color { r, g, b }`, `rgb`, `white`, `black`, `red`, `green`, `blue` |
| `std/graphics.zy` | `clear_screen`, `fill_rect_rgb`, `fill_circle_rgb`, `stroke_line_rgb` |
| `std/vec2.zy` | struct `Vec2 { x, y }`, `vec2`, `zero`, `add`, `sub`, `scale`, `dot`, `len_sq` |
| `std/string.zy` | `is_empty`, `has`, `starts`, `ends`, `join2`, `upper_str`, `lower_str`, `trim_str` |
| `std/map.zy` | `new_map`, `size`, `has`, `get`, `put` |
| `std/array.zy` | `length`, `is_empty`, `push`, `sum`, `max_elem`, `min_elem` |

## 14. Module / Import

```zephyr
mod helper;              // nạp helper.zy với prefix helper::
import math;             // nạp math.zy với prefix math::
from math import add;    // nạp math.zy (chỉ load 1 lần nhờ guard circular/duplicate)
```

## 15. Kiểm tra kiểu bổ sung

- **`match` exhaustiveness check:** compiler báo lỗi nếu `match` trên `enum` hoặc `bool` bị thiếu variant / `true`/`false` và không có nhánh catch-all (`_` hoặc binding).
- **Prelude variants:** `Option` (`Some`/`None`) và `Result` (`Ok`/`Err`) đã được đăng ký sẵn.

## 16. CLI & lỗi

```bash
zephyr run <file.zy>     # chạy trực tiếp trên VM (tự tạo .wasm + runner.html nếu dùng canvas)
zephyr wasm <file.zy>    # xuất <file>.wasm cùng thư mục nguồn
zephyr wat <file.zy>     # xuất <file>.wat cùng thư mục nguồn
zephyr binary <file.zy>  # xuất <file>.s (x86-64 AT&T assembly) cùng thư mục nguồn
zephyr build <file.zy>   # xuất cả .wat, .s và .wasm
zephyr check <file.zy>   # kiểm tra kiểu
zephyr ast <file.zy>     # dump AST
zephyr ir <file.zy>      # dump HIR/MIR/LIR
```

Lỗi kèm `file:line:col`, snippet, caret và gợi ý (Levenshtein):

```text
file.zy:3:9: error: type mismatch: cannot use f64 as i32 - consider an explicit 'as' cast
|   let x: i32 = 1.0;
|           ^
```

## 17. Bản phát hành portable

Gói `dist/zephyr-android-arm64/` chứa sẵn:
- `zephyr` (script wrapper tự thiết lập `LD_LIBRARY_PATH`)
- `zephyr.bin` (bản Release đã `strip`)
- `libc++_shared.so`, `libssl.so.3`, `libcrypto.so.3`
- `README.txt`

Không cần cài C++20 hay CMake để chạy `zephyr run`.

## 18. Giới hạn còn lại

- `build` / `wasm` / `wat` / `binary` phát `.wat`, `.wasm` và `.s` (assembly x86-64 AT&T). Với vòng lặp phức tạp/closure/aggregate, stack discipline WASM chưa bảo đảm 100% — dùng `wasm-validate`, hoặc `run` (VM) là chuẩn thực thi ngữ nghĩa.
- Mutable cell dùng shared pointer trong VM; pass `cell_promotion` trong optimizer đã đưa cell không escape về SSA value.
- Float có runtime `f64` thật trong VM và được emit thật trong WAT (`f64.*`, reinterpret) lẫn x86-64 (`addsd/.../ucomisd`).

Các ví dụ chạy được nằm trong `examples/`. Thiết kế compiler xem `ARCHITECTURE.md`.
