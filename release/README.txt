Zephyr Portable Release (Android ARM64)
========================================

Gói này đã bao gồm sẵn `zephyr.bin` và `libc++_shared.so`.
Không cần cài C++20 hay CMake.

Cách dùng:
  ./zephyr run <file.zy>     # chạy trực tiếp (tự tạo runner.html + .wasm nếu dùng canvas)
  ./zephyr wasm <file.zy>    # xuất <file>.wasm cùng thư mục
  ./zephyr wat <file.zy>     # xuất <file>.wat cùng thư mục
  ./zephyr binary <file.zy>  # xuất <file>.s cùng thư mục
  ./zephyr build <file.zy>   # xuất cả .wat, .s và .wasm
  ./zephyr check <file.zy>   # kiểm tra kiểu
