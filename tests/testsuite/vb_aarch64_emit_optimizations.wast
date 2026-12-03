(module
  (func (export "cmp_i32_negative_right") (param i32) (result i32)
    local.get 0
    i32.const -1
    i32.lt_s
  )
  (func (export "cmp_i32_negative_left") (param i32) (result i32)
    i32.const -1
    local.get 0
    i32.lt_s
  )
  (func (export "cmp_i64_negative") (param i64) (result i32)
    local.get 0
    i64.const -4096
    i64.ge_u
  )
  (func (export "cmp_i64_negative_left") (param i64) (result i32)
    i64.const -1
    local.get 0
    i64.lt_s
  )
  (func (export "cmp_i32_negative_unencodable") (param i32) (result i32)
    local.get 0
    i32.const -4097
    i32.lt_s
  )
  (func (export "cmp_i64_negative_unencodable") (param i64) (result i32)
    local.get 0
    i64.const -4097
    i64.lt_s
  )
  (func (export "f32_compare_zero") (param f32) (result i32)
    local.get 0
    f32.const -0
    f32.lt
  )
  (func (export "f64_compare_zero_left") (param f64) (result i32)
    f64.const 0
    local.get 0
    f64.lt
  )
  (func (export "f32_compare_eq_zero") (param f32) (result i32)
    local.get 0
    f32.const 0
    f32.eq
  )
  (func (export "f32_compare_ne_zero_left") (param f32) (result i32)
    f32.const 0
    local.get 0
    f32.ne
  )
  (func (export "f32_compare_le_zero") (param f32) (result i32)
    local.get 0
    f32.const 0
    f32.le
  )
  (func (export "f32_compare_ge_zero_left") (param f32) (result i32)
    f32.const 0
    local.get 0
    f32.ge
  )
  (func (export "f32_compare_gt_zero_left") (param f32) (result i32)
    f32.const 0
    local.get 0
    f32.gt
  )
  (func (export "f64_compare_eq_zero_left") (param f64) (result i32)
    f64.const 0
    local.get 0
    f64.eq
  )
  (func (export "f64_compare_ne_zero") (param f64) (result i32)
    local.get 0
    f64.const 0
    f64.ne
  )
  (func (export "f64_compare_le_zero_left") (param f64) (result i32)
    f64.const 0
    local.get 0
    f64.le
  )
  (func (export "f64_compare_ge_zero") (param f64) (result i32)
    local.get 0
    f64.const 0
    f64.ge
  )
  (func (export "f64_compare_gt_zero") (param f64) (result i32)
    local.get 0
    f64.const 0
    f64.gt
  )
  (func (export "select_zero_falsy") (param i32 i32) (result i32)
    local.get 1
    i32.const 0
    local.get 0
    select
  )
  (func (export "select_zero_truthy") (param i32 i32) (result i32)
    i32.const 0
    local.get 1
    local.get 0
    select
  )
  (func (export "select_one_falsy") (param i32 i32) (result i32)
    local.get 1
    i32.const 1
    local.get 0
    select
  )
  (func (export "select_one_truthy") (param i32 i32) (result i32)
    i32.const 1
    local.get 1
    local.get 0
    select
  )
  (func (export "select_minus_one_falsy") (param i32 i64) (result i64)
    local.get 1
    i64.const -1
    local.get 0
    select
  )
  (func (export "select_minus_one_truthy") (param i32 i64) (result i64)
    i64.const -1
    local.get 1
    local.get 0
    select
  )
  (func (export "select_i64_zero_falsy") (param i32 i64) (result i64)
    local.get 1
    i64.const 0
    local.get 0
    select
  )
  (func (export "select_i64_zero_truthy") (param i32 i64) (result i64)
    i64.const 0
    local.get 1
    local.get 0
    select
  )
  (func (export "select_i64_one_falsy") (param i32 i64) (result i64)
    local.get 1
    i64.const 1
    local.get 0
    select
  )
  (func (export "select_i64_one_truthy") (param i32 i64) (result i64)
    i64.const 1
    local.get 1
    local.get 0
    select
  )
  (func (export "select_i32_minus_one_falsy") (param i32 i32) (result i32)
    local.get 1
    i32.const -1
    local.get 0
    select
  )
  (func (export "select_i32_minus_one_truthy") (param i32 i32) (result i32)
    i32.const -1
    local.get 1
    local.get 0
    select
  )
)

