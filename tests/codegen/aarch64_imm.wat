(module
  
  ;; CHECK-LABEL: Function[0] Body
  (func (result i64)
    ;; AARCH64: mov x0,  #-0x100000000
    ;; AARCH64-NOT: mov
    ;; AARCH64: ret
    i64.const 0xFFFFFFFF00000000
    return
  )

  ;; CHECK-LABEL: Function[1] Body
  (func $i32_add_negative_imm12 (param i32) (result i32)
    local.get 0
    i32.const -4095
    ;; AARCH64: sub w0, w19, #0xfff
    ;; AARCH64-NEXT: {{.*}}add sp, sp,
    i32.add
  )

  ;; CHECK-LABEL: Function[2] Body
  (func $i32_sub_negative_shifted (param i32) (result i32)
    local.get 0
    i32.const -4096
    ;; AARCH64: add w0, w19, #1, lsl #12
    ;; AARCH64-NEXT: {{.*}}add sp, sp,
    i32.sub
  )

  ;; CHECK-LABEL: Function[3] Body
  ;; The negative immediate is the first Wasm operand; ADD must use commutativity
  ;; to keep the register as the source operand for the SUB-immediate lowering.
  (func $i64_add_negative_left (param i64) (result i64)
    i64.const -1
    local.get 0
    ;; AARCH64: sub x0, x19, #1
    ;; AARCH64-NEXT: {{.*}}add sp, sp,
    i64.add
  )

  ;; CHECK-LABEL: Function[4] Body
  (func $i64_sub_negative_max_shifted (param i64) (result i64)
    local.get 0
    i64.const -0xfff000
    ;; AARCH64: add x0, x19, #0xfff, lsl #12
    ;; AARCH64-NEXT: {{.*}}add sp, sp,
    i64.sub
  )

  ;; CHECK-LABEL: Function[5] Body
  ;; The negative immediate is the first Wasm operand; ADD must use commutativity
  ;; to keep the register as the source operand for the SUB-immediate lowering.
  (func $i32_add_negative_left (param i32) (result i32)
    i32.const -1
    local.get 0
    ;; AARCH64: sub w0, w19, #1
    ;; AARCH64-NEXT: {{.*}}add sp, sp,
    i32.add
  )

  ;; CHECK-LABEL: Function[6] Body
  (func $i64_add_negative_shifted (param i64) (result i64)
    local.get 0
    i64.const -4096
    ;; AARCH64: sub x0, x19, #1, lsl #12
    ;; AARCH64-NEXT: {{.*}}add sp, sp,
    i64.add
  )

  ;; CHECK-LABEL: Function[7] Body
  (func $i32_add_negative_unaligned (param i32) (result i32)
    local.get 0
    i32.const -4097
    ;; AARCH64: mov [[UNALIGNED:w[0-9]+]], #-0x1001
    ;; AARCH64-NEXT: {{.*}}add w0, w19, [[UNALIGNED]]
    i32.add
  )

  ;; CHECK-LABEL: Function[8] Body
  (func $i32_sub_negative_out_of_range (param i32) (result i32)
    local.get 0
    i32.const -0x1000000
    ;; AARCH64: mov [[OUT_OF_RANGE:w[0-9]+]], #-0x1000000
    ;; AARCH64-NEXT: {{.*}}sub w0, w19, [[OUT_OF_RANGE]]
    i32.sub
  )

  ;; CHECK-LABEL: Function[9] Body
  (func $i64_add_negative_movn (param i64) (result i64)
    local.get 0
    i64.const -0x200000001
    ;; AARCH64: mov [[MOVN:x[0-9]+]], #-0x200000001
    ;; AARCH64-NEXT: {{.*}}add x0, x19, [[MOVN]]
    ;; AARCH64-NEXT: {{.*}}add sp, sp,
    i64.add
  )

  ;; CHECK-LABEL: Function[10] Body
  (func $i32_add_min (param i32) (result i32)
    local.get 0
    i32.const -0x80000000
    ;; AARCH64: mov [[MIN32:w[0-9]+]], #-0x80000000
    ;; AARCH64-NEXT: {{.*}}add w0, w19, [[MIN32]]
    i32.add
  )

  ;; CHECK-LABEL: Function[11] Body
  (func $i64_sub_min (param i64) (result i64)
    local.get 0
    i64.const -0x8000000000000000
    ;; AARCH64: mov [[MIN64:x[0-9]+]], #-0x8000000000000000
    ;; AARCH64-NEXT: {{.*}}sub x0, x19, [[MIN64]]
    i64.sub
  )

  ;; CHECK-LABEL: Function[12] Body
  (func $i32_sub_negative_left (param i32) (result i32)
    i32.const -1
    local.get 0
    ;; AARCH64: mov [[LEFT:w[0-9]+]], #-1
    ;; AARCH64-NEXT: {{.*}}sub w0, [[LEFT]], w19
    i32.sub
  )
)