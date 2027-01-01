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
    (local $s21 i64)
    (local $s22 i64)
    (local $s23 i64)
    (local $s24 i64)
    (local $s25 i64)
    (local $s26 i64)
    (local $s27 i64)
    (local $s28 i64)
    (local $s29 i64)
    (local $s30 i64)
    (local $s31 i64)
    (local $s32 i64)
    (local $s33 i64)
    i64.const 1
    local.set $s1
    i64.const 2
    local.set $s2
    local.get $s1
    local.get $s2
    nop
    local.set $s3
    i64.const 0
    local.set $s4
    local.get $s3
    nop
    local.set $s5
    i64.const 1
    local.set $s6
    local.get $s5
    local.get $s6
    i64.eq
    local.set $s7
    local.get $s7
    ;; br_if L31
    nop
    ;; string: field ok
    i64.const 0
    local.set $s8
    local.get $s8
    call $print
    i64.const 0
    local.set $s9
    local.get $s9
    local.set $s12
    ;; jump to L41
    br 0
    nop
    ;; string: bad
    i64.const 0
    local.set $s10
    local.get $s10
    call $print
    i64.const 0
    local.set $s11
    local.get $s11
    local.set $s12
    ;; jump to L41
    br 0
    nop
    i64.const 7
    local.set $s13
    local.get $s13
    nop
    local.set $s14
    local.get $s14
    nop
    local.set $s15
    ;; string: Red
    i64.const 0
    local.set $s16
    local.get $s15
    local.get $s16
    i64.eq
    local.set $s17
    local.get $s17
    ;; br_if L68
    nop
    ;; string: red
    i64.const 0
    local.set $s18
    local.get $s18
    call $print
    i64.const 0
    local.set $s19
    local.get $s19
    local.set $s33
    ;; jump to L126
    br 0
    nop
    local.get $s14
    nop
    local.set $s20
    ;; string: Blue
    i64.const 0
    local.set $s21
    local.get $s20
    local.get $s21
    i64.eq
    local.set $s22
    local.get $s22
    ;; br_if L116
    nop
    local.get $s14
    nop
    local.set $s23
    i64.const 7
    local.set $s24
    local.get $s23
    local.get $s24
    i64.eq
    local.set $s25
    local.get $s25
    ;; br_if L102
    nop
    ;; string: variant ok
    i64.const 0
    local.set $s26
    local.get $s26
    call $print
    i64.const 0
    local.set $s27
    local.get $s27
    local.set $s30
    ;; jump to L112
    br 0
    nop
    ;; string: bad
    i64.const 0
    local.set $s28
    local.get $s28
    call $print
    i64.const 0
    local.set $s29
    local.get $s29
    local.set $s30
    ;; jump to L112
    br 0
    nop
    local.get $s30
    local.set $s32
    ;; jump to L122
    br 0
    nop
    i64.const 0
    local.set $s31
    local.get $s31
    local.set $s32
    ;; jump to L122
    br 0
    nop
    local.get $s32
    local.set $s33
    ;; jump to L126
    br 0
    nop
    local.get $s33
    return
  )
  (export "main" (func $main))
)
