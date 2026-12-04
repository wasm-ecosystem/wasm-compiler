(module
  (func (export "and_complement_small") (param $value i32) (result i32)
    local.get $value
    i32.const -8
    i32.and)
  (func (export "and_complement_boundary") (param $value i32) (result i32)
    i32.const -512
    local.get $value
    i32.and)
  (func (export "or_complement") (param $value i32) (result i32)
    local.get $value
    i32.const -8
    i32.or)
  (func (export "xor_complement") (param $value i32) (result i32)
    local.get $value
    i32.const -8
    i32.xor)
  (func (export "and_complement_out_of_range") (param $value i32) (result i32)
    local.get $value
    i32.const -513
    i32.and)
  (func (export "or_complement_constant_first") (param $value i32) (result i32)
    i32.const -8
    local.get $value
    i32.or)
  (func (export "xor_complement_constant_first") (param $value i32) (result i32)
    i32.const -8
    local.get $value
    i32.xor)

  (func (export "select_i32_falsy_imm") (param $value i32) (param $condition i32) (result i32)
    local.get $value
    i32.const 0
    local.get $condition
    select)
  (func (export "select_i32_truthy_imm") (param $value i32) (param $condition i32) (result i32)
    i32.const 17
    local.get $value
    local.get $condition
    select)
  (func (export "select_i64_falsy_imm") (param $value i64) (param $condition i32) (result i64)
    local.get $value
    i64.const -1
    local.get $condition
    select)
  (func (export "select_i64_truthy_imm") (param $value i64) (param $condition i32) (result i64)
    i64.const 17
    local.get $value
    local.get $condition
    select)

  (func (export "select_f32_plus_zero") (param $value f32) (param $condition i32) (result i32)
    local.get $value
    f32.const 0
    local.get $condition
    select
    i32.reinterpret_f32)
  (func (export "select_f32_minus_zero") (param $value f32) (param $condition i32) (result i32)
    f32.const -0
    local.get $value
    local.get $condition
    select
    i32.reinterpret_f32)
  (func (export "select_f32_truthy_plus_zero") (param $value f32) (param $condition i32) (result i32)
    f32.const 0
    local.get $value
    local.get $condition
    select
    i32.reinterpret_f32)
  (func (export "select_f64_plus_zero") (param $value f64) (param $condition i32) (result i64)
    local.get $value
    f64.const 0
    local.get $condition
    select
    i64.reinterpret_f64)
  (func (export "select_f64_minus_zero") (param $value f64) (param $condition i32) (result i64)
    f64.const -0
    local.get $value
    local.get $condition
    select
    i64.reinterpret_f64)
  (func (export "select_f64_truthy_plus_zero") (param $value f64) (param $condition i32) (result i64)
    f64.const 0
    local.get $value
    local.get $condition
    select
    i64.reinterpret_f64)

  (func (export "f32_eq") (param $a f32) (param $b f32) (result i32)
    local.get $a local.get $b f32.eq)
  (func (export "f32_ne") (param $a f32) (param $b f32) (result i32)
    local.get $a local.get $b f32.ne)
  (func (export "f32_lt") (param $a f32) (param $b f32) (result i32)
    local.get $a local.get $b f32.lt)
  (func (export "f32_gt") (param $a f32) (param $b f32) (result i32)
    local.get $a local.get $b f32.gt)
  (func (export "f32_le") (param $a f32) (param $b f32) (result i32)
    local.get $a local.get $b f32.le)
  (func (export "f32_ge") (param $a f32) (param $b f32) (result i32)
    local.get $a local.get $b f32.ge)
  (func (export "f64_eq") (param $a f64) (param $b f64) (result i32)
    local.get $a local.get $b f64.eq)
  (func (export "f64_ne") (param $a f64) (param $b f64) (result i32)
    local.get $a local.get $b f64.ne)
  (func (export "f64_lt") (param $a f64) (param $b f64) (result i32)
    local.get $a local.get $b f64.lt)
  (func (export "f64_gt") (param $a f64) (param $b f64) (result i32)
    local.get $a local.get $b f64.gt)
  (func (export "f64_le") (param $a f64) (param $b f64) (result i32)
    local.get $a local.get $b f64.le)
  (func (export "f64_ge") (param $a f64) (param $b f64) (result i32)
    local.get $a local.get $b f64.ge)

  (func (export "known_loop_back_branch") (param $repeat i32) (result i32) (local $remaining i32)
    local.get $repeat
    local.set $remaining
    (block
      (loop
        local.get $remaining
        i32.const 1
        i32.sub
        local.tee $remaining
        br_if 0))
    i32.const 23)
)

(assert_return (invoke "and_complement_small" (i32.const 13)) (i32.const 8))
(assert_return (invoke "and_complement_boundary" (i32.const 4660)) (i32.const 4608))
(assert_return (invoke "or_complement" (i32.const 13)) (i32.const -3))
(assert_return (invoke "xor_complement" (i32.const 13)) (i32.const -11))
(assert_return (invoke "and_complement_out_of_range" (i32.const 4660)) (i32.const 4148))
(assert_return (invoke "or_complement_constant_first" (i32.const 13)) (i32.const -3))
(assert_return (invoke "xor_complement_constant_first" (i32.const 13)) (i32.const -11))

