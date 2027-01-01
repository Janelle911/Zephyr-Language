cmake_minimum_required(VERSION 3.20)

project(zephyr VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_library(zephyr_support INTERFACE)
target_include_directories(zephyr_support INTERFACE
    "${CMAKE_CURRENT_SOURCE_DIR}/include"
    "${CMAKE_CURRENT_SOURCE_DIR}/src"
)
target_link_libraries(zephyr_support INTERFACE ssl crypto)

if(MSVC)
    target_compile_options(zephyr_support INTERFACE /W4 /WX /permissive-)
else()
    target_compile_options(zephyr_support INTERFACE -Wall -Wextra -Wpedantic -Werror)
endif()

enable_testing()

add_executable(support_smoke tests/support_smoke.cpp)
target_link_libraries(support_smoke PRIVATE zephyr_support)
add_test(NAME support_smoke COMMAND support_smoke)

add_executable(lexer_test src/lexer/lexer.cpp tests/lexer_test.cpp)
target_link_libraries(lexer_test PRIVATE zephyr_support)
add_test(NAME lexer_test COMMAND lexer_test)

add_executable(ast_test src/ast/pretty.cpp tests/ast_test.cpp)
target_link_libraries(ast_test PRIVATE zephyr_support)
add_test(NAME ast_test COMMAND ast_test)

add_executable(parser_test
    src/lexer/lexer.cpp src/parser/parser.cpp src/parser/expr.cpp
    src/ast/pretty.cpp tests/parser_test.cpp)
target_link_libraries(parser_test PRIVATE zephyr_support)
add_test(NAME parser_test COMMAND parser_test)

add_executable(typecheck_test
    src/lexer/lexer.cpp src/parser/parser.cpp src/parser/expr.cpp
    src/typecheck/types.cpp src/typecheck/unify.cpp src/typecheck/infer.cpp
    src/typecheck/infer_expr.cpp
    src/typecheck/infer_stmt.cpp
    src/typecheck/infer_call.cpp
    tests/typecheck_test.cpp)
target_link_libraries(typecheck_test PRIVATE zephyr_support)
add_test(NAME typecheck_test COMMAND typecheck_test)

add_executable(ir_test
    src/lexer/lexer.cpp src/parser/parser.cpp src/parser/expr.cpp
    src/typecheck/types.cpp src/typecheck/unify.cpp src/typecheck/infer.cpp
    src/typecheck/infer_expr.cpp
    src/typecheck/infer_stmt.cpp
    src/typecheck/infer_call.cpp
    src/ir/hir.cpp
    src/ir/hir_expr.cpp
    src/ir/freevars.cpp src/ir/mir.cpp src/ir/lir.cpp tests/ir_test.cpp)
target_link_libraries(ir_test PRIVATE zephyr_support)
add_test(NAME ir_test COMMAND ir_test)

add_executable(optimize_test
    src/lexer/lexer.cpp src/parser/parser.cpp src/parser/expr.cpp
    src/typecheck/types.cpp src/typecheck/unify.cpp src/typecheck/infer.cpp
    src/typecheck/infer_expr.cpp
    src/typecheck/infer_stmt.cpp
    src/typecheck/infer_call.cpp
    src/ir/hir.cpp
    src/ir/hir_expr.cpp
    src/ir/freevars.cpp src/ir/mir.cpp src/ir/lir.cpp
    src/optimize/passes.cpp src/optimize/manager.cpp tests/optimize_test.cpp)
target_link_libraries(optimize_test PRIVATE zephyr_support)
add_test(NAME optimize_test COMMAND optimize_test)

add_executable(codegen_test
    src/lexer/lexer.cpp src/parser/parser.cpp src/parser/expr.cpp
    src/typecheck/types.cpp src/typecheck/unify.cpp src/typecheck/infer.cpp
    src/typecheck/infer_expr.cpp
    src/typecheck/infer_stmt.cpp
    src/typecheck/infer_call.cpp
    src/ir/hir.cpp
    src/ir/hir_expr.cpp
    src/ir/freevars.cpp src/ir/mir.cpp src/ir/lir.cpp
    src/codegen/regalloc.cpp src/codegen/vm.cpp
    src/codegen/builtins.cpp src/codegen/wat.cpp
    src/codegen/wasm_binary.cpp
    src/codegen/wasm_control.cpp src/codegen/x86.cpp
    tests/codegen_test.cpp)
target_link_libraries(codegen_test PRIVATE zephyr_support)
add_test(NAME codegen_test COMMAND codegen_test)

set(ZEPHYR_SOURCES
    src/lexer/lexer.cpp
    src/parser/parser.cpp
    src/parser/expr.cpp
    src/ast/pretty.cpp
    src/typecheck/types.cpp
    src/typecheck/unify.cpp
    src/typecheck/infer.cpp
    src/typecheck/infer_expr.cpp
    src/typecheck/infer_stmt.cpp
    src/typecheck/infer_call.cpp
    src/ir/hir.cpp
    src/ir/hir_expr.cpp
    src/ir/freevars.cpp
    src/ir/mir.cpp
    src/ir/lir.cpp
    src/ir/dump.cpp
    src/optimize/passes.cpp
    src/optimize/manager.cpp
    src/codegen/regalloc.cpp
    src/codegen/vm.cpp
    src/codegen/builtins.cpp
    src/codegen/wat.cpp
    src/codegen/wasm_binary.cpp
    src/codegen/wasm_control.cpp
    src/codegen/x86.cpp
    src/cli/args.cpp
    src/compiler.cpp
)

add_executable(zephyr src/cli/main.cpp ${ZEPHYR_SOURCES})
target_link_libraries(zephyr PRIVATE zephyr_support)

add_test(NAME cli_hello COMMAND zephyr run ${CMAKE_CURRENT_SOURCE_DIR}/examples/hello.zy)
set_tests_properties(cli_hello PROPERTIES PASS_REGULAR_EXPRESSION "Hello, Zephyr!")

add_test(NAME cli_check COMMAND zephyr check ${CMAKE_CURRENT_SOURCE_DIR}/examples/hello.zy)
set_tests_properties(cli_check PROPERTIES PASS_REGULAR_EXPRESSION "OK")

add_test(NAME cli_ast COMMAND zephyr ast ${CMAKE_CURRENT_SOURCE_DIR}/examples/hello.zy)
set_tests_properties(cli_ast PROPERTIES PASS_REGULAR_EXPRESSION "fn main")

add_test(NAME cli_ir COMMAND zephyr ir ${CMAKE_CURRENT_SOURCE_DIR}/examples/hello.zy)
set_tests_properties(cli_ir PROPERTIES PASS_REGULAR_EXPRESSION "mir fn main")

configure_file(examples/hello.zy ${CMAKE_CURRENT_BINARY_DIR}/hello.zy COPYONLY)
add_test(NAME cli_build COMMAND zephyr build ${CMAKE_CURRENT_BINARY_DIR}/hello.zy)

add_test(NAME run_arithmetic COMMAND zephyr run ${CMAKE_CURRENT_SOURCE_DIR}/examples/arithmetic.zy)
set_tests_properties(run_arithmetic PROPERTIES PASS_REGULAR_EXPRESSION "result ready")

add_test(NAME run_if_expr COMMAND zephyr run ${CMAKE_CURRENT_SOURCE_DIR}/examples/if_expr.zy)
set_tests_properties(run_if_expr PROPERTIES PASS_REGULAR_EXPRESSION "classified")

add_test(NAME run_match COMMAND zephyr run ${CMAKE_CURRENT_SOURCE_DIR}/examples/match.zy)
set_tests_properties(run_match PROPERTIES PASS_REGULAR_EXPRESSION "other")

add_test(NAME run_for_loop COMMAND zephyr run ${CMAKE_CURRENT_SOURCE_DIR}/examples/for_loop.zy)
set_tests_properties(run_for_loop PROPERTIES PASS_REGULAR_EXPRESSION "sum is 10")

add_test(NAME run_array COMMAND zephyr run ${CMAKE_CURRENT_SOURCE_DIR}/examples/array.zy)
set_tests_properties(run_array PROPERTIES PASS_REGULAR_EXPRESSION "unary ok")

add_test(NAME run_struct_enum COMMAND zephyr run ${CMAKE_CURRENT_SOURCE_DIR}/examples/struct_enum.zy)
set_tests_properties(run_struct_enum PROPERTIES PASS_REGULAR_EXPRESSION "variant ok")

add_test(NAME run_closure_method COMMAND zephyr run ${CMAKE_CURRENT_SOURCE_DIR}/examples/closure_method.zy)
set_tests_properties(run_closure_method PROPERTIES PASS_REGULAR_EXPRESSION "method ok")

add_test(NAME run_float COMMAND zephyr run ${CMAKE_CURRENT_SOURCE_DIR}/examples/float.zy)
set_tests_properties(run_float PROPERTIES PASS_REGULAR_EXPRESSION "cast ok")

add_test(NAME run_oop COMMAND zephyr run ${CMAKE_CURRENT_SOURCE_DIR}/examples/oop.zy)
set_tests_properties(run_oop PROPERTIES PASS_REGULAR_EXPRESSION "self ok")

add_test(NAME run_trait_dyn COMMAND zephyr run ${CMAKE_CURRENT_SOURCE_DIR}/examples/trait_dyn.zy)
set_tests_properties(run_trait_dyn PROPERTIES PASS_REGULAR_EXPRESSION "default ok")

add_test(NAME run_builtins COMMAND zephyr run ${CMAKE_CURRENT_SOURCE_DIR}/examples/builtins.zy)
set_tests_properties(run_builtins PROPERTIES PASS_REGULAR_EXPRESSION "map ok")

add_test(NAME run_modern_syntax COMMAND zephyr run ${CMAKE_CURRENT_SOURCE_DIR}/examples/modern_syntax.zy)
set_tests_properties(run_modern_syntax PROPERTIES PASS_REGULAR_EXPRESSION "short ok")

add_test(NAME run_oop_full COMMAND zephyr run ${CMAKE_CURRENT_SOURCE_DIR}/examples/oop_full.zy)
set_tests_properties(run_oop_full PROPERTIES PASS_REGULAR_EXPRESSION "bound ok")
