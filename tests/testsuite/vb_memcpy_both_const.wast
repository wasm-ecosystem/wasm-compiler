(module
  (memory 1)
  (data (i32.const 64)
    "\01\02\03\04\05\06\07\08\09\0a\0b\0c\0d\0e\0f\10"
    "\11\12\13\14\15\16\17\18\19\1a\1b\1c\1d\1e\1f\20"
    "\21\22\23\24\25\26\27\28\29\2a\2b\2c\2d\2e\2f\30"
    "\31\32\33\34\35\36\37\38\39\3a\3b\3c\3d\3e\3f\40")

  ;; Both copy addresses and size are constants; source < destination selects reverse copying.
  (func (export "copy_odd_8") (result i64)
    (memory.copy (i32.const 129) (i32.const 65) (i32.const 8))
    (i64.load (i32.const 129)))
  (func (export "copy_odd_9") (result i32)
    (memory.copy (i32.const 129) (i32.const 65) (i32.const 9))
    (i32.load8_u (i32.const 137)))
  (func (export "copy_even_24") (result i64)
    (memory.copy (i32.const 160) (i32.const 64) (i32.const 24))
    (i64.load (i32.const 176)))
  (func (export "copy_odd_25") (result i32)
    (memory.copy (i32.const 161) (i32.const 65) (i32.const 25))
    (i32.load8_u (i32.const 185)))

  ;; src > dst uses the generic forward loops.
  (func (export "copy_forward_9") (result i64)
    (memory.copy (i32.const 32) (i32.const 96) (i32.const 9))
    (i64.load (i32.const 32)))
  (func (export "copy_forward_3") (result i32)
    (memory.copy (i32.const 0) (i32.const 96) (i32.const 3))
    (i32.load (i32.const 0)))
  (func (export "copy_forward_odd_8") (result i64 i32)
    (memory.copy (i32.const 1) (i32.const 97) (i32.const 8))
    (i64.load (i32.const 1))
    (i32.load8_u (i32.const 9)))

  ;; Live stack values force counter allocation to spill before selecting a copy direction.
  (func (export "copy_live") (param i32 i64 i64 i64 i64) (result i64 i32)
    (local.get 1)
    (local.get 2)
    (local.get 3)
    (local.get 4)
    (memory.copy (local.get 0) (i32.const 64) (i32.const 24))
    i64.add
    i64.add
    i64.add
    (i32.load8_u (i32.add (local.get 0) (i32.const 23))))
  (func (export "copy_one") (param i32 i32) (result i32)
    (memory.copy (local.get 0) (local.get 1) (i32.const 1))
    (i32.load8_u (local.get 0)))
  (func (export "copy_zero") (param i32 i32)
    (memory.copy (local.get 0) (local.get 1) (i32.const 0)))
)

(assert_return (invoke "copy_odd_8") (i64.const 0x0908070605040302))
(assert_return (invoke "copy_odd_9") (i32.const 10))
(assert_return (invoke "copy_even_24") (i64.const 0x1817161514131211))
(assert_return (invoke "copy_odd_25") (i32.const 26))
(assert_return (invoke "copy_forward_9") (i64.const 0x2827262524232221))
(assert_return (invoke "copy_forward_3") (i32.const 0x00232221))
(assert_return (invoke "copy_forward_odd_8") (i64.const 0x2928272625242322) (i32.const 0))
(assert_return (invoke "copy_live" (i32.const 192) (i64.const 1) (i64.const 2) (i64.const 3) (i64.const 4)) (i64.const 10) (i32.const 24))
(assert_return (invoke "copy_live" (i32.const 193) (i64.const 1) (i64.const 2) (i64.const 3) (i64.const 4)) (i64.const 10) (i32.const 24))
(assert_return (invoke "copy_live" (i32.const 32) (i64.const 1) (i64.const 2) (i64.const 3) (i64.const 4)) (i64.const 10) (i32.const 24))
(assert_return (invoke "copy_one" (i32.const 80) (i32.const 81)) (i32.const 18))
(assert_return (invoke "copy_zero" (i32.const 65536) (i32.const 65536)))
(assert_trap (invoke "copy_zero" (i32.const 65537) (i32.const 0)) "out of bounds memory access")
