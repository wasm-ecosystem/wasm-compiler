(module
  (type $log_type (func (param i32 i32)))
  ;; X86_64:  mov  esi, edi
  ;; X86_64:  mov  edi, ebp
  ;; AARCH64: mov  w0, w19
  ;; AARCH64: mov  w1, w8
  ;; TRICORE: mov  d4, d8
  ;; TRICORE: mov  d5, d9
  (import "env" "log" (func $log (param i32 i32)))

  (table 1 funcref)
  (elem (i32.const 0) $log)

  ;; AARCH64-LABEL: Function[1] Body
  (func
    i32.const 42
    i32.const 10
    i32.const 0
    ;; AARCH64:      ldr  [[SIG_INDEX:w[0-9]+]], [{{x[0-9]+}}, #4]
    ;; AARCH64-NEXT: cbz  [[SIG_INDEX]], 0x[[#%x,LINKED_SIG:]]
    ;; AARCH64-NEXT: {{.*}} mov  {{w[0-9]+}}, #6
    ;; AARCH64-NEXT: b
    ;; AARCH64-NEXT: [[#%x,LINKED_SIG]] {{.*}} ldr  [[OFFSET:w[0-9]+]], [{{x[0-9]+}}]
    ;; AARCH64-NEXT: cbnz  [[OFFSET]], 0x[[#%x,LINKED:]]
    ;; AARCH64-NEXT: [[#%x,NOT_LINKED_TRAP:]] {{.*}} mov  {{w[0-9]+}}, #0xe
    ;; AARCH64-NEXT: b
    ;; AARCH64-NEXT: [[#%x,LINKED]] {{.*}} ldur
    call_indirect (type $log_type)

    i32.const 42
    i32.const 10
    i32.const 0
    ;; AARCH64:      ldr  [[OFFSET_AGAIN:w[0-9]+]], [{{x[0-9]+}}]
    ;; AARCH64-NEXT: cbz  [[OFFSET_AGAIN]], 0x[[#%x,NOT_LINKED_TRAP]]
    call_indirect (type $log_type)
  )
)