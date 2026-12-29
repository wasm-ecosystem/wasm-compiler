///
/// @file EhFrame.hpp
/// @copyright Copyright (C) 2025 Bayerische Motoren Werke Aktiengesellschaft (BMW AG)
/// SPDX-License-Identifier: Apache-2.0
///
#ifndef EHFRAME_HPP
#define EHFRAME_HPP

#include <cstdint>

namespace vb {
namespace eh_frame {

/// @brief Backend-specific initial unwind rules for the CIE
struct EntryRules final {
  uint8_t stackPointerRegister;       ///< CFI register number for SP
  uint8_t returnAddressRegister;      ///< CFI return-address column
  uint32_t cfaOffset;                 ///< Entry CFA offset in bytes
  uint32_t returnAddressOffsetFactor; ///< Zero for a register, otherwise the factored stack offset
  uint8_t alignmentMagnitude;         ///< Magnitude of the negative data alignment factor
};

/// @brief Supported CFI instruction
enum class CfiOpcode : uint8_t {
  AdvanceLoc,              ///< Advance the PC
  Offset,                  ///< Set a register recovery offset
  SameValue,               ///< Recover a register from its current value
  DefCfa,                  ///< Set the CFA register and offset
  DefCfaRegister,          ///< Set the CFA register
  DefCfaOffset,            ///< Set the CFA offset
  ReturnAddressExpression, ///< Locate the return address at a register plus a displacement
};

/// @brief Operands for the CFI offset instruction
struct CfiOffsetOperands final {
  uint32_t registerNumber; ///< Register whose recovery rule is set
  uint32_t offsetFactor;   ///< Stack offset factor
};

/// @brief Operands for the CFI define-CFA instruction
struct CfiDefCfaOperands final {
  uint32_t registerNumber; ///< Register used as the CFA base
  uint32_t byteOffset;     ///< CFA offset in bytes
};

/// @brief Address expression supported for spilled return addresses
struct CfiAddressOperands final {
  uint32_t baseRegister; ///< Base register
  int32_t displacement;  ///< Signed byte displacement
};

/// @brief Instruction operands; CfiOpcode identifies the active member
union CfiOperands final {
  uint32_t advanceLoc;        ///< PC delta for AdvanceLoc
  uint32_t registerNumber;    ///< Register number for single-register instructions
  uint32_t cfaOffset;         ///< CFA byte offset for DefCfaOffset
  CfiOffsetOperands offset;   ///< Register and factor for Offset
  CfiDefCfaOperands defCfa;   ///< Register and byte offset for DefCfa
  CfiAddressOperands address; ///< Address for ReturnAddressExpression
};

/// @brief Decoded CFI instruction
class CfiInstruction final {
public:
  CfiOpcode opcode{CfiOpcode::AdvanceLoc}; ///< Operation and operand discriminator
  uint32_t pc{0U};                         ///< Effective machine-code offset
  CfiOperands operands{};                  ///< Operands for the selected operation
};

/// @brief Binary format constants shared by the encoder and decoder
constexpr uint8_t pcOffsetSize{4U};                    ///< Machine-code offset width
constexpr uint8_t recordLengthSize{4U};                ///< Record length width
constexpr uint8_t ciePointerSize{recordLengthSize};    ///< CIE pointer width
constexpr uint8_t functionIndexSize{recordLengthSize}; ///< Function index width
constexpr uint8_t dataAlignmentMagnitude{8U};          ///< Magnitude of the negative CIE data alignment factor
constexpr uint8_t cfiNop{0x00U};                       ///< NOP opcode
constexpr uint8_t cfiAdvanceLoc1{0x02U};               ///< One-byte advance opcode
constexpr uint8_t cfiAdvanceLoc2{0x03U};               ///< Two-byte advance opcode
constexpr uint8_t cfiAdvanceLoc4{0x04U};               ///< Four-byte advance opcode
constexpr uint8_t cfiOffsetExtended{0x05U};            ///< Extended offset opcode
constexpr uint8_t cfiSameValue{0x08U};                 ///< Same-value opcode
constexpr uint8_t cfiDefCfa{0x0CU};                    ///< Define-CFA opcode
constexpr uint8_t cfiDefCfaRegister{0x0DU};            ///< Define-CFA-register opcode
constexpr uint8_t cfiDefCfaOffset{0x0EU};              ///< Define-CFA-offset opcode
constexpr uint8_t cfiExpression{0x10U};                ///< Register address-expression opcode
constexpr uint8_t dwarfOpBreg0{0x70U};                 ///< First DW_OP_breg opcode
constexpr uint8_t dwarfOpBreg31{0x8FU};                ///< Last DW_OP_breg opcode
constexpr uint8_t cfiAdvanceLocPrimary{0x40U};         ///< Primary advance opcode
constexpr uint8_t cfiOffsetPrimary{0x80U};             ///< Primary offset opcode
constexpr uint32_t cfiOperandMask{0x3FU};              ///< Primary operand mask

} // namespace eh_frame
} // namespace vb

#endif
