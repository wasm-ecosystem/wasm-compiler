///
/// @file aarch64_assembler.hpp
/// @copyright Copyright (C) 2025 Bayerische Motoren Werke Aktiengesellschaft (BMW AG)
/// SPDX-License-Identifier: Apache-2.0
/// Licensed under the Apache License, Version 2.0 (the "License");
/// you may not use this file except in compliance with the License.
/// You may obtain a copy of the License at
///
///     http://www.apache.org/licenses/LICENSE-2.0
///
/// Unless required by applicable law or agreed to in writing, software
/// distributed under the License is distributed on an "AS IS" BASIS,
/// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
/// See the License for the specific language governing permissions and
/// limitations under the License.
///
#ifndef AARCH64_ASSEMBLER_HPP
#define AARCH64_ASSEMBLER_HPP

#include <cstdint>

#include "aarch64_encoding.hpp"
#include "aarch64_instruction.hpp"
#include "aarch64_relpatchobj.hpp"

#include "src/core/common/FunctionRef.hpp"
#include "src/core/common/Span.hpp"
#include "src/core/common/TrapCode.hpp"
#include "src/core/compiler/common/ModuleInfo.hpp"
#include "src/core/compiler/common/RegMask.hpp"
#include "src/core/compiler/common/SafeInt.hpp"
#include "src/core/compiler/common/VariableStorage.hpp"

namespace vb {
namespace aarch64 {
// coverity[autosar_cpp14_m3_2_3_violation]
class AArch64_Backend;

///
/// @brief Assembler class that emits machine code, controlled by the backend
///
class AArch64_Assembler {
public:
  /// @brief Register-zero condition that triggers a conditional trap.
  enum class RegZeroCondition : uint8_t { ZERO, NONZERO };

  ///
  /// @brief Construct a new assembler instance for AArch64
  ///
  /// @param backend
  /// @param binary
  /// @param moduleInfo
  AArch64_Assembler(AArch64_Backend &backend, MemWriter &binary, ModuleInfo &moduleInfo) VB_NOEXCEPT;

  ///
  /// @brief Set the current function's stack frame size
  ///
  /// Includes temporary variables, local variables, return address and parameters in that order)
  ///
  /// @param frameSize New function frame size
  /// @param temporary Whether function frame size adjustment is only performed conditionally (temporary = true; e.g.
  /// wrapped in a conditional branch)
  /// @param mayRemoveLocals Whether this function can remove locals (e.g. right before a return)
  void setStackFrameSize(uint32_t const frameSize, bool const temporary = false, bool const mayRemoveLocals = false);

  ///
  /// @brief Correctly align the stack frame size
  ///
  /// @param frameSize Stack frame size to align
  /// @return uint32_t Aligned stack frame size
  uint32_t alignStackFrameSize(uint32_t const frameSize) const VB_NOEXCEPT;

#if ACTIVE_STACK_OVERFLOW_CHECK
  ///
  /// @brief Check whether the stack pointer is below the stack fence; if so, trap with TrapCode::STACKFENCEBREACHED
  ///
  /// @param scratchReg Register to use as a scratch register
  void checkStackFence(REG const scratchReg);
#endif

#if MAX_WASM_STACKSIZE_BEFORE_NATIVE_CALL != 0 && !ACTIVE_STACK_OVERFLOW_CHECK
  /// @brief Trap if the passive-mode stack budget for entering native code is exhausted.
  /// @param scratchReg Register to use as a scratch register
  void checkNativeStackFence(REG const scratchReg) const;
#endif

  ///
  /// @brief Stack probing mechanism similar to Windows' _chkstk() function
  /// This function probes a newly allocated stack portion page by page so auto-extension via guard pages is correctly
  /// triggered
  ///
  /// @param delta By how much the stack pointer will be decreased
  /// @param scratchReg1 Scratch register this routine can use
  /// @param scratchReg2 Scratch register this routine can use
  void probeStack(uint32_t const delta, REG const scratchReg1, REG const scratchReg2) const;

  ///
  /// @brief Return type of selectInstr that contains a resulting Storage (representation of variable location) and
  /// whether the instruction switched arguments if it is commutative
  ///
  class ActionResult final {
  public:
    /// @brief Resulting VariableStorage representing the location where the output of the instruction is placed
    VariableStorage storage;
    /// @brief Whether the instructions input arguments were swapped (only possible if the input sources are set
    /// commutative)
    bool reversed = false;
  };