(assert_return (invoke "cmp_i32_negative_right" (i32.const -2)) (i32.const 1))
(assert_return (invoke "cmp_i32_negative_right" (i32.const -1)) (i32.const 0))
(assert_return (invoke "cmp_i32_negative_right" (i32.const 0)) (i32.const 0))
(assert_return (invoke "cmp_i32_negative_left" (i32.const -2)) (i32.const 0))
(assert_return (invoke "cmp_i32_negative_left" (i32.const -1)) (i32.const 0))
(assert_return (invoke "cmp_i32_negative_left" (i32.const 0)) (i32.const 1))
(assert_return (invoke "cmp_i64_negative" (i64.const -4096)) (i32.const 1))
(assert_return (invoke "cmp_i64_negative" (i64.const -4097)) (i32.const 0))
(assert_return (invoke "cmp_i64_negative" (i64.const 0)) (i32.const 0))
(assert_return (invoke "cmp_i64_negative_left" (i64.const -2)) (i32.const 0))
(assert_return (invoke "cmp_i64_negative_left" (i64.const -1)) (i32.const 0))
(assert_return (invoke "cmp_i64_negative_left" (i64.const 0)) (i32.const 1))
(assert_return (invoke "cmp_i32_negative_unencodable" (i32.const -4098)) (i32.const 1))
(assert_return (invoke "cmp_i32_negative_unencodable" (i32.const -4097)) (i32.const 0))
(assert_return (invoke "cmp_i32_negative_unencodable" (i32.const -4096)) (i32.const 0))
(assert_return (invoke "cmp_i64_negative_unencodable" (i64.const -4098)) (i32.const 1))
(assert_return (invoke "cmp_i64_negative_unencodable" (i64.const -4097)) (i32.const 0))
(assert_return (invoke "cmp_i64_negative_unencodable" (i64.const -4096)) (i32.const 0))
(assert_return (invoke "f32_compare_zero" (f32.const -1)) (i32.const 1))
(assert_return (invoke "f32_compare_zero" (f32.const -0)) (i32.const 0))
(assert_return (invoke "f32_compare_zero" (f32.const 1)) (i32.const 0))
(assert_return (invoke "f32_compare_zero" (f32.const nan)) (i32.const 0))
(assert_return (invoke "f64_compare_zero_left" (f64.const -1)) (i32.const 0))
(assert_return (invoke "f64_compare_zero_left" (f64.const -0)) (i32.const 0))
(assert_return (invoke "f64_compare_zero_left" (f64.const 1)) (i32.const 1))
(assert_return (invoke "f64_compare_zero_left" (f64.const nan)) (i32.const 0))
(assert_return (invoke "f32_compare_eq_zero" (f32.const -0)) (i32.const 1))
(assert_return (invoke "f32_compare_eq_zero" (f32.const 1)) (i32.const 0))
(assert_return (invoke "f32_compare_eq_zero" (f32.const nan)) (i32.const 0))
(assert_return (invoke "f32_compare_ne_zero_left" (f32.const -1)) (i32.const 1))
(assert_return (invoke "f32_compare_ne_zero_left" (f32.const -0)) (i32.const 0))
(assert_return (invoke "f32_compare_ne_zero_left" (f32.const nan)) (i32.const 1))
(assert_return (invoke "f32_compare_le_zero" (f32.const -1)) (i32.const 1))
(assert_return (invoke "f32_compare_le_zero" (f32.const 0)) (i32.const 1))
(assert_return (invoke "f32_compare_le_zero" (f32.const 1)) (i32.const 0))
(assert_return (invoke "f32_compare_le_zero" (f32.const nan)) (i32.const 0))
(assert_return (invoke "f32_compare_ge_zero_left" (f32.const -1)) (i32.const 1))
(assert_return (invoke "f32_compare_ge_zero_left" (f32.const 0)) (i32.const 1))
(assert_return (invoke "f32_compare_ge_zero_left" (f32.const 1)) (i32.const 0))
(assert_return (invoke "f32_compare_ge_zero_left" (f32.const nan)) (i32.const 0))
(assert_return (invoke "f32_compare_gt_zero_left" (f32.const -1)) (i32.const 1))
(assert_return (invoke "f32_compare_gt_zero_left" (f32.const 0)) (i32.const 0))
(assert_return (invoke "f32_compare_gt_zero_left" (f32.const 1)) (i32.const 0))
(assert_return (invoke "f32_compare_gt_zero_left" (f32.const nan)) (i32.const 0))
(assert_return (invoke "f64_compare_eq_zero_left" (f64.const -0)) (i32.const 1))
(assert_return (invoke "f64_compare_eq_zero_left" (f64.const 1)) (i32.const 0))
(assert_return (invoke "f64_compare_eq_zero_left" (f64.const nan)) (i32.const 0))
(assert_return (invoke "f64_compare_ne_zero" (f64.const -1)) (i32.const 1))
(assert_return (invoke "f64_compare_ne_zero" (f64.const -0)) (i32.const 0))
(assert_return (invoke "f64_compare_ne_zero" (f64.const nan)) (i32.const 1))
(assert_return (invoke "f64_compare_le_zero_left" (f64.const -1)) (i32.const 0))
(assert_return (invoke "f64_compare_le_zero_left" (f64.const 0)) (i32.const 1))
(assert_return (invoke "f64_compare_le_zero_left" (f64.const 1)) (i32.const 1))
(assert_return (invoke "f64_compare_le_zero_left" (f64.const nan)) (i32.const 0))
(assert_return (invoke "f64_compare_ge_zero" (f64.const -1)) (i32.const 0))
(assert_return (invoke "f64_compare_ge_zero" (f64.const 0)) (i32.const 1))
(assert_return (invoke "f64_compare_ge_zero" (f64.const 1)) (i32.const 1))
(assert_return (invoke "f64_compare_ge_zero" (f64.const nan)) (i32.const 0))
(assert_return (invoke "f64_compare_gt_zero" (f64.const -1)) (i32.const 0))
(assert_return (invoke "f64_compare_gt_zero" (f64.const 0)) (i32.const 0))
(assert_return (invoke "f64_compare_gt_zero" (f64.const 1)) (i32.const 1))
(assert_return (invoke "f64_compare_gt_zero" (f64.const nan)) (i32.const 0))
(assert_return (invoke "select_zero_falsy" (i32.const 1) (i32.const 42)) (i32.const 42))
(assert_return (invoke "select_zero_falsy" (i32.const 0) (i32.const 42)) (i32.const 0))
(assert_return (invoke "select_zero_truthy" (i32.const 1) (i32.const 42)) (i32.const 0))
(assert_return (invoke "select_zero_truthy" (i32.const 0) (i32.const 42)) (i32.const 42))
(assert_return (invoke "select_one_falsy" (i32.const 1) (i32.const 42)) (i32.const 42))
(assert_return (invoke "select_one_falsy" (i32.const 0) (i32.const 42)) (i32.const 1))
(assert_return (invoke "select_one_truthy" (i32.const 1) (i32.const 42)) (i32.const 1))
(assert_return (invoke "select_one_truthy" (i32.const 0) (i32.const 42)) (i32.const 42))
(assert_return (invoke "select_minus_one_falsy" (i32.const 1) (i64.const 42)) (i64.const 42))
(assert_return (invoke "select_minus_one_falsy" (i32.const 0) (i64.const 42)) (i64.const -1))
(assert_return (invoke "select_minus_one_truthy" (i32.const 1) (i64.const 42)) (i64.const -1))
(assert_return (invoke "select_minus_one_truthy" (i32.const 0) (i64.const 42)) (i64.const 42))
(assert_return (invoke "select_i64_zero_falsy" (i32.const 1) (i64.const 42)) (i64.const 42))
(assert_return (invoke "select_i64_zero_falsy" (i32.const 0) (i64.const 42)) (i64.const 0))
(assert_return (invoke "select_i64_zero_truthy" (i32.const 1) (i64.const 42)) (i64.const 0))
(assert_return (invoke "select_i64_zero_truthy" (i32.const 0) (i64.const 42)) (i64.const 42))
(assert_return (invoke "select_i64_one_falsy" (i32.const 1) (i64.const 42)) (i64.const 42))
(assert_return (invoke "select_i64_one_falsy" (i32.const 0) (i64.const 42)) (i64.const 1))
(assert_return (invoke "select_i64_one_truthy" (i32.const 1) (i64.const 42)) (i64.const 1))
(assert_return (invoke "select_i64_one_truthy" (i32.const 0) (i64.const 42)) (i64.const 42))
(assert_return (invoke "select_i32_minus_one_falsy" (i32.const 1) (i32.const 42)) (i32.const 42))
(assert_return (invoke "select_i32_minus_one_falsy" (i32.const 0) (i32.const 42)) (i32.const -1))
(assert_return (invoke "select_i32_minus_one_truthy" (i32.const 1) (i32.const 42)) (i32.const -1))
(assert_return (invoke "select_i32_minus_one_truthy" (i32.const 0) (i32.const 42)) (i32.const 42))
