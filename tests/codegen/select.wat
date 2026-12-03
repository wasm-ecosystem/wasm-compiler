(module
  ;; CHECK-LABEL: Function[0] Body
  (func (param i32 i32 i32 i32 i32 i32 i32 i32 i32 i32 i32 i32 i32 i32)
        i32.const 0
        local.get 10
        local.get 1
      ;; X86_64: cmove  [[REG:(r[0-9]+d?|[re](ax|cx|dx|bx|bp|si|di))]], {{dword ptr \[.*\]|r[a-z0-9]+}}
      select
    local.set 10
  )

  ;; Operand lifting must finish before CMP; no allocation may clobber flags
  ;; between the comparison and the specialized select.
  ;; CHECK-LABEL: Function[1] Body
  (func $select_zero_after_lift (param i32) (result i32)
    i32.const 123
    i32.const 0
    local.get 0
    select
    ;; AARCH64: mov [[ZERO_VALUE:w[0-9]+]], #0x7b
    ;; AARCH64-NEXT: {{.*}}cmp w19, #0
    ;; AARCH64-NEXT: {{.*}}csel w0, wzr, [[ZERO_VALUE]], eq
  )

  ;; CHECK-LABEL: Function[2] Body
  (func $select_one_after_lift (param i32) (result i32)
    i32.const 1
    i32.const 123
    local.get 0
    select
    ;; AARCH64: mov [[ONE_VALUE:w[0-9]+]], #0x7b
    ;; AARCH64-NEXT: {{.*}}cmp w19, #0
    ;; AARCH64-NEXT: {{.*}}csinc w0, [[ONE_VALUE]], wzr, eq
  )

  ;; CHECK-LABEL: Function[3] Body
  (func $select_all_ones_after_lift (param i32) (result i64)
    i64.const 123
    i64.const -1
    local.get 0
    select
    ;; AARCH64: mov [[ALL_ONES_VALUE:x[0-9]+]], #0x7b
    ;; AARCH64-NEXT: {{.*}}cmp w19, #0
    ;; AARCH64-NEXT: {{.*}}csinv x0, [[ALL_ONES_VALUE]], xzr, ne
  )
)