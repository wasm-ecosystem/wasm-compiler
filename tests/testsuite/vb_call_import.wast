(module
  (import "spectest" "print_i64" (func (param i64)))

  (func (param i64 i64 i64 i64 i64 i64 ) (result i64)
    (local i32 i32 i32 f64 i64)
      local.get 0
      call 0
      local.get 10
    )
  (func (result i64)
    i64.const 1
    i64.const 1
    i64.const 1
    i64.const 1
    i64.const 1
    i64.const 1
    call 1
    )
  (export "func_invoker" (func 2))
)

(assert_return (invoke "func_invoker") (i64.const 0))

(module
  (import "spectest" "sumF" (func $sum
    (param f32 f32 f32 f32 f32 f32 f32 f32 f32 f32
           f32 f32 f32 f32 f32 f32 f32 f32 f32 f32
           f32 f32 f32 f32 f32 f32 f32 f32 f32 f32
           f32 f32 f32 f32 f32 f32 f32 f32 f32 f32
           f32 f32 f32 f32 f32 f32 f32 f32 f32 f32)
    (result f32)))

  (func (export "swap-last-two-f32-args") (param $first f32) (param $second f32) (param $third f32) (result f32)
    ;; AArch64 Wasm inputs are in v8, v1, v2; the native import expects v0, v1, v2.
    ;; After v8 -> v0, the v1/v2 swap must preserve the first argument in v0.
    (call $sum
      (local.get $first) (local.get $third) (local.get $second)
      ;; Pad the existing 50-argument import with zeros.
      (f32.const 0) (f32.const 0) (f32.const 0) (f32.const 0) (f32.const 0) (f32.const 0) (f32.const 0)
      (f32.const 0) (f32.const 0) (f32.const 0) (f32.const 0) (f32.const 0) (f32.const 0) (f32.const 0) (f32.const 0) (f32.const 0) (f32.const 0)
      (f32.const 0) (f32.const 0) (f32.const 0) (f32.const 0) (f32.const 0) (f32.const 0) (f32.const 0) (f32.const 0) (f32.const 0) (f32.const 0)
      (f32.const 0) (f32.const 0) (f32.const 0) (f32.const 0) (f32.const 0) (f32.const 0) (f32.const 0) (f32.const 0) (f32.const 0) (f32.const 0)
      (f32.const 0) (f32.const 0) (f32.const 0) (f32.const 0) (f32.const 0) (f32.const 0) (f32.const 0) (f32.const 0) (f32.const 0) (f32.const 0))))

;; Expect 1 + 3 + 2 = 6. Clobbering v0 would give 3 + 3 + 2 = 8.
(assert_return (invoke "swap-last-two-f32-args" (f32.const 1) (f32.const 2) (f32.const 3)) (f32.const 6))
