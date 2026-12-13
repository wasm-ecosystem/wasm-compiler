(module
  (memory 1)
  (func (export "test") (result i64)
    ;; Saturate TriCore's local-register allocation, leaving its six scratch registers.
    (local i32 i32 i32 i32 i32 i32 i32 i32 i32 i32)
    block (result i64)
      i64.const 1
      ;; These eager results occupy D0, D1 and D2 before the branch result is prepared.
      memory.size
      memory.size
      memory.size
      i32.const 0
      i32.load
      i32.add
      i32.add
      i32.add
      ;; Preparing E2 must spill the live D2 value outside D2/D3, before emitting the load.
      br_if 0
    end))

(assert_return (invoke "test") (i64.const 1))
