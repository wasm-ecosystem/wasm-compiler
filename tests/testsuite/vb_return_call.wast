(module
  ;; 10-param identity: returns sum of all params for verification
  (func $sum10 (param i32 i32 i32 i32 i32 i32 i32 i32 i32 i32) (result i32)
    (i32.add (local.get 0)
    (i32.add (local.get 1)
    (i32.add (local.get 2)
    (i32.add (local.get 3)
    (i32.add (local.get 4)
    (i32.add (local.get 5)
    (i32.add (local.get 6)
    (i32.add (local.get 7)
    (i32.add (local.get 8) (local.get 9))))))))))
  )

  ;; Path A: caller has same 10 params → tail jump, stack param width equal
  (func (export "same_params") (param i32 i32 i32 i32 i32 i32 i32 i32 i32 i32) (result i32)
    local.get 0 local.get 1 local.get 2 local.get 3
    local.get 4 local.get 5 local.get 6 local.get 7
    local.get 8 local.get 9
    return_call $sum10
  )

  ;; Path B: caller has fewer params (5, all in regs) → callee needs stack params → bl+ret
  (func (export "fewer_params") (param i32 i32 i32 i32 i32) (result i32)
    local.get 0 local.get 1 local.get 2 local.get 3
    local.get 4
    i32.const 100
    i32.const 200
    i32.const 300
    i32.const 400
    i32.const 500
    return_call $sum10
  )

  ;; Path A: caller has more params (12) → callee needs fewer stack slots → tail jump
  (func (export "more_params") (param i32 i32 i32 i32 i32 i32 i32 i32 i32 i32 i32 i32) (result i32)
    local.get 0 local.get 1 local.get 2 local.get 3
    local.get 4 local.get 5 local.get 6 local.get 7
    local.get 8 local.get 9
    return_call $sum10
  )

  ;; Path A: 10-param caller → 10-param callee with different param values (shuffled)
  (func (export "shuffled_params") (param i32 i32 i32 i32 i32 i32 i32 i32 i32 i32) (result i32)
    local.get 9 local.get 8 local.get 7 local.get 6
    local.get 5 local.get 4 local.get 3 local.get 2
    local.get 1 local.get 0
    return_call $sum10
  )

  ;; Deep tail-recursive countdown with 10 params to verify no stack overflow
  ;; Decrements param0 until 0, then returns sum of all other params
  (func $countdown10 (export "countdown10")
    (param i32 i32 i32 i32 i32 i32 i32 i32 i32 i32) (result i32)
    (if (result i32) (i32.eqz (local.get 0))
      (then
        (i32.add (local.get 1)
        (i32.add (local.get 2)
        (i32.add (local.get 3)
        (i32.add (local.get 4)
        (i32.add (local.get 5)
        (i32.add (local.get 6)
        (i32.add (local.get 7)
        (i32.add (local.get 8) (local.get 9))))))))))
      (else
        (return_call $countdown10
          (i32.sub (local.get 0) (i32.const 1))
          (local.get 1) (local.get 2) (local.get 3) (local.get 4)
          (local.get 5) (local.get 6) (local.get 7) (local.get 8)
          (local.get 9)
        )
      )
    )
  )

  ;; Chained tail call: A → B → sum10, each with 10 params
  (func $chain_b (param i32 i32 i32 i32 i32 i32 i32 i32 i32 i32) (result i32)
    ;; Add 1 to first param and forward
    (i32.add (local.get 0) (i32.const 1))
    local.get 1 local.get 2 local.get 3
    local.get 4 local.get 5 local.get 6 local.get 7
    local.get 8 local.get 9
    return_call $sum10
  )

  (func (export "chain") (param i32 i32 i32 i32 i32 i32 i32 i32 i32 i32) (result i32)
    ;; Add 1 to first param and forward to chain_b
    (i32.add (local.get 0) (i32.const 1))
    local.get 1 local.get 2 local.get 3
    local.get 4 local.get 5 local.get 6 local.get 7
    local.get 8 local.get 9
    return_call $chain_b
  )

  ;; Return first stack-passed param (index 8) to verify stack params are correctly passed
  (func $get_param8 (param i32 i32 i32 i32 i32 i32 i32 i32 i32 i32) (result i32)
    local.get 8)

  (func (export "stack_param_passthrough") (param i32 i32 i32 i32 i32 i32 i32 i32 i32 i32) (result i32)
    local.get 0 local.get 1 local.get 2 local.get 3
    local.get 4 local.get 5 local.get 6 local.get 7
    local.get 8 local.get 9
    return_call $get_param8
  )

  ;; Path B (fewer params): verify stack params are correctly placed for callee
  (func (export "fewer_to_stack_param") (param i32 i32) (result i32)
    local.get 0 local.get 1
    i32.const 20 i32.const 30 i32.const 40
    i32.const 50 i32.const 60 i32.const 70
    i32.const 80 i32.const 90
    return_call $get_param8
  )

  ;; Stack param 8 is produced in a register before the tail call.
  (func (export "register_to_stack_param") (param i32 i32 i32 i32 i32 i32 i32 i32 i32 i32) (result i32)
    local.get 0 local.get 1 local.get 2 local.get 3
    local.get 4 local.get 5 local.get 6 local.get 7
    local.get 0
    i32.const 1
    i32.add
    local.get 9
    return_call $sum10
  )

  ;; p0 reads caller stack param 8 while p8 reads ebp, requiring a register-stack swap.
  (func (export "register_stack_cycle") (param i32 i32 i32 i32 i32 i32 i32 i32 i32 i32) (result i32)
    local.get 8
    local.get 1 local.get 2 local.get 3 local.get 4
    local.get 5 local.get 6 local.get 7
    local.get 0
    local.get 9
    return_call $sum10
  )
)

