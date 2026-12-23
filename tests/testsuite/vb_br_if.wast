
(module
	(func (export "const-true") (result i32)
		block
			i32.const 1
			br_if 0

			i32.const 99
			return
		end

		i32.const 11
	)

	(func (export "const-false") (result i32)
		block
			i32.const 0
			br_if 0

			i32.const 99
			return
		end

		i32.const 11
	)

	(func (export "const-true-value") (result i32)
		block (result i32)
			i32.const 7
			i32.const 1
			br_if 0

			i32.const 4
			i32.add
		end
	)

	(func (export "const-false-value") (result i32)
		block (result i32)
			i32.const 7
			i32.const 0
			br_if 0

			i32.const 4
			i32.add
		end
	)

	(func (export "const-true-return-value") (result i32)
		block
			i32.const 9
			i32.const 1
			br_if 1

			i32.const 100
			i32.add
			return
		end

		i32.const -1
	)

	(func (export "const-false-return-value") (result i32)
		block
			i32.const 9
			i32.const 0
			br_if 1

			i32.const 100
			i32.add
			return
		end

		i32.const -1
	)

	(func (export "loop-target-false") (result i32)
		loop
			i32.const 0
			br_if 0
		end

		i32.const 17
	)

	(func (export "loop-false-value") (result i32)
		block (result i32)
			loop
				i32.const 13
				i32.const 0
				br_if 1

				i32.const 7
				i32.add
				br 1
			end

			i32.const -1
		end
	)

	(func (export "nested-true-value") (result i32)
		block (result i32)
			block
				block
					i32.const 21
					i32.const 1
					br_if 2

					i32.const 5
					i32.add
					br 2
				end
			end

			i32.const -1
		end
	)

	(func (export "nested-false-value") (result i32)
		block (result i32)
			block
				block
					i32.const 21
					i32.const 0
					br_if 2

					i32.const 5
					i32.add
					br 2
				end
			end

			i32.const -1
		end
	)
)

(assert_return (invoke "const-true") (i32.const 11))
(assert_return (invoke "const-false") (i32.const 99))
(assert_return (invoke "const-true-value") (i32.const 7))
(assert_return (invoke "const-false-value") (i32.const 11))
(assert_return (invoke "const-true-return-value") (i32.const 9))
(assert_return (invoke "const-false-return-value") (i32.const 109))
(assert_return (invoke "loop-target-false") (i32.const 17))
(assert_return (invoke "loop-false-value") (i32.const 20))
(assert_return (invoke "nested-true-value") (i32.const 21))
(assert_return (invoke "nested-false-value") (i32.const 26))

(module
  (func (export "loop") (param $repeat i32) (result i32)
    ;; The third loop parameter uses a stack slot after two register parameters.
    i32.const 0
    i32.const 0
    i32.const 7
    loop $again (param i32 i32 i32) (result i32)
      ;; Preparing (0, 0, 9) must preserve (0, 0, 7) when br_if is not taken.
      i32.const 0
      i32.const 0
      i32.const 9
      local.get $repeat
      i32.const 0
      local.set $repeat
      br_if $again
      drop
      drop
      drop
      i32.add
      i32.add
    end
  )
  (func (export "nested") (param $repeat i32) (result i32)
    i32.const 0
    i32.const 0
    i32.const 7
    loop $again (param i32 i32 i32) (result i32)
      ;; Old parameters remain live below the inner block's operand-stack frame.
      block
        i32.const 0
        i32.const 0
        i32.const 9
        local.get $repeat
        i32.const 0
        local.set $repeat
        br_if $again
        drop
        drop
        drop
      end
      i32.add
      i32.add
    end
  )
)

;; A false condition must leave the old third parameter equal to 7.
(assert_return (invoke "loop" (i32.const 0)) (i32.const 7))
;; A true condition takes one backedge and replaces the third parameter with 9.
(assert_return (invoke "loop" (i32.const 1)) (i32.const 9))
(assert_return (invoke "nested" (i32.const 0)) (i32.const 7))

