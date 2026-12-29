///
/// @file EhFrameEncoder.cpp
/// @copyright Copyright (C) 2025 Bayerische Motoren Werke Aktiengesellschaft (BMW AG)
/// SPDX-License-Identifier: Apache-2.0
///
#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <utility>

#include "EhFrame.hpp"
#include "EhFrameEncoder.hpp"
#include "ExtendableMemory.hpp"
#include "Span.hpp"

#include "src/config.hpp"
#include "src/core/common/VbExceptions.hpp"
#include "src/core/compiler/common/ManagedBinary.hpp"

namespace vb {
namespace eh_frame {

namespace {

/// @brief Report a failed write after reserving space in the owned section
/// @param success Whether the write succeeded
void checkWrite(bool const success) {
  if (!success) {
    throw RuntimeError(ErrorCode::Maximum_number_of_bytes_written);
  }
}

uint32_t encodeSleb128(int32_t value, std::array<uint8_t, 5U> &bytes) VB_NOEXCEPT {
  uint32_t length{0U};
  while (true) {
    uint8_t const digit{static_cast<uint8_t>(static_cast<uint32_t>(value) & 0x7FU)};
    // Subtract the low bits so division rounds negative values down.
    value = (value - static_cast<int32_t>(digit)) / 128;
    if (((value == 0) && (digit < 0x40U)) || ((value == -1) && (digit >= 0x40U))) {
      bytes[length] = digit;
      return length + 1U;
    }
    bytes[length] = static_cast<uint8_t>(digit | 0x80U);
    ++length;
  }
}

} // namespace

void Encoder::writeCie(EntryRules const &rules) {
  returnAddressRegister_ = rules.returnAddressRegister;
  alignmentMagnitude_ = rules.alignmentMagnitude;
  entryCfaOffset_ = rules.cfaOffset;
  reserve();
  checkWrite(writeCie(rules.stackPointerRegister, rules.cfaOffset, rules.returnAddressOffsetFactor, rules.alignmentMagnitude));
}

ManagedBinary Encoder::takeSection() VB_NOEXCEPT {
  assert(!functionActive_);
  if (position_ == 0U) {
    return ManagedBinary{};
  }
  assert(memory_.data() != nullptr);
  ManagedBinary result{std::move(memory_), position_};
  output_ = Span<uint8_t>{};
  position_ = 0U;
  return result;
}

void Encoder::reserve() {
  constexpr uint32_t maxWriteSize{32U}; // A record header or a PC advance plus one CFI instruction.
  if (position_ > (UINT32_MAX - maxWriteSize)) {
    throw RuntimeError(ErrorCode::Maximum_number_of_bytes_written);
  }
  uint32_t const required{position_ + maxWriteSize};
  if (required > memory_.size()) {
    uint32_t const growth{memory_.size() / 2U};
    memory_.resize((growth < (UINT32_MAX - required)) ? (required + growth) : required);
  }
  output_ = Span<uint8_t>{memory_.data(), memory_.size()};
}

void Encoder::beginFunction(uint32_t const pc, uint32_t const functionIndex) {
  if (position_ == 0U) {
    return;
  }
  assert(!functionActive_);
  reserve();
  checkWrite(beginFde(pc, functionIndex));
  functionActive_ = true;
  functionStart_ = pc;
  rowPc_ = pc;
  cfaOffset_ = entryCfaOffset_;
}

bool Encoder::endFunction(uint32_t const pc) {
  if (!functionActive_) {
    return false;
  }
  assert(pc >= rowPc_);
  reserve();
  checkWrite(endFde(pc - functionStart_));
  functionActive_ = false;
  return true;
}

void Encoder::advanceTo(uint32_t const pc) {
  assert(pc >= rowPc_);
  reserve();
  if (pc != rowPc_) {
    checkWrite(advanceLoc(pc - rowPc_));
    rowPc_ = pc;
  }
}

void Encoder::setCfaOffset(uint32_t const pc, uint32_t const offset) {
  if (functionActive_ && (cfaOffset_ != offset)) {
    advanceTo(pc);
    checkWrite(defCfaOffset(offset));
    cfaOffset_ = offset;
  }
}

void Encoder::setCfaRegister(uint32_t const pc, uint32_t const reg) {
  if (functionActive_) {
    advanceTo(pc);
    checkWrite(defCfaRegister(reg));
  }
}

void Encoder::setReturnAddressOnStack(uint32_t const pc, int32_t const spOffset) {
  if (functionActive_) {
    int64_t const belowCfa{static_cast<int64_t>(cfaOffset_) - static_cast<int64_t>(spOffset)};
    int64_t const alignmentMagnitude{static_cast<int64_t>(alignmentMagnitude_)};
    assert(belowCfa >= 0);
    assert(belowCfa <= static_cast<int64_t>(std::numeric_limits<uint32_t>::max()));
    assert(alignmentMagnitude > 0);
    assert((belowCfa % alignmentMagnitude) == 0);
    advanceTo(pc);
    checkWrite(offsetReturnAddress(static_cast<uint32_t>(belowCfa) / static_cast<uint32_t>(alignmentMagnitude)));
  }
}

void Encoder::setReturnAddressInRegister(uint32_t const pc) {
  if (functionActive_) {
    advanceTo(pc);
    checkWrite(sameValueReturnAddress());
  }
}

void Encoder::setReturnAddressAt(uint32_t const pc, uint32_t const reg, int32_t const displacement) {
  if (functionActive_) {
    advanceTo(pc);
    checkWrite(returnAddressAt(reg, displacement));
  }
}

bool Encoder::writeCie(uint8_t const stackPointerRegister, uint32_t const cfaOffset, uint32_t const returnAddressOffsetFactor,
                       uint8_t const alignmentMagnitude) VB_NOEXCEPT {
  constexpr uint8_t cieVersion{1U};
  constexpr uint8_t codeAlignmentFactor{1U};
  assert((alignmentMagnitude == 4U) || (alignmentMagnitude == dataAlignmentMagnitude));
  uint8_t const dataAlignmentFactorEncoding{static_cast<uint8_t>(0x80U - alignmentMagnitude)};
  activeRecordOffset_ = position_;
  // CIE length; patched after the record is complete.
  if (!writeLittleEndian(0U, recordLengthSize)) {
    return false;
  }
  // CIE identifier.
  if (!writeLittleEndian(0U, ciePointerSize)) {
    return false;
  }
  // CIE version.
  if (!writeByte(cieVersion)) {
    return false;
  }
  // Augmentation string: z.
  if (!writeByte(static_cast<uint8_t>('z'))) {
    return false;
  }
  // Augmentation string: X.
  if (!writeByte(static_cast<uint8_t>('X'))) {
    return false;
  }
  // Augmentation string terminator.
  if (!writeByte(0U)) {
    return false;
  }
  // Code alignment factor.
  if (!writeByte(codeAlignmentFactor)) {
    return false;
  }
  // Data alignment factor.
  if (!writeByte(dataAlignmentFactorEncoding)) {
    return false;
  }
  // Return-address register.
  if (!writeByte(returnAddressRegister_)) {
    return false;
  }
  // CIE augmentation data length.
  if (!writeByte(0U)) {
    return false;
  }
  // Initial CFA rule opcode.
  if (!writeByte(cfiDefCfa)) {
    return false;
  }
  // Initial CFA register.
  if (!writeUleb128(static_cast<uint64_t>(stackPointerRegister))) {
    return false;
  }
  // Initial CFA offset.
  if (!writeUleb128(static_cast<uint64_t>(cfaOffset))) {
    return false;
  }
  if (!((returnAddressOffsetFactor == 0U) ? sameValueReturnAddress() : offsetReturnAddress(returnAddressOffsetFactor))) {
    return false;
  }
  // CIE padding.
  while ((position_ % pcOffsetSize) != 0U) {
    if (!writeByte(cfiNop)) {
      return false;
    }
  }
  // CIE length.
  patchLittleEndian(activeRecordOffset_, position_ - activeRecordOffset_ - recordLengthSize, recordLengthSize);
  return true;
}

bool Encoder::beginFde(uint32_t const initialLocation, uint32_t const functionIndex) VB_NOEXCEPT {
  // FDE record:
  // +---------------------------+
  // | Length                    |
  // | CIE pointer               |
  // | Initial location          |
  // | Address range             |
  // | Augmentation length (1 B) |
  // | functionIndex (4 B)       | <- repository-defined augmentation
  // | CFI instructions          |
  // +---------------------------+
  // functionIndex maps native code back to its Wasm function.
  activeRecordOffset_ = position_;
  // FDE length; patched when the record is complete.
  if (!writeLittleEndian(0U, recordLengthSize)) {
    return false;
  }
  // CIE pointer.
  if (!writeLittleEndian(static_cast<uint64_t>(position_), ciePointerSize)) {
    return false;
  }
  // Initial location.
  if (!writeLittleEndian(static_cast<uint64_t>(initialLocation), pcOffsetSize)) {
    return false;
  }
  // Address range; patched by endFde.
  activeRangeOffset_ = position_;
  if (!writeLittleEndian(0U, pcOffsetSize)) {
    return false;
  }
  // FDE augmentation data length.
  if (!writeByte(functionIndexSize)) {
    return false;
  }
  // Wasm function index augmentation data.
  if (!writeLittleEndian(static_cast<uint64_t>(functionIndex), functionIndexSize)) {
    return false;
  }
  return true;
}

bool Encoder::endFde(uint32_t const addressRange) VB_NOEXCEPT {
  patchLittleEndian(activeRangeOffset_, addressRange, pcOffsetSize);
  while ((position_ % pcOffsetSize) != 0U) {
    if (!writeByte(cfiNop)) {
      return false;
    }
  }
  patchLittleEndian(activeRecordOffset_, position_ - activeRecordOffset_ - recordLengthSize, recordLengthSize);
  return true;
}

bool Encoder::advanceLoc(uint32_t const delta) VB_NOEXCEPT {
  CfiInstruction instruction{};
  instruction.opcode = CfiOpcode::AdvanceLoc;
  instruction.operands.advanceLoc = delta;
  return writeCfiInstruction(instruction);
}

bool Encoder::defCfaOffset(uint32_t const byteOffset) VB_NOEXCEPT {
  CfiInstruction instruction{};
  instruction.opcode = CfiOpcode::DefCfaOffset;
  instruction.operands.cfaOffset = byteOffset;
  return writeCfiInstruction(instruction);
}

bool Encoder::defCfaRegister(uint32_t const registerNumber) VB_NOEXCEPT {
  CfiInstruction instruction{};
  instruction.opcode = CfiOpcode::DefCfaRegister;
  instruction.operands.registerNumber = registerNumber;
  return writeCfiInstruction(instruction);
}

bool Encoder::offsetReturnAddress(uint32_t const factoredOffset) VB_NOEXCEPT {
  CfiInstruction instruction{};
  instruction.opcode = CfiOpcode::Offset;
  instruction.operands.offset = CfiOffsetOperands{returnAddressRegister_, factoredOffset};
  return writeCfiInstruction(instruction);
}

bool Encoder::sameValueReturnAddress() VB_NOEXCEPT {
  CfiInstruction instruction{};
  instruction.opcode = CfiOpcode::SameValue;
  instruction.operands.registerNumber = returnAddressRegister_;
  return writeCfiInstruction(instruction);
}

bool Encoder::returnAddressAt(uint32_t const reg, int32_t const displacement) VB_NOEXCEPT {
  CfiInstruction instruction{};
  instruction.opcode = CfiOpcode::ReturnAddressExpression;
  instruction.operands.address = CfiAddressOperands{reg, displacement};
  return writeCfiInstruction(instruction);
}

bool Encoder::writeCfiInstruction(CfiInstruction const &instruction) VB_NOEXCEPT {
  switch (instruction.opcode) {
  case CfiOpcode::AdvanceLoc: {
    uint32_t const delta{instruction.operands.advanceLoc};
    if (delta <= cfiOperandMask) {
      return writeByte(static_cast<uint8_t>(cfiAdvanceLocPrimary | static_cast<uint8_t>(delta)));
    }
    if (delta <= std::numeric_limits<uint8_t>::max()) {
      return writeByte(cfiAdvanceLoc1) && writeLittleEndian(static_cast<uint64_t>(delta), 1U);
    }
    if (delta <= std::numeric_limits<uint16_t>::max()) {
      return writeByte(cfiAdvanceLoc2) && writeLittleEndian(static_cast<uint64_t>(delta), 2U);
    }
    return writeByte(cfiAdvanceLoc4) && writeLittleEndian(static_cast<uint64_t>(delta), 4U);
  }
  case CfiOpcode::Offset: {
    if (instruction.operands.offset.registerNumber <= cfiOperandMask) {
      if (!writeByte(static_cast<uint8_t>(cfiOffsetPrimary | instruction.operands.offset.registerNumber))) {
        return false;
      }
    } else {
      if (!writeByte(cfiOffsetExtended) || !writeUleb128(static_cast<uint64_t>(instruction.operands.offset.registerNumber))) {
        return false;
      }
    }
    return writeUleb128(static_cast<uint64_t>(instruction.operands.offset.offsetFactor));
  }
  case CfiOpcode::SameValue: {
    return writeByte(cfiSameValue) && writeUleb128(static_cast<uint64_t>(instruction.operands.registerNumber));
  }
  case CfiOpcode::DefCfa: {
    if (!writeByte(cfiDefCfa)) {
      return false;
    }
    if (!writeUleb128(static_cast<uint64_t>(instruction.operands.defCfa.registerNumber))) {
      return false;
    }
    return writeUleb128(static_cast<uint64_t>(instruction.operands.defCfa.byteOffset));
  }
  case CfiOpcode::DefCfaRegister: {
    return writeByte(cfiDefCfaRegister) && writeUleb128(static_cast<uint64_t>(instruction.operands.registerNumber));
  }
  case CfiOpcode::DefCfaOffset: {
    return writeByte(cfiDefCfaOffset) && writeUleb128(static_cast<uint64_t>(instruction.operands.cfaOffset));
  }
  case CfiOpcode::ReturnAddressExpression: {
    if (instruction.operands.address.baseRegister > (dwarfOpBreg31 - dwarfOpBreg0)) {
      return false;
    }
    std::array<uint8_t, 5U> sleb{};
    uint32_t const length{encodeSleb128(instruction.operands.address.displacement, sleb)};
    if (!writeByte(cfiExpression)) {
      return false;
    }
    if (!writeUleb128(static_cast<uint64_t>(returnAddressRegister_))) {
      return false;
    }
    if (!writeUleb128(static_cast<uint64_t>(length) + static_cast<uint64_t>(1U))) {
      return false;
    }
    if (!writeByte(static_cast<uint8_t>(dwarfOpBreg0 + instruction.operands.address.baseRegister))) {
      return false;
    }
    for (uint32_t i{0U}; i < length; ++i) {
      if (!writeByte(sleb[i])) {
        return false;
      }
    }
    return true;
  }
  default: {
    return false;
  }
  }
}

uint32_t Encoder::position() const VB_NOEXCEPT {
  return position_;
}

bool Encoder::writeByte(uint8_t const value) VB_NOEXCEPT {
  if (position_ == std::numeric_limits<uint32_t>::max()) {
    return false;
  }
  size_t const index{static_cast<size_t>(position_)};
  if (index >= output_.size()) {
    return false;
  }
  output_[index] = value;
  ++position_;
  return true;
}

bool Encoder::writeLittleEndian(uint64_t const value, uint8_t const byteCount) VB_NOEXCEPT {
  assert((byteCount == 1U) || (byteCount == 2U) || (byteCount == 4U) || (byteCount == 8U));
  uint32_t const width{static_cast<uint32_t>(byteCount)};
  if (position_ > (std::numeric_limits<uint32_t>::max() - width)) {
    return false;
  }
  size_t const index{static_cast<size_t>(position_)};
  if (index > output_.size()) {
    return false;
  }
  size_t const remaining{output_.size() - index};
  if (static_cast<size_t>(byteCount) > remaining) {
    return false;
  }
  static_cast<void>(std::memcpy(output_.data() + index, &value, static_cast<size_t>(byteCount)));
  position_ += width;
  return true;
}

bool Encoder::writeUleb128(uint64_t value) VB_NOEXCEPT {
  while (true) {
    uint8_t byte{static_cast<uint8_t>(value & 0x7FU)};
    value >>= 7U;
    if (value != 0U) {
      byte = static_cast<uint8_t>(byte | 0x80U);
    }
    if (!writeByte(byte)) {
      return false;
    }
    if (value == 0U) {
      return true;
    }
  }
}

void Encoder::patchLittleEndian(uint32_t const offset, uint32_t const value, uint8_t const byteCount) VB_NOEXCEPT {
  assert((offset <= position_) && (static_cast<uint32_t>(position_ - offset) >= byteCount));
  static_cast<void>(std::memcpy(output_.data() + static_cast<size_t>(offset), &value, static_cast<size_t>(byteCount)));
}

} // namespace eh_frame
} // namespace vb
