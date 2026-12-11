(module
  (func $callee (param i32 i32) (result i32)
    (i32.add (local.get 0) (local.get 1)))

  (func $caller (param i32) (result i32)
    (local i32 i32 i32 i32 i32 i32 i32 i32 i32 i32
           i32 i32 i32 i32 i32 i32 i32 i32 i32 i32 i32)
    (local.set 1 (local.get 0))
    (local.set 2 (local.get 0))
    (local.set 3 (local.get 0))
    (local.set 4 (local.get 0))
    (local.set 5 (local.get 0))
    (local.set 6 (local.get 0))
    (local.set 7 (local.get 0))
    (local.set 8 (local.get 0))
    (local.set 9 (local.get 0))
    (local.set 10 (local.get 0))
    (local.set 11 (local.get 0))
    (local.set 12 (local.get 0))
    (local.set 13 (local.get 0))
    (local.set 14 (local.get 0))
    (local.set 15 (local.get 0))
    (local.set 16 (local.get 0))
    (local.set 17 (local.get 0))
    (local.set 18 (local.get 0))
    (local.set 19 (local.get 0))
    (local.set 20 (local.get 0))
    (local.set 21 (local.get 0))

    ;; Keep the internal ABI targets w19/w8 live in argument two.
    ;; Its balanced subtree needs five scratch registers, spilling argument one.
    (call $callee
      (i32.add (i32.const 10) (i32.const 7))
      (i32.add
        (i32.add
          (i32.add
            (i32.add
              (i32.add
                (i32.add
                  (i32.add (local.get 2) (local.get 3))
                  (i32.add (local.get 4) (local.get 5)))
                (i32.add
                  (i32.add (local.get 6) (local.get 7))
                  (i32.add (local.get 8) (local.get 9))))
              (i32.add
                (i32.add
                  (i32.add (local.get 10) (local.get 11))
                  (i32.add (local.get 12) (local.get 13)))
                (i32.add
                  (i32.add (local.get 14) (local.get 15))
                  (i32.add (local.get 16) (local.get 17)))))
            (i32.add
              (i32.add
                (i32.add
                  (i32.add (local.get 18) (local.get 19))
                  (i32.add (local.get 20) (local.get 21)))
                (i32.add
                  (i32.add (local.get 2) (local.get 3))
                  (i32.add (local.get 4) (local.get 5))))
              (i32.add
                (i32.add
                  (i32.add (local.get 6) (local.get 7))
                  (i32.add (local.get 8) (local.get 9)))
                (i32.add
                  (i32.add (local.get 10) (local.get 11))
                  (i32.add (local.get 12) (local.get 13))))))
          (local.get 1))
        (local.get 0))))

  (func (export "invoke") (param i32) (result i32)
    (call $caller (local.get 0))))

(assert_return (invoke "invoke" (i32.const 1)) (i32.const 51))
(assert_return (invoke "invoke" (i32.const 16777217)) (i32.const 570425395))