  ///
  /// @brief Selects an instruction for input StackElements from an array of abstract instructions and writes machine
  /// code to the output binary
  ///
  /// For a given "source" and "destination" VariableStorage and a list of potentially usable instructions in the form of
  /// AbstrInstr, choose the first instruction that matches the inputs. This means that "cheaper" instructions, i.e.
  /// those using immediate values, should be ordered before more expensive ones. If none of the instructions matches
  /// the given arguments, the arguments are, one by one, lifted (loaded into registers). The caller must ensure that at
  /// least one instruction is able to match both arguments (either directly after calling or by lifting one or both
  /// arguments). As soon as one of the instructions matches both arguments, machine code is produced and the resulting
  /// VariableStorage is returned, including a flag whether the arguments were reversed. (Important for "commutative"
  /// comparisons, where the condition then has to be reversed) An optional targetHint specifies where the target can be
  /// written, this function does not guarantee that it will actually write the result to that abstract storage
  /// location. If a targetHint is given, it is automatically assumed to be writable, irrespective of whether it
  /// actually is. protRegs specifies a mask of registers that must not be used for lifting
  ///
  /// @param instructions Reference to an array of instructions. Instructions have to be consistent in regard to their
  /// input and output types, arity and commutation
  /// @param inputStorages variable storage of input operands.
  /// @param startedAsWritableScratchReg whether reg in input storage is writable scratch register.
  /// @param targetHint Optional target hint that can be used as a scratch register if it is appropiate (Must be nullptr
  /// for readonly instructions like CMP; can optionally be nullptr in all other cases)
  /// @param protRegs Protected register mask (i.e. which registers not to use)
  /// @param presFlags @see Common::reqScratchRegProt presFlags
  /// @return ActionResult Indicating whether the instruction inputs were switched (reversed) and where the result of
  /// the instruction nis now stored
  ActionResult selectInstr(Span<AbstrInstr const> const &instructions, std::array<VariableStorage, 2U> &inputStorages,
                           std::array<bool const, 2> const startedAsWritableScratchReg, StackElement const *const targetHint, RegMask const protRegs,
                           bool const presFlags) VB_THROW;

  ///
  /// @brief Emit a JMP instruction with an undefined dummy-offset that must be patched later
  ///
  /// @param conditionCode Condition code for which to branch (CC::NONE for unconditional JMP)
  /// @return RelPatchObj RelPatchObj that will be used to patch the target
  RelPatchObj prepareJMP(CC const conditionCode = CC::NONE) const;

  ///
  /// @brief Emit a JMP instruction with an undefined dummy-offset that must be patched later if the given 64-bit GPR is
  /// zero
  ///
  /// @param reg 64-bit GPR to compare to zero
  /// @param is64 If a 64-bit comparison/register shall be used
  /// @return RelPatchObj RelPatchObj that will be used to patch the target
  RelPatchObj prepareJMPIfRegIsZero(REG const reg, bool const is64) const;

  ///
  /// @brief Emit a JMP instruction with an undefined dummy-offset that must be patched later if the given 64-bit GPR is
  /// not zero
  ///
  /// @param reg 64-bit GPR to compare to zero
  /// @param is64 If a 64-bit comparison/register shall be used
  /// @return RelPatchObj RelPatchObj that will be used to patch the target
  RelPatchObj prepareJMPIfRegIsNotZero(REG const reg, bool const is64) const;

  ///
  /// @brief Emit an ADR instruction with an undefined dummy-offset that must be patched later
  ///
  /// @param targetReg Register to put the resulting address into
  /// @return RelPatchObj RelPatchObj that will be used to patch the target
  RelPatchObj prepareADR(REG const targetReg) const;

  ///
  /// @brief Emits instructions that will raise a Wasm trap
  ///
  /// @param trapCode Identifier for the trap reason (will be passed to TrapException)
  /// If trapCode == TrapCode::NONE, trapCode in TrapReg will be used.
  void TRAP(TrapCode const trapCode) const;