;; Path A: same 10 params, sum = 1+2+3+4+5+6+7+8+9+10 = 55
(assert_return (invoke "same_params"
  (i32.const 1) (i32.const 2) (i32.const 3) (i32.const 4) (i32.const 5)
  (i32.const 6) (i32.const 7) (i32.const 8) (i32.const 9) (i32.const 10))
  (i32.const 55))

;; Path B: fewer params, sum = 1+2+3+4+5+100+200+300+400+500 = 1515
(assert_return (invoke "fewer_params"
  (i32.const 1) (i32.const 2) (i32.const 3) (i32.const 4) (i32.const 5))
  (i32.const 1515))

;; Path A: more params (surplus), sum = 10+20+30+40+50+60+70+80+90+100 = 550
(assert_return (invoke "more_params"
  (i32.const 10) (i32.const 20) (i32.const 30) (i32.const 40) (i32.const 50)
  (i32.const 60) (i32.const 70) (i32.const 80) (i32.const 90) (i32.const 100)
  (i32.const 110) (i32.const 120))
  (i32.const 550))

;; Path A: shuffled params, sum is the same = 55
(assert_return (invoke "shuffled_params"
  (i32.const 1) (i32.const 2) (i32.const 3) (i32.const 4) (i32.const 5)
  (i32.const 6) (i32.const 7) (i32.const 8) (i32.const 9) (i32.const 10))
  (i32.const 55))

;; Deep tail recursion with 10 params: countdown from 100000, sum of params 1..9 = 45
(assert_return (invoke "countdown10"
  (i32.const 100000)
  (i32.const 1) (i32.const 2) (i32.const 3) (i32.const 4)
  (i32.const 5) (i32.const 6) (i32.const 7) (i32.const 8) (i32.const 9))
  (i32.const 45))

;; Chained tail call: chain adds 2 to first param (1→3), sum = 3+2+3+4+5+6+7+8+9+10 = 57
(assert_return (invoke "chain"
  (i32.const 1) (i32.const 2) (i32.const 3) (i32.const 4) (i32.const 5)
  (i32.const 6) (i32.const 7) (i32.const 8) (i32.const 9) (i32.const 10))
  (i32.const 57))

;; Stack param passthrough: param8 = 88
(assert_return (invoke "stack_param_passthrough"
  (i32.const 10) (i32.const 20) (i32.const 30) (i32.const 40) (i32.const 50)
  (i32.const 60) (i32.const 70) (i32.const 80) (i32.const 88) (i32.const 99))
  (i32.const 88))

;; Path B fewer params: param8 = 80
(assert_return (invoke "fewer_to_stack_param"
  (i32.const 10) (i32.const 20))
  (i32.const 80))

;; Register result is preserved in stack-passed param8: 1+2+3+4+5+6+7+8+2+10 = 48.
(assert_return (invoke "register_to_stack_param"
  (i32.const 1) (i32.const 2) (i32.const 3) (i32.const 4) (i32.const 5)
  (i32.const 6) (i32.const 7) (i32.const 8) (i32.const 9) (i32.const 10))
  (i32.const 48))

;; Register-stack cycle preserves both caller param8 and ebp: reordered 1..10 still sums to 55.
(assert_return (invoke "register_stack_cycle"
  (i32.const 1) (i32.const 2) (i32.const 3) (i32.const 4) (i32.const 5)
  (i32.const 6) (i32.const 7) (i32.const 8) (i32.const 9) (i32.const 10))
  (i32.const 55))

;; As the supplement for spectest/proposals/function-references/return_call.wast
;; caller has more return values than callee is invalid in return_call
(assert_invalid
  (module
    (func $callee)
    (func $caller (result i32)
      (return_call $callee  (i32.const 1))
    )
  )
  "type mismatch"
)

(assert_invalid
  (module
    (func $callee (result i32) (i32.const 1))
    (func $caller (result i32 i32)
      (return_call $callee  (i32.const 1))
    )
  )
  "type mismatch"
)

