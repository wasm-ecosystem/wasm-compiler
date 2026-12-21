(module
  ;; CHECK-LABEL: Function[0] Body
  (func $if-multi-return (param i32) (result i32)
    local.get 0
    i32.const 5
    local.set 0
    i32.const 10
    i32.eq
    if (result i32 i32 i32 i32 i32 i32 i32 i32 i32 i32 i32 i32 i32 i32 i32 i32 i32 i32 i32 i32)
      i32.const 1
      i32.const 2
      i32.const 3
      i32.const 4
      i32.const 5
      i32.const 6
      i32.const 7
      i32.const 8
      i32.const 9
      i32.const 10
      i32.const 11
      i32.const 12
      i32.const 13
      i32.const 14
      i32.const 15
      i32.const 16
      i32.const 17
      i32.const 18
      i32.const 19
      i32.const 20
    else
      i32.const 3
      i32.const 4
      i32.const 5
      i32.const 6
      i32.const 7
      i32.const 8
      i32.const 9
      i32.const 10
      i32.const 11
      i32.const 12
      i32.const 13
      i32.const 14
      i32.const 15
      i32.const 16
      i32.const 17
      i32.const 18
      i32.const 19
      i32.const 20
      i32.const 21
      i32.const 22
    end

    i32.add
    i32.add
    i32.add
    i32.add
    i32.add
    i32.add
    i32.add
    i32.add
    i32.add
    i32.add
    i32.add
    i32.add
    i32.add
    i32.add
    i32.add
    i32.add
    i32.add
    i32.add
    i32.add

    return)

  (export "if-multi-return" (func $if-multi-return))
)

(assert_return (invoke "if-multi-return" (i32.const 10)) (i32.const 210))
(assert_return (invoke "if-multi-return" (i32.const 1)) (i32.const 250))

;; #974: The true edge must write back locals before skipping the implicit else.
(module
  (func $noop)

  (func (export "read_after_call") (param $take i32) (result i32)
    (local $value i32)
    i32.const 7
    local.set $value

    i32.const 0
    local.get $take
    if (param i32) (result i32)
      i32.const 9
      local.set $value
    end
    drop

    call $noop
    local.get $value
  )

  (func (export "read_i64_after_call") (param $take i32) (result i64)
    (local $value i64)
    i64.const 7
    local.set $value

    i32.const 0
    i32.const 0
    i32.const 0
    local.get $take
    if (param i32 i32 i32) (result i32 i32 i32)
      i64.const 9
      local.set $value
    end
    drop
    drop
    drop

    call $noop
    local.get $value
  )
)

(assert_return (invoke "read_after_call" (i32.const 0)) (i32.const 7))
;; (assert_return (invoke "read_after_call" (i32.const 1)) (i32.const 9))
(assert_return (invoke "read_i64_after_call" (i32.const 0)) (i64.const 7))
;; (assert_return (invoke "read_i64_after_call" (i32.const 1)) (i64.const 9))