  ///
  /// @brief Emits instructions that will conditionally raise a Wasm trap based on the conditionCode and the current CPU
  /// status flags
  ///
  /// @param trapCode Identifier for the trap reason (will be passed to TrapException)
  /// If trapCode == TrapCode::NONE, trapCode in TrapReg will be used.
  /// @param conditionCode Condition code in which case to trap
  void cTRAP(TrapCode const trapCode, CC const conditionCode) const;

  ///
  /// @brief Emits a Wasm trap when the GPR's zero state matches the given condition, without modifying CPU status flags
  ///
  /// @param trapCode Identifier for the trap reason (will be passed to TrapException)
  /// @param reg GPR to test
  /// @param condition Whether to trap if the GPR is zero or nonzero
  /// @param is64 Whether to test the full 64-bit register
  void cTRAPIfRegMatchesZero(TrapCode const trapCode, REG const reg, RegZeroCondition const condition, bool const is64) const;

  ///
  /// @brief Efficiently move an immediate value to a general purpose register
  ///
  /// Moves irrespective of what this register is currently containing, will not spill another register
  ///
  /// @param is64 Target register size
  /// @param reg Register to move the immediate to
  /// @param imm Immediate value to move to the register (upper 4 bytes will be ignored if is64 is false)
  void MOVimm(bool const is64, REG const reg, uint64_t const imm) const;

  ///
  /// @brief Efficiently move a 32-bit immediate value to a general purpose register
  ///
  /// @param reg Register to move the immediate to
  /// @param imm Immediate value to move to the register
  inline void MOVimm32(REG const reg, uint32_t const imm) const {
    MOVimm(false, reg, static_cast<uint64_t>(imm));
  }

  ///
  /// @brief Efficiently move a 64-bit immediate value to a general purpose register
  ///
  /// @param reg Register to move the immediate to
  /// @param imm Immediate value to move to the register
  inline void MOVimm64(REG const reg, uint64_t const imm) const {
    MOVimm(true, reg, imm);
  }

  ///
  /// @brief Emit an unsigned integer load with an unscaled signed byte offset
  ///
  /// @param byteWidth Number of bytes to load: 1, 2, 4 or 8
  /// @param targetReg Destination GPR
  /// @param baseReg Memory base register
  /// @param byteOffset Signed byte offset checked to fit [-256, 255], without alignment restrictions
  void LDUR_T_deref_N_unscSImm9(uint32_t const byteWidth, REG const targetReg, REG const baseReg, SafeInt<9U> const byteOffset) const;

  ///
  /// @brief Emit an integer store with an unscaled signed byte offset
  ///
  /// @param byteWidth Number of bytes to store: 1, 2, 4 or 8
  /// @param sourceReg Source GPR
  /// @param baseReg Memory base register
  /// @param byteOffset Signed byte offset checked to fit [-256, 255], without alignment restrictions
  void STUR_T_deref_N_unscSImm9(uint32_t const byteWidth, REG const sourceReg, REG const baseReg, SafeInt<9U> const byteOffset) const;

  ///
  /// @brief Moves an immediate floating-point value to a floating-point register
  ///
  /// Values with an FMOV modified-immediate encoding are moved directly. Other values are materialized in a temporary
  /// general-purpose register before being moved to the floating-point register.
  ///
  /// @param is64 Target register size
  /// @param reg Register to move the immediate to
  /// @param rawFloatImm Immediate floating point value to be moved (bit_cast to uint32_t or uint64_t, respectively and
  /// static_cast to uint64_t)
  void MOVFloatImm(bool const is64, REG const reg, uint64_t const rawFloatImm) const;

  ///
  /// @brief Adds a constant value to a general purpose register
  ///
  /// @param reg Which register to add the value to
  /// @param delta Signed value to add to the register
  /// @param is64 Whether this is a 64-bit operation
  /// @param protRegs Protected register mask
  /// @param intermReg Register to use if an intermediate scratch register is needed
  void addImmToReg(REG const reg, int64_t const delta, bool const is64, RegMask const protRegs = RegMask::none(), REG intermReg = REG::NONE) const;

  ///
  /// @brief Adds a constant value to a general purpose register
  ///
  /// @param dstReg Which register to store the add result
  /// @param srcReg Which register to store the add source
  /// @param delta Signed value to add to the register
  /// @param is64 Whether this is a 64-bit operation
  void addImmToReg(REG const dstReg, REG const srcReg, int64_t const delta, bool const is64) const;

