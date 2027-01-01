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
    (local $s34 i64)
    (local $s35 i64)
    (local $s36 i64)
    (local $s37 i64)
    (local $s38 i64)
    i64.const 0
    local.set $s1
    call $canvas_clear
    local.set $s2
    i64.const 0
    local.set $s3
    i64.const 79
    local.set $s4
    i64.const 209
    local.set $s5
    i64.const 197
    local.set $s6
    local.get $s4
    local.get $s5
    local.get $s6
    call $set_color
    local.set $s7
    i64.const 0
    local.set $s8
    i64.const 40
    local.set $s9
    i64.const 40
    local.set $s10
    i64.const 180
    local.set $s11
    i64.const 100
    local.set $s12
    local.get $s9
    local.get $s10
    local.get $s11
    local.get $s12
    call $draw_rect
    local.set $s13
    i64.const 0
    local.set $s14
    i64.const 246
    local.set $s15
    i64.const 173
    local.set $s16
    i64.const 85
    local.set $s17
    local.get $s15
    local.get $s16
    local.get $s17
    call $set_color
    local.set $s18
    i64.const 0
    local.set $s19
    i64.const 340
    local.set $s20
    i64.const 180
    local.set $s21
    i64.const 60
    local.set $s22
    local.get $s20
    local.get $s21
    local.get $s22
    call $draw_circle
    local.set $s23
    i64.const 0
    local.set $s24
    i64.const 252
    local.set $s25
    i64.const 129
    local.set $s26
    i64.const 129
    local.set $s27
    local.get $s25
    local.get $s26
    local.get $s27
    call $set_color
    local.set $s28
    i64.const 0
    local.set $s29
    i64.const 40
    local.set $s30
    i64.const 280
    local.set $s31
    i64.const 600
    local.set $s32
    i64.const 280
    local.set $s33
    local.get $s30
    local.get $s31
    local.get $s32
    local.get $s33
    call $draw_line
    local.set $s34
    i64.const 0
    local.set $s35
    ;; string: canvas_demo ready
    i64.const 0
    local.set $s36
    local.get $s36
    call $print
    i64.const 0
    local.set $s37
    i64.const 0
    local.set $s38
    local.get $s38
    return
  )
  (export "main" (func $main))
)
