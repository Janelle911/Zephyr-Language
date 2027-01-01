(module
  (import "env" "print" (func $print (param i64)))
  (func $sum (result i64)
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
    (local $s21 i64)
    i64.const 0
    local.set $s1
    nop
    local.set $s2
    local.get $s2
    local.get $s1
    nop
    i64.const 0
    local.set $s3
    i64.const 5
    local.set $s4
    i64.const 0
    local.set $s5
    nop
    local.set $s6
    local.get $s6
    local.get $s5
    nop
    ;; jump to L19
    br 0
    nop
    local.get $s6
    nop
    local.set $s7
    i64.const 5
    local.set $s8
    local.get $s7
    local.get $s8
    i64.lt_s
    local.set $s9
    local.get $s9
    ;; br_if L66
    nop
    i64.const 0
    local.set $s10
    local.get $s6
    nop
    local.set $s11
    i64.const 0
    local.set $s12
    i64.const 0
    local.set $s13
    local.get $s2
    nop
    local.set $s14
    local.get $s14
    local.get $s11
    i64.add
    local.set $s15
    local.get $s2
    local.get $s15
    nop
    i64.const 0
    local.set $s16
    local.get $s6
    nop
    local.set $s17
    i64.const 1
    local.set $s18
    local.get $s17
    local.get $s18
    i64.add
    local.set $s19
    local.get $s6
    local.get $s19
    nop
    ;; jump to L19
    br 0
    nop
    i64.const 0
    local.set $s20
    local.get $s2
    nop
    local.set $s21
    local.get $s21
    return
  )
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
    call $sum
    local.set $s1
    i64.const 10
    local.set $s2
    local.get $s1
    local.get $s2
    i64.eq
    local.set $s3
    local.get $s3
    ;; br_if L20
    nop
    ;; string: sum is 10
    i64.const 0
    local.set $s4
    local.get $s4
    call $print
    i64.const 0
    local.set $s5
    local.get $s5
    local.set $s8
    ;; jump to L30
    br 0
    nop
    ;; string: bad
    i64.const 0
    local.set $s6
    local.get $s6
    call $print
    i64.const 0
    local.set $s7
    local.get $s7
    local.set $s8
    ;; jump to L30
    br 0
    nop
    local.get $s8
    return
  )
  (export "sum" (func $sum))
  (export "main" (func $main))
)
