(module
  (memory 1 1) ;; initial memory size 1 page, maximum 1 page
  (func (export "grow-with-live-values") (param i32) (result i32)
    memory.size
    memory.size
    memory.size
    memory.size
    local.get 0
    memory.grow
    i32.add
    i32.add
    i32.add
    i32.add)
  (func (export "grow-with-constant-overflow") (result i32)
    i32.const -1
    memory.grow))

;; memory.grow failed, return -1
(assert_return (invoke "grow-with-live-values" (i32.const 1)) (i32.const 3))
;; Unsigned wraparound must fail without changing memory size, even without signed overflow.
(assert_return (invoke "grow-with-live-values" (i32.const -1)) (i32.const 3))
(assert_return (invoke "grow-with-constant-overflow") (i32.const -1))
;; memory.grow succeeds with zero delta, return previous size
(assert_return (invoke "grow-with-live-values" (i32.const 0)) (i32.const 5))