  ///
  /// @brief Moves the value of the stack pointer to a general purpose register
  ///
  /// @param reg Register to move the stack pointer to
  inline void movSPToReg(REG const reg) const {
    // Encoding of MOV reg, SP is ADD reg, SP, #0
    // Wrapper it to use move for more straightforward meaning
    INSTR(ADD_xD_xN_imm12zxols12).setD(reg).setN(REG::SP).setImm12zx(SafeUInt<12U>::fromConst<0>())();
  }
  ///
  /// @brief Moves a general purpose register value to the stack pointer
  ///
  /// @param reg Register to move to the stack pointer
  inline void movRegToSP(REG const reg) const {
    // Encoding of MOV SP, reg is ADD SP, reg, #0
    // Wrapper it to use move for more straightforward meaning
    INSTR(ADD_xD_xN_imm12zxols12).setD(REG::SP).setN(reg).setImm12zx(SafeUInt<12U>::fromConst<0>())();
  }

  ///
  /// @brief Adds a constant value up to 2^24-1 (which can be encoded in 24 bits) to a general purpose register
  ///
  /// @param dstReg Which register to add the value to (or destination register if srcReg is explicitly given)
  /// @param delta Signed value to add to the register
  /// @param is64 Whether this is a 64-bit operation
  /// @param srcReg Optional source register, if REG::NONE is passed, dst is src
  void addImm24ToReg(REG const dstReg, int32_t const delta, bool const is64, REG srcReg = REG::NONE) const;

  ///
  /// @brief Generates an instruction instance from an OPCode targeting the binary of the assembler
  ///
  /// @param opcode OPCode template of the instruction
  /// @return Instruction instance that can be emitted
  Instruction INSTR(OPCodeTemplate const opcode) const VB_NOEXCEPT;

  ///
  /// @brief Generates an instruction instance from an AbstrInstr targeting the binary of the assembler
  ///
  /// @param abstrInstr Abstract instruction representation of the instruction
  /// @return Instruction instance that can be emitted
  Instruction INSTR(AbstrInstr const abstrInstr) const VB_NOEXCEPT;

  ///
  /// @brief Patch or modify the instruction in binary starting at a given offset
  ///
  /// @param binary Binary where this instruction is located in
  /// @param offset Offset at which the instruction starts in the binary
  /// @param lambda Function that can modify the lvalue instruction in place
  static void patchInstructionAtOffset(MemWriter &binary, uint32_t const offset, FunctionRef<void(Instruction &instruction)> const &lambda);

  /// @brief map to cache last trap instruction offset for each trap code
  class LastTrapPositionMap {
    std::array<uint32_t, static_cast<uint32_t>(TrapCode::MAX_TRAP_CODE) + 1U> data_; ///< array like map to storage last trap position.

  public:
    /// @brief get last trap instruction offset.
    /// @param trapCode target trap code.
    /// @param currentPosition current binary position.
    /// @param position output parameter, if return true, it is a valid last trap instruction offset.
    /// last trap instruction offset is instruction offset of load trapCode to TrapReg. If the trapCode ==
    /// TrapCode::NONE, instruction offset of trap.
    /// @return true if there are valid last trap JIT code postion.
    bool get(TrapCode const trapCode, uint32_t const currentPosition, uint32_t &position) const VB_NOEXCEPT {
      position = data_[static_cast<size_t>(trapCode)];
      return (position != 0U) && in_range<21U>(static_cast<int64_t>(currentPosition) - static_cast<int64_t>(position));
    }
    /// @brief get last trap instruction offset.
    /// @param trapCode target trap code.
    /// @param pos instruction offset of load trapCode to TrapReg. If the trapCode == TrapCode::NONE, instruction offset
    /// of trap.
    void set(TrapCode const trapCode, uint32_t const pos) VB_NOEXCEPT {
      data_[static_cast<size_t>(trapCode)] = pos;
    }
  };

  ///
  /// @brief Converts an ArgType to its MachineType
  ///
  /// @param argType Input ArgType
  /// @return MachineType
  static MachineType getMachineTypeFromArgType(ArgType const argType) VB_NOEXCEPT;