;; #975: Both stack-copy addresses exceed TriCore's signed 10-bit displacement.
(module
  (type $wide (func (result
    i64 i64 i64 i64 i64 i64 i64 i64
    i64 i64 i64 i64 i64 i64 i64 i64
    i64 i64 i64 i64 i64 i64 i64 i64
    i64 i64 i64 i64 i64 i64 i64 i64
    i64 i64 i64 i64 i64 i64 i64 i64
    i64 i64 i64 i64 i64 i64 i64 i64
    i64 i64 i64 i64 i64 i64 i64 i64
    i64 i64 i64 i64 i64 i64 i64 i64)))

  (func (export "loop") (param $take i32) (param $next i64) (result i64)
    (local $current i64)
    i32.const 0
    i32.const 0
    i64.const 7
    loop $again (param i32 i32 i64) (result i64)
      local.set $current
      drop
      drop
      block (type $wide)
        i32.const 0
        i32.const 0
        local.get $next
        local.get $take
        i32.const 0
        local.set $take
        br_if $again
        local.get $current
        return
      end
      unreachable
    end
  )
)

(assert_return (invoke "loop" (i32.const 0) (i64.const 9)) (i64.const 7))
(assert_return (invoke "loop" (i32.const 1) (i64.const 9)) (i64.const 9))

;; The taken-edge moves for these results exceed x86-64's rel8 jump range.
(module
  (func (export "many-results") (param $to-block f32) (param $to-function f32)
    (result i32 i32 i32 i32 i32 i32 i32 i32
            i32 i32 i32 i32 i32 i32 i32 i32
            i32 i32 i32 i32 i32 i32 i32 i32)
    block $out
      (result i32 i32 i32 i32 i32 i32 i32 i32
              i32 i32 i32 i32 i32 i32 i32 i32
              i32 i32 i32 i32 i32 i32 i32 i32)
      i32.const 1  i32.const 2  i32.const 3  i32.const 4
      i32.const 5  i32.const 6  i32.const 7  i32.const 8
      i32.const 9  i32.const 10 i32.const 11 i32.const 12
      i32.const 13 i32.const 14 i32.const 15 i32.const 16
      i32.const 17 i32.const 18 i32.const 19 i32.const 20
      i32.const 21 i32.const 22 i32.const 23 i32.const 24
      local.get $to-block
      f32.const 1
      f32.eq
      br_if $out
      local.get $to-function
      f32.const 0
      f32.ne
      br_if 1
      drop
      i32.const 40
    end
    i32.const 1
    i32.add)
)

(assert_return (invoke "many-results" (f32.const 1) (f32.const 1))
  (i32.const 1)  (i32.const 2)  (i32.const 3)  (i32.const 4)  (i32.const 5)  (i32.const 6)  (i32.const 7)  (i32.const 8)
  (i32.const 9)  (i32.const 10) (i32.const 11) (i32.const 12) (i32.const 13) (i32.const 14) (i32.const 15) (i32.const 16)
  (i32.const 17) (i32.const 18) (i32.const 19) (i32.const 20) (i32.const 21) (i32.const 22) (i32.const 23) (i32.const 25))
(assert_return (invoke "many-results" (f32.const nan) (f32.const nan))
  (i32.const 1)  (i32.const 2)  (i32.const 3)  (i32.const 4)  (i32.const 5)  (i32.const 6)  (i32.const 7)  (i32.const 8)
  (i32.const 9)  (i32.const 10) (i32.const 11) (i32.const 12) (i32.const 13) (i32.const 14) (i32.const 15) (i32.const 16)
  (i32.const 17) (i32.const 18) (i32.const 19) (i32.const 20) (i32.const 21) (i32.const 22) (i32.const 23) (i32.const 24))
(assert_return (invoke "many-results" (f32.const 0) (f32.const 0))
  (i32.const 1)  (i32.const 2)  (i32.const 3)  (i32.const 4)  (i32.const 5)  (i32.const 6)  (i32.const 7)  (i32.const 8)
  (i32.const 9)  (i32.const 10) (i32.const 11) (i32.const 12) (i32.const 13) (i32.const 14) (i32.const 15) (i32.const 16)
  (i32.const 17) (i32.const 18) (i32.const 19) (i32.const 20) (i32.const 21) (i32.const 22) (i32.const 23) (i32.const 41))
