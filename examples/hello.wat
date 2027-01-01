(module
  (import "env" "print" (func $print (param i64)))
  (func $main (result i64)
    (local $fscratch i64)
    (local $s1 i64)
    (local $s2 i64)
    (local $s3 i64)
    (local $s4 i64)
    i64.const 0
    local.set $s1
    ;; string: Hello, Zephyr!
    i64.const 0
    local.set $s2
    local.get $s2
    call $print
    i64.const 0
    local.set $s3
    i64.const 0
    local.set $s4
    local.get $s4
    return
  )
  (export "main" (func $main))
)