(module
  (func $callee (param i32 i32 i32 i32 i32 i32 i32) (result i32 i32 i32)
    i32.const 1
    i32.const 2
    i32.const 3
    return
  )

  (func $caller1 (param i32 i32 i32 i32 i32 i32 i32 i32) (result i32 i32 i32)
    i32.const 1
    i32.const 2
    i32.const 3
    i32.const 4
    i32.const 5
    i32.const 6
    i32.const 7
    return_call  $callee
    
  )

  (func $caller0  (result i32)
    i32.const 1
    i32.const 2
    i32.const 3
    i32.const 4
    i32.const 5
    i32.const 6
    i32.const 7
    i32.const 8
    call $caller1
    i32.add
    i32.add
    return
    )

  (export "case_a2" (func $caller0))

  ;; Case A-1: callee has stack return values and the stack-parameter width is equal
  (func $case_a1_callee (param i32 i32 i32 i32 i32 i32 i32 i32 i32 i32)
    (result i32 i32 i32 i32 i32 i32 i32 i32 i32 i32)
    local.get 0 local.get 1 local.get 2 local.get 3 local.get 4
    local.get 5 local.get 6 local.get 7 local.get 8 local.get 9
  )

  (func (export "case_a1_stack_returns_equal_width")
    (param i32 i32 i32 i32 i32 i32 i32 i32 i32 i32)
    (result i32 i32 i32 i32 i32 i32 i32 i32 i32 i32)
    local.get 9 local.get 8 local.get 7 local.get 6 local.get 5
    local.get 4 local.get 3 local.get 2 local.get 1 local.get 0
    return_call $case_a1_callee
  )

  ;; Case A-2: callee has no stack return values, so stack-parameter width may differ
  (func $case_a2_callee (param i32 i32 i32 i32 i32 i32 i32 i32 i32 i32) (result i32)
    local.get 8
  )

  (func (export "case_a2_no_stack_returns_different_width")
    (param i32 i32 i32 i32 i32 i32 i32 i32 i32 i32 i32 i32) (result i32)
    local.get 0 local.get 1 local.get 2 local.get 3 local.get 4
    local.get 5 local.get 6 local.get 7 local.get 8 local.get 9
    return_call $case_a2_callee
  )
)

;; Case A-1: stack return values are present, and stack-parameter width is equal
(assert_return (invoke "case_a1_stack_returns_equal_width"
  (i32.const 1) (i32.const 2) (i32.const 3) (i32.const 4) (i32.const 5)
  (i32.const 6) (i32.const 7) (i32.const 8) (i32.const 9) (i32.const 10))
  (i32.const 10) (i32.const 9) (i32.const 8) (i32.const 7) (i32.const 6)
  (i32.const 5) (i32.const 4) (i32.const 3) (i32.const 2) (i32.const 1))

;; ;; Case A-1: stack return values are present, caller have more stack parameters than callee
(assert_return (invoke "case_a2") (i32.const 6))

;; Case A-2: no stack return values, so different stack-parameter width is safe
(assert_return (invoke "case_a2_no_stack_returns_different_width"
  (i32.const 10) (i32.const 20) (i32.const 30) (i32.const 40) (i32.const 50)
  (i32.const 60) (i32.const 70) (i32.const 80) (i32.const 88) (i32.const 99)
  (i32.const 110) (i32.const 120))
  (i32.const 88))

;; An i64 parameter swap forms a register-pair parallel-move cycle on TriCore.
(module
  (func $callee (param i64 i64) (result i64)
    local.get 0)

  (func (export "i64_param_swap") (param i64 i64) (result i64)
    local.get 1
    local.get 0
    return_call $callee)
)

(assert_return (invoke "i64_param_swap"
  (i64.const 0x1122334455667788) (i64.const 0x8877665544332211))
  (i64.const 0x8877665544332211))

;; Imported functions cannot use the no-link tail-jump path, but the direct
;; tail call must still forward its result after the normal call.
(module
  (type $binary (func (param i32 i32) (result i32)))
  (import "spectest" "func-i32-i32" (func $imported (type $binary)))

  (func (export "return_call_import") (param i32 i32) (result i32)
    local.get 0
    local.get 1
    return_call $imported)
)

(assert_return (invoke "return_call_import" (i32.const 1) (i32.const 2)) (i32.const 3))

;; Reduced from the x86 fuzz assertion in findFreeTempStackSlot. Extra live
;; parameters force spills while tail-call arguments occupy the fixed frame.
(module
  (memory 1 1)
  (func $spill (export "tail_call_spill")
    (param f32 i32 i64 f64 i64 i32 i32 i32 i32 i32 i32 i32 i32 i32 i32 i32)
    (result f32)
    f32.const 42
    i32.const 0
    i64.const 0
    f64.const 0
    local.get 2
    local.get 1
    if (result i32)
      i32.const 0
    else
      local.get 0
      return
    end
    i32.const 0
    memory.grow
    local.get 8 local.get 9 local.get 10 local.get 11
    local.get 12 local.get 13 local.get 14 local.get 15
    local.get 4
    i64.const 255
    i64.and
    i64.const 2
    i64.div_u
    i32.wrap_i64
    return_call $spill)
)

(assert_return (invoke "tail_call_spill"
  (f32.const 7) (i32.const 1) (i64.const 3) (f64.const 4)
  (i64.const 16) (i32.const 6) (i32.const 7) (i32.const 8)
  (i32.const 9) (i32.const 10) (i32.const 11) (i32.const 12)
  (i32.const 13) (i32.const 14) (i32.const 15) (i32.const 16))
  (f32.const 42))