  ///
  /// @brief Checks whether an integer or floating-point immediate can be materialized in one AArch64 instruction
  ///
  /// @details Integer values are accepted when they have a logical-immediate, MOVZ, or MOVN encoding. Floating-point values
  /// are accepted when FMOV can encode their raw IEEE-754 bit pattern, including positive zero.
  ///
  /// @param machineType Type of the value represented by rawImmediate
  /// @param rawImmediate Raw bit representation of the immediate value
  /// @return bool Whether the immediate can be materialized in one instruction
  ///
  static bool isImmediateEncodableInOneInstruction(MachineType const machineType, uint64_t const rawImmediate) VB_NOEXCEPT;

private:
  AArch64_Backend &backend_;                     ///< Reference to the backend instance
  MemWriter &binary_;                            ///< Reference to the output binary
  ModuleInfo &moduleInfo_;                       ///< Reference to the module info struct
  mutable LastTrapPositionMap lastTrapPosition_; ///< Trap code position. It can be reused to reduce code size

  ///
  /// @brief Determines whether an element matches a given ArgType
  ///
  /// e.g. A VariableStorage representing a 32-bit integer will only match a 32-bit integer ArgType and no 64-bit integer
  /// types or floating point ArgTypes
  ///
  /// @param argType ArgType to match
  /// @param storage VariableStorage to compare
  /// @return bool Whether the element and ArgType match
  bool elementFitsArgType(ArgType const argType, VariableStorage const &storage) const VB_NOEXCEPT;

  ///
  /// @brief Emits machine code (assembles the instruction) in the corresponding encoding for the given instruction and
  /// source and destination StackElements
  ///
  /// Caller must ensure that the instruction and its destination and sources match
  ///
  /// @param actionArg Abstract representation of an AArch64 instruction
  /// @param dest Representation of a register or memory location the instruction should use as destination
  /// @param src0 Representation of the first source of the instruction
  /// @param src1 Representation of the second source of the instruction, can be nullptr if the instruction allows
  void emitActionArg(AbstrInstr const actionArg, VariableStorage const &dest, VariableStorage const &src0, VariableStorage const &src1);

  ///
  /// @brief Identifies the AArch64 instruction encoding selected for an integer immediate.
  ///
  enum class IntegerImmediateEncodingKind : uint8_t {
    LOGICAL, ///< Logical-immediate MOV encoding.
    MOVZ,    ///< Move-wide-with-zero MOV encoding.
    MOVN,    ///< Move-wide-with-not MOV encoding.
  };

  ///
  /// @brief Describes the selected AArch64 integer-immediate encoding.
  ///
  /// @details The encoding kind selects the active data member.
  ///
  // coverity[autosar_cpp14_a11_0_1_violation]
  struct IntegerImmediateInfo final {
    IntegerImmediateEncodingKind kind{IntegerImmediateEncodingKind::MOVZ}; ///< Selected integer-immediate encoding.

    /// @brief Data for the selected integer-immediate encoding.
    union Data {
      /// @brief Logical-immediate instruction operand.
      struct Logical final {
        uint64_t encoding; ///< Encoded logical-immediate operand.
      };
      Logical logical; ///< Logical-immediate instruction operand.