(assert_return (invoke "select_i32_falsy_imm" (i32.const 31) (i32.const 0)) (i32.const 0))
(assert_return (invoke "select_i32_falsy_imm" (i32.const 31) (i32.const 7)) (i32.const 31))
(assert_return (invoke "select_i32_truthy_imm" (i32.const 31) (i32.const 0)) (i32.const 31))
(assert_return (invoke "select_i32_truthy_imm" (i32.const 31) (i32.const 7)) (i32.const 17))
(assert_return (invoke "select_i64_falsy_imm" (i64.const 23) (i32.const 0)) (i64.const -1))
(assert_return (invoke "select_i64_falsy_imm" (i64.const 23) (i32.const 1)) (i64.const 23))
(assert_return (invoke "select_i64_truthy_imm" (i64.const 23) (i32.const 0)) (i64.const 23))
(assert_return (invoke "select_i64_truthy_imm" (i64.const 23) (i32.const 1)) (i64.const 17))

(assert_return (invoke "select_f32_plus_zero" (f32.const -0) (i32.const 1)) (i32.const -2147483648))
(assert_return (invoke "select_f32_plus_zero" (f32.const -0) (i32.const 0)) (i32.const 0))
(assert_return (invoke "select_f32_minus_zero" (f32.const 1) (i32.const 1)) (i32.const -2147483648))
(assert_return (invoke "select_f32_minus_zero" (f32.const 1) (i32.const 0)) (i32.const 1065353216))
(assert_return (invoke "select_f32_truthy_plus_zero" (f32.const -0) (i32.const 1)) (i32.const 0))
(assert_return (invoke "select_f32_truthy_plus_zero" (f32.const -0) (i32.const 0)) (i32.const -2147483648))
(assert_return (invoke "select_f64_plus_zero" (f64.const -0) (i32.const 1)) (i64.const -9223372036854775808))
(assert_return (invoke "select_f64_plus_zero" (f64.const -0) (i32.const 0)) (i64.const 0))
(assert_return (invoke "select_f64_minus_zero" (f64.const 1) (i32.const 1)) (i64.const -9223372036854775808))
(assert_return (invoke "select_f64_minus_zero" (f64.const 1) (i32.const 0)) (i64.const 4607182418800017408))
(assert_return (invoke "select_f64_truthy_plus_zero" (f64.const -0) (i32.const 1)) (i64.const 0))
(assert_return (invoke "select_f64_truthy_plus_zero" (f64.const -0) (i32.const 0)) (i64.const -9223372036854775808))

(assert_return (invoke "f32_eq" (f32.const 1) (f32.const 1)) (i32.const 1))
(assert_return (invoke "f32_eq" (f32.const nan) (f32.const 1)) (i32.const 0))
(assert_return (invoke "f32_ne" (f32.const 1) (f32.const 2)) (i32.const 1))
(assert_return (invoke "f32_ne" (f32.const 2) (f32.const 1)) (i32.const 1))
(assert_return (invoke "f32_ne" (f32.const nan) (f32.const 1)) (i32.const 1))
(assert_return (invoke "f32_lt" (f32.const 1) (f32.const 2)) (i32.const 1))
(assert_return (invoke "f32_lt" (f32.const nan) (f32.const 1)) (i32.const 0))
(assert_return (invoke "f32_gt" (f32.const 2) (f32.const 1)) (i32.const 1))
(assert_return (invoke "f32_gt" (f32.const nan) (f32.const 1)) (i32.const 0))
(assert_return (invoke "f32_le" (f32.const 1) (f32.const 1)) (i32.const 1))
(assert_return (invoke "f32_le" (f32.const 1) (f32.const 2)) (i32.const 1))
(assert_return (invoke "f32_le" (f32.const nan) (f32.const 1)) (i32.const 0))
(assert_return (invoke "f32_ge" (f32.const 2) (f32.const 1)) (i32.const 1))
(assert_return (invoke "f32_ge" (f32.const 1) (f32.const 1)) (i32.const 1))
(assert_return (invoke "f32_ge" (f32.const nan) (f32.const 1)) (i32.const 0))

(assert_return (invoke "f64_eq" (f64.const 1) (f64.const 1)) (i32.const 1))
(assert_return (invoke "f64_eq" (f64.const nan) (f64.const 1)) (i32.const 0))
(assert_return (invoke "f64_ne" (f64.const 1) (f64.const 2)) (i32.const 1))
(assert_return (invoke "f64_ne" (f64.const 2) (f64.const 1)) (i32.const 1))
(assert_return (invoke "f64_ne" (f64.const nan) (f64.const 1)) (i32.const 1))
(assert_return (invoke "f64_lt" (f64.const 1) (f64.const 2)) (i32.const 1))
(assert_return (invoke "f64_lt" (f64.const nan) (f64.const 1)) (i32.const 0))
(assert_return (invoke "f64_gt" (f64.const 2) (f64.const 1)) (i32.const 1))
(assert_return (invoke "f64_gt" (f64.const nan) (f64.const 1)) (i32.const 0))
(assert_return (invoke "f64_le" (f64.const 1) (f64.const 1)) (i32.const 1))
(assert_return (invoke "f64_le" (f64.const 1) (f64.const 2)) (i32.const 1))
(assert_return (invoke "f64_le" (f64.const nan) (f64.const 1)) (i32.const 0))
(assert_return (invoke "f64_ge" (f64.const 2) (f64.const 1)) (i32.const 1))
(assert_return (invoke "f64_ge" (f64.const 1) (f64.const 1)) (i32.const 1))
(assert_return (invoke "f64_ge" (f64.const nan) (f64.const 1)) (i32.const 0))

(assert_return (invoke "known_loop_back_branch" (i32.const 3)) (i32.const 23))
