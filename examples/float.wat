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
    (local $s13 i64)
    (local $s14 i64)
    (local $s15 i64)
    (local $s16 i64)
    (local $s17 i64)
    (local $s18 i64)
    (local $s19 i64)
    (local $s20 i64)
    f64.const 1.5
    i64.reinterpret_f64
    local.set $s1
    f64.const 2.5
    i64.reinterpret_f64
    local.set $s2
    i64.const 0
    local.set $s3
    local.get $s1
    local.get $s2
    local.set $fscratch
    f64.reinterpret_i64
    local.get $fscratch
    f64.reinterpret_i64
    f64.add
    i64.reinterpret_f64
    local.set $s4
    f64.const 4
    i64.reinterpret_f64
    local.set $s5
    local.get $s4
    local.get $s5
    local.set $fscratch
    f64.reinterpret_i64
    local.get $fscratch
    f64.reinterpret_i64
    f64.eq
    i64.extend_i32_u
    local.set $s6
    local.get $s6
    ;; br_if L28
    nop
    ;; string: float ok
    i64.const 0
    local.set $s7
    local.get $s7
    call $print
    i64.const 0
    local.set $s8
    local.get $s8
    local.set $s11
    ;; jump to L38
    br 0
    nop
    ;; string: bad
    i64.const 0
    local.set $s9
    local.get $s9
    call $print
    i64.const 0
    local.set $s10
    local.get $s10
    local.set $s11
    ;; jump to L38
    br 0
    nop
    f64.const 3.9
    i64.reinterpret_f64
    local.set $s12
    local.get $s12
    nop
    local.set $s13
    i64.const 3
    local.set $s14
    local.get $s13
    local.get $s14
    i64.eq
    local.set $s15
    local.get $s15
    ;; br_if L62
    nop
    ;; string: cast ok
    i64.const 0
    local.set $s16
    local.get $s16
    call $print
    i64.const 0
    local.set $s17
    local.get $s17
    local.set $s20
    ;; jump to L72
    br 0
    nop
    ;; string: bad
    i64.const 0
    local.set $s18
    local.get $s18
    call $print
    i64.const 0
    local.set $s19
    local.get $s19
    local.set $s20
    ;; jump to L72
    br 0
    nop
    local.get $s20
    return
  )
  (export "main" (func $main))
)