      /// @brief Move-wide instruction operands.
      struct MoveWide final {
        uint64_t effectiveImmediate; ///< Raw immediate truncated to the target register width.
        uint8_t numHalfWordsInReg;   ///< Number of 16-bit halfwords in the target register.
      };
      MoveWide moveWide; ///< Move-wide instruction operands.
    };
    Data data = {}; ///< Data for the encoding selected by kind.
  };
  ///
  /// @brief Extracts a 16-bit halfword from an immediate value.
  ///
  /// @param immediate Immediate value containing the halfword.
  /// @param index Zero-based index of the halfword.
  /// @return The selected halfword in the low 16 bits.
  ///
  inline static uint64_t getImmediateHalfword(uint64_t const immediate, uint32_t const index) VB_NOEXCEPT {
    return (immediate >> (static_cast<uint64_t>(index) * 16U)) & static_cast<uint64_t>(UINT16_MAX);
  }
  ///
  /// @brief Analyzes the integer encodings available for an immediate.
  ///
  /// @details Counts zero and all-one halfwords for MOVZ/MOVN selection and obtains the logical-immediate encoding when one
  /// exists.
  ///
  /// @param rawImmediate Raw bit representation of the immediate value.
  /// @param is64 Whether the immediate is a 64-bit value.
  /// @return Integer encoding information used by MOV emission and one-instruction checks.
  ///
  static IntegerImmediateInfo analyzeIntegerImmediate(uint64_t const rawImmediate, bool const is64) VB_NOEXCEPT;
  ///
  /// @brief Checks whether a halfword must be written by a move-wide instruction.
  ///
  /// @param kind Move-wide encoding kind that determines the default halfword.
  /// @param halfword Halfword to check.
  /// @return Whether the halfword differs from the encoding's default value.
  ///
  inline static bool isMoveWideHalfwordWritten(IntegerImmediateEncodingKind const kind, uint64_t const halfword) VB_NOEXCEPT {
    uint64_t const defaultHalfword{(kind == IntegerImmediateEncodingKind::MOVZ) ? 0U : static_cast<uint64_t>(UINT16_MAX)};
    return halfword != defaultHalfword;
  }
  ///
  /// @brief Visits the halfwords used to construct a move-wide immediate.
  ///
  /// @details Stops when the callback returns false.
  ///
  /// @param info Integer immediate encoding information.
  /// @param callback Callback receiving the halfword index and value.
  ///
  inline static void forEachMoveWideHalfword(IntegerImmediateInfo const &info, FunctionRef<bool(uint32_t, uint64_t)> const &callback) VB_NOEXCEPT {
    for (uint32_t i{0U}; i < info.data.moveWide.numHalfWordsInReg; i++) {
      if (!callback(i, getImmediateHalfword(info.data.moveWide.effectiveImmediate, i))) {
        break;
      }
    }
  }
  ///
  /// @brief Counts the non-default halfwords in a move-wide immediate.
  ///
  /// @param info Integer immediate encoding information.
  /// @return Number of halfwords that must be written.
  ///
  static uint8_t countMoveWideHalfwords(IntegerImmediateInfo const &info) VB_NOEXCEPT;

  ///
  /// @brief Identifies the AArch64 instruction encoding selected for a floating-point immediate.
  ///
  enum class FloatImmediateEncodingKind : uint8_t {
    MODIFIED, ///< FMOV's 8-bit modified-immediate encoding.
    ZERO,     ///< FMOV from the integer zero register.
    GPR,      ///< Materialize the raw bit pattern in a general-purpose register, then FMOV it.
  };

  ///
  /// @brief Describes the selected AArch64 floating-point-immediate encoding.
  ///
  /// @details The encoding kind selects the active data member.
  ///
  // coverity[autosar_cpp14_a11_0_1_violation]
  struct FloatImmediateInfo final {
    FloatImmediateEncodingKind kind{FloatImmediateEncodingKind::ZERO}; ///< Selected floating-point-immediate encoding.

    /// @brief Data for the selected floating-point-immediate encoding.
    union Data {
      /// @brief FMOV modified-immediate instruction operand.
      struct Modified final {
        uint8_t immediate; ///< Encoded FMOV immediate.
      };
      Modified modified; ///< FMOV modified-immediate instruction operand.

      /// @brief General-purpose-register materialization operands.
      struct GeneralPurposeRegister final {
        uint64_t effectiveImmediate; ///< Raw immediate truncated to the target register width.
      };
      GeneralPurposeRegister generalPurposeRegister; ///< General-purpose-register materialization operands.
    };
    Data data = {}; ///< Data for the encoding selected by kind.
  };

  ///
  /// @brief Analyzes the AArch64 encoding selected for a floating-point raw bit pattern.
  ///
  /// @details Positive zero is emitted by moving the integer zero register into a floating-point register. Other values
  /// either use the 8-bit FMOV modified-immediate format or are materialized in a general-purpose register first.
  ///
  /// @param rawFloatImmediate Raw IEEE-754 bit representation of the immediate value.
  /// @param is64 Whether the immediate is an F64 value.
  /// @return Floating-point encoding information used by floating-point immediate emission.
  ///
  static FloatImmediateInfo analyzeFloatImmediate(uint64_t const rawFloatImmediate, bool const is64) VB_NOEXCEPT;
};

} // namespace aarch64
} // namespace vb

#endif /* A_ASM_H */
