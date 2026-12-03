(module
  (type $unused_0 (func))
  (type $unused_1 (func))
  (type $unused_2 (func))
  (type $unused_3 (func))
  (type $unused_4 (func))
  (type $unused_5 (func))
  (type $unused_6 (func))
  (type $unused_7 (func))
  (type $unused_8 (func))
  (type $unused_9 (func))
  (type $unused_10 (func))
  (type $unused_11 (func))
  (type $unused_12 (func))
  (type $unused_13 (func))
  (type $unused_14 (func))
  (type $unused_15 (func))
  (type $unused_16 (func))
  (type $unused_17 (func))
  (type $unused_18 (func))
  (type $unused_19 (func))
  (type $unused_20 (func))
  (type $unused_21 (func))
  (type $unused_22 (func))
  (type $unused_23 (func))
  (type $unused_24 (func))
  (type $unused_25 (func))
  (type $unused_26 (func))
  (type $unused_27 (func))
  (type $unused_28 (func))
  (type $unused_29 (func))
  (type $unused_30 (func))
  (type $unused_31 (func))
  (type $unused_32 (func))
  (type $unused_33 (func))
  (type $unused_34 (func))
  (type $unused_35 (func))
  (type $unused_36 (func))
  (type $unused_37 (func))
  (type $unused_38 (func))
  (type $unused_39 (func))
  (type $unused_40 (func))
  (type $unused_41 (func))
  (type $unused_42 (func))
  (type $unused_43 (func))
  (type $unused_44 (func))
  (type $unused_45 (func))
  (type $unused_46 (func))
  (type $unused_47 (func))
  (type $unused_48 (func))
  (type $unused_49 (func))
  (type $unused_50 (func))
  (type $unused_51 (func))
  (type $unused_52 (func))
  (type $unused_53 (func))
  (type $unused_54 (func))
  (type $unused_55 (func))
  (type $unused_56 (func))
  (type $unused_57 (func))
  (type $unused_58 (func))
  (type $unused_59 (func))
  (type $unused_60 (func))
  (type $unused_61 (func))
  (type $unused_62 (func))
  (type $unused_63 (func))
  (type $unused_64 (func))
  (type $unused_65 (func))
  (type $unused_66 (func))
  (type $unused_67 (func))
  (type $unused_68 (func))
  (type $unused_69 (func))
  (type $unused_70 (func))
  (type $unused_71 (func))
  (type $unused_72 (func))
  (type $unused_73 (func))
  (type $unused_74 (func))
  (type $unused_75 (func))
  (type $unused_76 (func))
  (type $unused_77 (func))
  (type $unused_78 (func))
  (type $unused_79 (func))
  (type $unused_80 (func))
  (type $unused_81 (func))
  (type $unused_82 (func))
  (type $unused_83 (func))
  (type $unused_84 (func))
  (type $unused_85 (func))
  (type $unused_86 (func))
  (type $unused_87 (func))
  (type $unused_88 (func))
  (type $unused_89 (func))
  (type $unused_90 (func))
  (type $unused_91 (func))
  (type $unused_92 (func))
  (type $unused_93 (func))
  (type $unused_94 (func))
  (type $unused_95 (func))
  (type $unused_96 (func))
  (type $unused_97 (func))
  (type $unused_98 (func))
  (type $unused_99 (func))
  (type $unused_100 (func))
  (type $unused_101 (func))
  (type $unused_102 (func))
  (type $unused_103 (func))
  (type $unused_104 (func))
  (type $unused_105 (func))
  (type $unused_106 (func))
  (type $unused_107 (func))
  (type $unused_108 (func))
  (type $unused_109 (func))
  (type $unused_110 (func))
  (type $unused_111 (func))
  (type $unused_112 (func))
  (type $unused_113 (func))
  (type $unused_114 (func))
  (type $unused_115 (func))
  (type $unused_116 (func))
  (type $unused_117 (func))
  (type $unused_118 (func))
  (type $unused_119 (func))
  (type $unused_120 (func))
  (type $unused_121 (func))
  (type $unused_122 (func))
  (type $unused_123 (func))
  (type $unused_124 (func))
  (type $unused_125 (func))
  (type $unused_126 (func))
  (type $unused_127 (func))
  (type $call_type (func (param i32) (result i32)))
  (table 128 funcref)
  (func $indirect_target (type $call_type)
    local.get 0)
  (elem (i32.const 0) $indirect_target)

  (func (export "eqz_i32") (param i32) (result i32)
    local.get 0
    i32.eqz)
  (func (export "eq_zero_i64") (param i64) (result i32)
    local.get 0
    i64.const 0
    i64.eq)
  (func (export "zero_lt_i32") (param i32) (result i32)
    i32.const 0
    local.get 0
    i32.lt_s)

  (func (export "add_i32_128") (param i32) (result i32)
    local.get 0
    i32.const 128
    i32.add)
  (func (export "sub_i32_128") (param i32) (result i32)
    local.get 0
    i32.const 128
    i32.sub)
  (func (export "add_i64_2p31") (param i64) (result i64)
    local.get 0
    i64.const 2147483648
    i64.add)
  (func (export "sub_i64_2p31") (param i64) (result i64)
    local.get 0
    i64.const 2147483648
    i64.sub)
  (func (export "sub_i64_128") (param i64) (result i64)
    local.get 0
    i64.const 128
    i64.sub)
  (func (export "add_i32_8") (param i32) (result i32)
    local.get 0
    i32.const 8
    i32.add)
  (func (export "add_i32_const_left") (param i32) (result i32)
    i32.const -8
    local.get 0
    i32.add)
  (func (export "add_i64_8") (param i64) (result i64)
    local.get 0
    i64.const 8
    i64.add)
  (func (export "add_i64_min_disp") (param i64) (result i64)
    local.get 0
    i64.const -2147483648
    i64.add)
  (func (export "add_i64_min") (param i64) (result i64)
    local.get 0
    i64.const 0x8000000000000000
    i64.add)
  (func (export "add_i32_regs") (param i32 i32) (result i32)
    local.get 0
    local.get 1
    i32.add)
  (func (export "add_i64_regs") (param i64 i64) (result i64)
    local.get 0
    local.get 1
    i64.add)
  (func (export "add_i32_regs_then_8") (param i32 i32) (result i32)
    local.get 0
    local.get 1
    i32.add
    i32.const 8
    i32.add)

  (func (export "div_s_i32") (param i32 i32) (result i32)
    local.get 0
    local.get 1
    i32.div_s)
  (func (export "rem_s_i32") (param i32 i32) (result i32)
    local.get 0
    local.get 1
    i32.rem_s)
  (func (export "div_u_i32") (param i32 i32) (result i32)
    local.get 0
    local.get 1
    i32.div_u)
  (func (export "rem_u_i32") (param i32 i32) (result i32)
    local.get 0
    local.get 1
    i32.rem_u)
  (func (export "div_s_i64") (param i64 i64) (result i64)
    local.get 0
    local.get 1
    i64.div_s)
  (func (export "rem_s_i64") (param i64 i64) (result i64)
    local.get 0
    local.get 1
    i64.rem_s)
  (func (export "div_u_i64") (param i64 i64) (result i64)
    local.get 0
    local.get 1
    i64.div_u)
  (func (export "rem_u_i64") (param i64 i64) (result i64)
    local.get 0
    local.get 1
    i64.rem_u)

  (func (export "select_falsy_zero") (param i32 i32) (result i32)
    local.get 0
    i32.const 0
    local.get 1
    select)
  (func (export "select_truthy_const") (param i32 i32) (result i32)
    i32.const 7
    local.get 0
    local.get 1
    select)

  (func (export "call_indirect_small") (param i32) (result i32)
    local.get 0
    i32.const 0
    call_indirect (type $call_type))
  (func (export "call_indirect_oob") (param i32) (result i32)
    local.get 0
    i32.const 128
    call_indirect (type $call_type))
  (func (export "call_indirect_unlinked") (param i32) (result i32)
    local.get 0
    i32.const 1
    call_indirect (type $call_type))
)

