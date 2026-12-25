///
/// @file EhFrameEncoder.cpp
/// @copyright Copyright (C) 2025 Bayerische Motoren Werke Aktiengesellschaft (BMW AG)
/// SPDX-License-Identifier: Apache-2.0
///
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>

#include "EhFrame.hpp"
#include "EhFrameEncoder.hpp"
#include "Span.hpp"

#include "src/config.hpp"

namespace vb {
namespace eh_frame {

Encoder::Encoder(Span<uint8_t> const &output, uint8_t const returnAddressRegister) VB_NOEXCEPT : output_{output},
                                                                                                 position_{0U},
                                                                                                 activeRecordOffset_{0U},
                                                                                                 activeRangeOffset_{0U},
                                                                                                 returnAddressRegister_{returnAddressRegister} {
}

bool Encoder::writeCie() VB_NOEXCEPT {
  constexpr uint8_t stackPointerRegister{31U};
  constexpr uint8_t cieVersion{1U};
  constexpr uint8_t codeAlignmentFactor{1U};
  constexpr uint8_t dataAlignmentFactorEncoding{static_cast<uint8_t>(0x80U - dataAlignmentMagnitude)};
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
  if (!writeUleb128(0U)) {
    return false;
  }
  // Initial return-address rule opcode.
  if (!writeByte(cfiSameValue)) {
    return false;
  }
  // Initial return-address register.
  if (!writeUleb128(static_cast<uint64_t>(returnAddressRegister_))) {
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
