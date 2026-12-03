;; Test X86-64 div shouldn't spill eax register when operand is in eax
(module
  ;; CHECK-LABEL: Function[0] Body    
  (func (param i32) (result i32)

    local.get 0
    i32.const 1
    i32.add
    ;; X86_64: lea eax, [rbp + 1]
    ;; X86_64_ACTIVE-NEXT: cmp ebp, 0
    ;; X86_64_ACTIVE-NEXT: jne
    ;; X86_64_ACTIVE-NEXT: mov eax, 9
    ;; X86_64_ACTIVE-NEXT: jmp
    ;; X86_64-NEXT: mov [[OVERFLOW_CHECK:(r[0-9]+d?|[re](ax|cx|dx|bx|bp|si|di))]], eax
    ;; X86_64-NEXT: neg [[OVERFLOW_CHECK]]
    ;; X86_64-NEXT: jno
    ;; X86_64-NOT: mov [[REG:(r[0-9]+d?|[re](ax|cx|dx|bx|bp|si|di))]], eax
    ;; X86_64: idiv [[REG2:(r[0-9]+d?|[re](ax|cx|dx|bx|bp|si|di))]]
    
    local.get 0
    i32.div_s
    return
  )
)