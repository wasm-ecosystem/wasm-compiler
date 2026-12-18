(module
  (memory 1)

  ;; CHECK-LABEL: Function[0] Body
  (func $div_reuses_dividend (result i32)
    ;; Reserve the local registers so the five live loads fill the scratch GPRs.
    (local i32 i32 i32 i32 i32 i32 i32 i32 i32 i32 i32
           i32 i32 i32 i32 i32 i32 i32 i32 i32 i32 i32)
    (i32.load (i32.const 0))
    (i32.load (i32.const 4))
    (i32.load (i32.const 8))
    (i32.load (i32.const 12))
    (i32.load (i32.const 16))
    i32.div_s
    i32.add
    i32.add
    i32.add

    ;; AARCH64-NOT: [sp
    ;; AARCH64: ldr [[DIVIDEND:w[0-9]+]], [x29, #0xc]
    ;; AARCH64-NOT: [sp
    ;; AARCH64: ldr [[DIVISOR:w[0-9]+]], [x29, #0x10]
    ;; AARCH64-NOT: [sp
    ;; AARCH64: sdiv [[DIVIDEND]], [[DIVIDEND]], [[DIVISOR]]
    ;; AARCH64-NOT: [sp
    ;; AARCH64: ret
  )
)
