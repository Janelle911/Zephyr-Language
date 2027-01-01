(module
  (import "env" "print" (func $print (param i64)))
  (func $main (result i64)
    (local $fscratch i64)
    (local $s1 i64)
    (local $s2 i64)
    (local $s3 i64)
    (local $s4 i64)
    (local $s5 i64)
    (local $s6 i64)
    (local $s7 i64)
    (local $s8 i64)
    (local $s9 i64)
    (local $s10 i64)
    (local $s11 i64)
    (local $s12 i64)
    i64.const 1
    local.set $s1
    i64.const 0
    local.set $s2
    local.get $s1
    local.get $s2
    i64.eq
    local.set $s3
    local.get $s3
    ;; br_if L16
    nop
    ;; string: zero
    i64.const 0
    local.set $s4
    local.get $s4
    local.set $s9
    ;; jump to L37
    br 0
    nop
    i64.const 1
    local.set $s5
    local.get $s5
    ;; br_if L27
    nop
    ;; string: other
    i64.const 0
    local.set $s6
    local.get $s6
    local.set $s8
    ;; jump to L33
    br 0
    nop
    i64.const 0
    local.set $s7
    local.get $s7
    local.set $s8
    ;; jump to L33
    br 0
    nop
    local.get $s8
    local.set $s9
    ;; jump to L37
    br 0
    nop
    i64.const 0
    local.set $s10
    local.get $s9
    call $print
    i64.const 0
    local.set $s11
    i64.const 0
    local.set $s12
    local.get $s12
    return
  )
  (export "main" (func $main))
)
