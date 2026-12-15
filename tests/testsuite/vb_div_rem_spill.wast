(module
  (memory 1)
  (data (i32.const 0) "\01\00\00\00")
  (func (export "rem") (param $dividend i32) (param $divisor i64) (result i32)
    ;; Occupy local registers so $wide is stored in memory.
    (local i64 i64 i64 i64 i64 i64 i64 i64 i64 i64 i64 i64 i64 i64 i64)
    (local $wide i64)

    ;; Keep four values alive so lifting the divisor needs to spill.
    i32.const 0
    i32.load
    i32.const 0
    i32.load
    i32.const 0
    i32.load
    i32.const 0
    i32.load

    ;; The I64 target hint can leave the wrapped I32 divisor in I64 memory.
    local.get $dividend
    local.get $divisor
    i32.wrap_i64
    i32.rem_s
    i64.extend_i32_u
    local.set $wide

    ;; INT32_MIN % -1 returns 0 without IDIV; INT32_MIN % 3 uses IDIV.
    ;; Both executions must preserve the four loaded values for the sum.
    local.get $wide
    i32.wrap_i64
    i32.add
    i32.add
    i32.add
    i32.add
  )
)

;; INT32_MIN % -1 = 0 skips IDIV, but must not skip spills: 4 * 1 + 0 = 4.
(assert_return (invoke "rem" (i32.const -2147483648) (i64.const -1)) (i32.const 4))
;; INT32_MIN % 3 executes IDIV and yields -2: 4 * 1 - 2 = 2.
(assert_return (invoke "rem" (i32.const -2147483648) (i64.const 3)) (i32.const 2))