(assert_return (invoke "eqz_i32" (i32.const 0)) (i32.const 1))
(assert_return (invoke "eqz_i32" (i32.const 7)) (i32.const 0))
(assert_return (invoke "eq_zero_i64" (i64.const 0)) (i32.const 1))
(assert_return (invoke "eq_zero_i64" (i64.const 1)) (i32.const 0))
(assert_return (invoke "zero_lt_i32" (i32.const 1)) (i32.const 1))
(assert_return (invoke "zero_lt_i32" (i32.const -1)) (i32.const 0))

(assert_return (invoke "add_i32_128" (i32.const -129)) (i32.const -1))
(assert_return (invoke "sub_i32_128" (i32.const 256)) (i32.const 128))
(assert_return (invoke "add_i64_2p31" (i64.const 1)) (i64.const 2147483649))
(assert_return (invoke "sub_i64_2p31" (i64.const 2147483650)) (i64.const 2))
(assert_return (invoke "sub_i64_128" (i64.const 256)) (i64.const 128))
(assert_return (invoke "add_i32_8" (i32.const 20)) (i32.const 28))
(assert_return (invoke "add_i32_const_left" (i32.const 20)) (i32.const 12))
(assert_return (invoke "add_i64_8" (i64.const 20)) (i64.const 28))
(assert_return (invoke "add_i64_min_disp" (i64.const 0)) (i64.const -2147483648))
(assert_return (invoke "add_i64_min" (i64.const 1)) (i64.const 0x8000000000000001))
(assert_return (invoke "add_i32_regs" (i32.const 20) (i32.const 22)) (i32.const 42))
(assert_return (invoke "add_i64_regs" (i64.const 20) (i64.const 22)) (i64.const 42))
(assert_return (invoke "add_i32_regs_then_8" (i32.const 20) (i32.const 22)) (i32.const 50))

