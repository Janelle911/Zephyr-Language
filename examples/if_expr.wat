(module
  (import "env" "print" (func $print (param i64)))
  (func $classify (result i64)
    (local $fscratch i64)
    (local $s1 i64)
    (local $s2 i64)
    (local $s3 i64)
    (local $s4 i64)
    (local $s5 i64)
    (local $s6 i64)
    i64.const 0
    local.set $s2
    local.get $s1
    local.get $s2
    i64.gt_s
    local.set $s3
    local.get $s3
    ;; br_if L14
    nop
    i64.const 1
    local.set $s4
    local.get $s4
    local.set $s6
    ;; jump to L20
    br 0
    nop
    i64.const 0
    local.set $s5
    local.get $s5
    local.set $s6
    ;; jump to L20
    br 0
    nop
    local.get $s6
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
    i64.const 5
    local.set $s1
    local.get $s1
    call $classify
    local.set $s2
    i64.const 0
    local.set $s3
    ;; string: classified
    i64.const 0
    local.set $s4
    local.get $s4
    call $print
    i64.const 0
    local.set $s5
    i64.const 0
    local.set $s6
    local.get $s6
    return
  )
  (export "classify" (func $classify))
  (export "main" (func $main))
)
