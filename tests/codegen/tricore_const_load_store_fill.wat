(module
  (memory 1 100)

  ;; CHECK-LABEL: Function[0] Body
  (func (param i32)
    i32.const 0
    i32.const 7
    local.get 0
    ;; Even destination skips the alignment-byte block.
    ;; TRICORE: add.a  a7, a2
    ;; TRICORE-NEXT: sh
    memory.fill
    i32.const 1
    i32.const 7
    local.get 0
    ;; Odd destination emits a boundary byte directly, guarded against zero size.
    ;; TRICORE: add.a  a7, a2
    ;; TRICORE-NEXT: {{j(z|eq)}}
    ;; TRICORE-NEXT: addi  d[[#]], d[[#]], #-1
    ;; TRICORE-NEXT: st.b
    ;; TRICORE-NOT: j{{n?}}z.t
    ;; TRICORE: fret
    memory.fill
  )

  ;; CHECK-LABEL: Function[1] Body
  (func
    ;; Odd address + odd offset is aligned.
    i32.const 1
    ;; TRICORE: ld.w  d[[#]], [a2]#2
    i32.load offset=1
    drop
    ;; Known odd effective addresses select only the existing unaligned paths.
    i32.const 1
    ;; TRICORE: add.a  a15, a2
    ;; TRICORE-NEXT: j  #0x{{[0-9a-f]+}}
    ;; TRICORE: extr
    ;; TRICORE: fcall
    i64.load16_s offset=2
    drop
    i32.const 2
    ;; TRICORE: add.a  a15, a2
    ;; TRICORE-NEXT: j  #0x{{[0-9a-f]+}}
    ;; TRICORE: fcall
    i32.load offset=1
    drop
    i32.const 1
    ;; TRICORE: add.a  a15, a2
    ;; TRICORE-NEXT: ld.d  e[[#]], [a15]#-9
    ;; TRICORE-NEXT: dextr
    ;; TRICORE-NEXT: ld.d  e[[#]], [a15]#-7
    i64.load
    drop
  )

  ;; CHECK-LABEL: Function[2] Body
  (func
    i32.const 1
    i32.const 7
    ;; TRICORE: st.w  [a2]#2, d[[#]]
    i32.store offset=1
    ;; Odd stores call their existing bytewise helpers without an aligned store or bit branch.
    i32.const 1
    i32.const 0xaabb
    ;; TRICORE: add.a  a15, a2
    ;; TRICORE-NEXT: j  #0x{{[0-9a-f]+}}
    ;; TRICORE: fcall
    i32.store16
    i32.const 2
    i32.const 0x12345678
    ;; TRICORE: add.a  a15, a2
    ;; TRICORE-NEXT: j  #0x{{[0-9a-f]+}}
    ;; TRICORE: fcall
    i32.store offset=1
    i32.const 1
    i64.const 0x123456789abcdef
    ;; TRICORE: add.a  a15, a2
    ;; TRICORE-NEXT: j  #0x{{[0-9a-f]+}}
    ;; TRICORE: fcall
    i64.store
  )
)