(assert_trap (invoke "div_s_i32" (i32.const 0x80000000) (i32.const -1)) "integer overflow")
(assert_return (invoke "div_s_i32" (i32.const 84) (i32.const 7)) (i32.const 12))
(assert_return (invoke "rem_s_i32" (i32.const 0x80000000) (i32.const -1)) (i32.const 0))
(assert_return (invoke "rem_s_i32" (i32.const 85) (i32.const 7)) (i32.const 1))
(assert_return (invoke "div_u_i32" (i32.const 0x80000000) (i32.const -1)) (i32.const 0))
(assert_return (invoke "rem_u_i32" (i32.const 0x80000000) (i32.const -1)) (i32.const 0x80000000))
(assert_trap (invoke "div_s_i64" (i64.const 0x8000000000000000) (i64.const -1)) "integer overflow")
(assert_return (invoke "div_s_i64" (i64.const -84) (i64.const 7)) (i64.const -12))
(assert_return (invoke "rem_s_i64" (i64.const 0x8000000000000000) (i64.const -1)) (i64.const 0))
(assert_return (invoke "rem_s_i64" (i64.const -85) (i64.const 7)) (i64.const -1))
(assert_return (invoke "div_u_i64" (i64.const 0x8000000000000000) (i64.const -1)) (i64.const 0))
(assert_return (invoke "rem_u_i64" (i64.const 0x8000000000000000) (i64.const -1)) (i64.const 0x8000000000000000))

(assert_return (invoke "select_falsy_zero" (i32.const 29) (i32.const 0)) (i32.const 0))
(assert_return (invoke "select_falsy_zero" (i32.const 29) (i32.const 2)) (i32.const 29))
(assert_return (invoke "select_truthy_const" (i32.const 29) (i32.const 0)) (i32.const 29))
(assert_return (invoke "select_truthy_const" (i32.const 29) (i32.const 3)) (i32.const 7))

(assert_return (invoke "call_indirect_small" (i32.const 42)) (i32.const 42))
(assert_trap (invoke "call_indirect_oob" (i32.const 42)) "Indirect call out of bounds")
(assert_trap (invoke "call_indirect_unlinked" (i32.const 42)) "Indirect call performed with wrong signature")
