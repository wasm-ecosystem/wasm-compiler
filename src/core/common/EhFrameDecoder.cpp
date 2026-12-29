///
/// @file EhFrameDecoder.cpp
/// @copyright Copyright (C) 2025 Bayerische Motoren Werke Aktiengesellschaft (BMW AG)
/// SPDX-License-Identifier: Apache-2.0
///
#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <limits>

#include "ByteReader.hpp"
#include "EhFrame.hpp"
#include "EhFrameDecoder.hpp"
#include "FunctionRef.hpp"
#include "Span.hpp"
#include "util.hpp"

#include "src/config.hpp"

namespace vb {
namespace eh_frame {

FrameState Decoder::interpretCfi(FdeHeader const &header, uint32_t const exitPc, CfiObserver const &observer) VB_NOEXCEPT {
  constexpr uint8_t cfiPrimaryMask{0xC0U};
  size_t const fdeCfiOffset{reader_.cursor()};
  size_t const fdeEnd{fdeCfiOffset + reader_.bytesLeft()};
  FrameState state{};
  state.cfaRegister = std::numeric_limits<uint32_t>::max();
  state.returnAddressLocation.type = FrameLocation::Type::Register;
  state.returnAddressLocation.value.registerNumber = returnAddressRegister_;

  if ((!reader_.setCursor(cieCfiOffset_)) || (!reader_.setLimit(cieEnd_))) {
    return FrameState::invalid();
  }
  uint32_t pc{0U};
  uint32_t endPc{0U};
  uint32_t stopPc{0U};
  CfiObserver activeObserver{nullptr};
  bool interpretingFde{false};

  while (true) {
    if (reader_.bytesLeft() == 0U) {
      if (interpretingFde) {
        return state;
      }
      if (state.cfaRegister == std::numeric_limits<uint32_t>::max()) {
        return FrameState::invalid();
      }
      if (!reader_.setLimit(reader_.size())) {
        return FrameState::invalid();
      }
      if (!reader_.setCursor(fdeCfiOffset)) {
        return FrameState::invalid();
      }
      if (!reader_.setLimit(fdeEnd)) {
        return FrameState::invalid();
      }
      state.functionIndex = header.functionIndex;
      pc = header.pc;
      endPc = header.pc + header.addressRange;
      stopPc = exitPc;
      activeObserver = observer;
      interpretingFde = true;
      continue;
    }

    uint8_t rawOpcode{0U};
    if (!reader_.readByte(rawOpcode)) {
      return FrameState::invalid();
    }
    if (rawOpcode == cfiNop) {
      continue;
    }

    CfiInstruction instruction{};
    uint8_t const primary{static_cast<uint8_t>(rawOpcode & cfiPrimaryMask)};
    if (primary == cfiAdvanceLocPrimary) {
      instruction.opcode = CfiOpcode::AdvanceLoc;
      instruction.operands.advanceLoc = rawOpcode & cfiOperandMask;
    } else if (primary == cfiOffsetPrimary) {
      instruction.opcode = CfiOpcode::Offset;
      uint64_t offsetFactor{0U};
      if (!reader_.readLEB128(false, 32U, offsetFactor)) {
        return FrameState::invalid();
      }
      instruction.operands.offset = CfiOffsetOperands{rawOpcode & cfiOperandMask, static_cast<uint32_t>(offsetFactor)};
    } else {
      switch (rawOpcode) {
      case cfiAdvanceLoc1:
      case cfiAdvanceLoc2:
      case cfiAdvanceLoc4: {
        instruction.opcode = CfiOpcode::AdvanceLoc;
        uint64_t advanceLoc{0U};
        uint32_t const shift{static_cast<uint32_t>(rawOpcode) - static_cast<uint32_t>(cfiAdvanceLoc1)};
        if (!reader_.readLittleEndian(static_cast<uint8_t>(1U << shift), advanceLoc)) {
          return FrameState::invalid();
        }
        instruction.operands.advanceLoc = static_cast<uint32_t>(advanceLoc);
        break;
      }
      case cfiSameValue: {
        instruction.opcode = CfiOpcode::SameValue;
        uint64_t registerNumber{0U};
        if (!reader_.readLEB128(false, 32U, registerNumber)) {
          return FrameState::invalid();
        }
        instruction.operands.registerNumber = static_cast<uint32_t>(registerNumber);
        break;
      }
      case cfiOffsetExtended: {
        instruction.opcode = CfiOpcode::Offset;
        uint64_t registerNumber{0U};
        uint64_t offsetFactor{0U};
        if ((!reader_.readLEB128(false, 32U, registerNumber)) || (!reader_.readLEB128(false, 32U, offsetFactor))) {
          return FrameState::invalid();
        }
        instruction.operands.offset = CfiOffsetOperands{static_cast<uint32_t>(registerNumber), static_cast<uint32_t>(offsetFactor)};
        break;
      }
      case cfiDefCfa: {
        instruction.opcode = CfiOpcode::DefCfa;
        uint64_t registerNumber{0U};
        uint64_t byteOffset{0U};
        if ((!reader_.readLEB128(false, 32U, registerNumber)) || (!reader_.readLEB128(false, 32U, byteOffset))) {
          return FrameState::invalid();
        }
        instruction.operands.defCfa = CfiDefCfaOperands{static_cast<uint32_t>(registerNumber), static_cast<uint32_t>(byteOffset)};
        break;
      }
      case cfiDefCfaRegister: {
        instruction.opcode = CfiOpcode::DefCfaRegister;
        uint64_t registerNumber{0U};
        if (!reader_.readLEB128(false, 32U, registerNumber)) {
          return FrameState::invalid();
        }
        instruction.operands.registerNumber = static_cast<uint32_t>(registerNumber);
        break;
      }
      case cfiDefCfaOffset: {
        instruction.opcode = CfiOpcode::DefCfaOffset;
        uint64_t byteOffset{0U};
        if (!reader_.readLEB128(false, 32U, byteOffset)) {
          return FrameState::invalid();
        }
        instruction.operands.cfaOffset = static_cast<uint32_t>(byteOffset);
        break;
      }
      case cfiExpression: {
        uint64_t reg{0U};
        uint64_t length{0U};
        if ((!reader_.readLEB128(false, 32U, reg)) || (reg != returnAddressRegister_)) {
          return FrameState::invalid();
        }
        if ((!reader_.readLEB128(false, 32U, length)) || (length > reader_.bytesLeft())) {
          return FrameState::invalid();
        }
        size_t const expressionEnd{reader_.cursor() + static_cast<size_t>(length)};
        uint8_t expressionOpcode{0U};
        if (!reader_.readByte(expressionOpcode)) {
          return FrameState::invalid();
        }
        if ((expressionOpcode < dwarfOpBreg0) || (expressionOpcode > dwarfOpBreg31)) {
          return FrameState::invalid();
        }
        uint64_t displacement{0U};
        if ((!reader_.readLEB128(true, 32U, displacement)) || (reader_.cursor() != expressionEnd)) {
          return FrameState::invalid();
        }
        instruction.opcode = CfiOpcode::ReturnAddressExpression;
        instruction.operands.address =
            CfiAddressOperands{static_cast<uint32_t>(expressionOpcode) - dwarfOpBreg0, bit_cast<int32_t>(static_cast<uint32_t>(displacement))};
        break;
      }
      default: {
        return FrameState::invalid();
      }
      }
    }

    instruction.pc = pc;
    if (instruction.opcode == CfiOpcode::AdvanceLoc) {
      if ((pc > endPc) || (instruction.operands.advanceLoc > (endPc - pc))) {
        return FrameState::invalid();
      }
      pc += instruction.operands.advanceLoc;
      instruction.pc = pc;
    }
    if (pc > stopPc) {
      return state;
    }

    switch (instruction.opcode) {
    case CfiOpcode::AdvanceLoc: {
      break;
    }
    case CfiOpcode::Offset: {
      if (instruction.operands.offset.registerNumber == returnAddressRegister_) {
        if (instruction.operands.offset.offsetFactor > (std::numeric_limits<uint32_t>::max() / dataAlignmentMagnitude_)) {
          return FrameState::invalid();
        }
        state.returnAddressLocation.type = FrameLocation::Type::Stack;
        state.returnAddressLocation.value.stackOffset = instruction.operands.offset.offsetFactor * dataAlignmentMagnitude_;
      }
      break;
    }
    case CfiOpcode::SameValue: {
      if (instruction.operands.registerNumber == returnAddressRegister_) {
        state.returnAddressLocation.type = FrameLocation::Type::Register;
        state.returnAddressLocation.value.registerNumber = returnAddressRegister_;
      }
      break;
    }
    case CfiOpcode::DefCfa: {
      state.cfaRegister = instruction.operands.defCfa.registerNumber;
      state.cfaOffset = instruction.operands.defCfa.byteOffset;
      break;
    }
    case CfiOpcode::DefCfaRegister: {
      state.cfaRegister = instruction.operands.registerNumber;
      break;
    }
    case CfiOpcode::DefCfaOffset: {
      state.cfaOffset = instruction.operands.cfaOffset;
      break;
    }
    case CfiOpcode::ReturnAddressExpression: {
      state.returnAddressLocation.type = FrameLocation::Type::Memory;
      state.returnAddressLocation.value.address = instruction.operands.address;
      break;
    }
    default: {
      return FrameState::invalid();
    }
    }
    if (activeObserver.notNull()) {
      activeObserver(instruction, state);
    }
  }
}

bool Decoder::readFdeHeader(FdeHeader &header) VB_NOEXCEPT {
  uint64_t recordLength{0U};
  if ((!reader_.readLittleEndian(recordLengthSize, recordLength)) || (recordLength == 0U)) {
    return false;
  }

  constexpr size_t minimumFdeLength{ciePointerSize + (static_cast<size_t>(pcOffsetSize) * 2U) + 1U + functionIndexSize};
  if ((recordLength < minimumFdeLength) || (recordLength > reader_.bytesLeft())) {
    return false;
  }
  size_t const recordEnd{reader_.cursor() + static_cast<size_t>(recordLength)};
  if (!reader_.setLimit(recordEnd)) {
    return false;
  }

  size_t const ciePointerFieldOffset{reader_.cursor()};
  uint64_t ciePointer{0U};
  uint64_t augmentationLength{0U};
  if (!reader_.readLittleEndian(ciePointerSize, ciePointer)) {
    return false;
  }
  if (ciePointer != static_cast<uint64_t>(ciePointerFieldOffset)) {
    return false;
  }
  uint64_t pc{0U};
  if (!reader_.readLittleEndian(pcOffsetSize, pc)) {
    return false;
  }
  uint64_t addressRange{0U};
  if (!reader_.readLittleEndian(pcOffsetSize, addressRange)) {
    return false;
  }
  if (!reader_.readLEB128(false, 64U, augmentationLength)) {
    return false;
  }
  if (augmentationLength != functionIndexSize) {
    return false;
  }
  uint64_t functionIndex{0U};
  if (!reader_.readLittleEndian(functionIndexSize, functionIndex)) {
    return false;
  }
  constexpr uint64_t maximumPcOffset{static_cast<uint64_t>(std::numeric_limits<uint32_t>::max())};
  if (pc > maximumPcOffset) {
    return false;
  }
  if (addressRange > (maximumPcOffset - pc)) {
    return false;
  }
  header.pc = static_cast<uint32_t>(pc);
  header.addressRange = static_cast<uint32_t>(addressRange);
  header.functionIndex = static_cast<uint32_t>(functionIndex);
  return true;
}

FrameState Decoder::scanCfi(uint32_t const exitPc, CfiObserver const &observer) VB_NOEXCEPT {
  while (reader_.bytesLeft() > 0U) {
    FdeHeader header{};
    if (!readFdeHeader(header)) {
      return FrameState::invalid();
    }

    if ((exitPc >= header.pc) && ((exitPc - header.pc) < header.addressRange)) {
      return interpretCfi(header, exitPc, observer);
    }
    if ((!reader_.skip(reader_.bytesLeft())) || (!reader_.setLimit(reader_.size()))) {
      return FrameState::invalid();
    }
  }
  return FrameState::invalid();
}

bool Decoder::init() VB_NOEXCEPT {
  fdeOffset_ = 0U;
  if ((!reader_.setCursor(0U)) || (!reader_.setLimit(reader_.size()))) {
    return false;
  }
  uint64_t cieLength{0U};
  uint64_t cieId{0U};
  if ((!reader_.readLittleEndian(recordLengthSize, cieLength)) || (cieLength > reader_.bytesLeft())) {
    return false;
  }
  size_t const cieEnd{reader_.cursor() + static_cast<size_t>(cieLength)};
  uint8_t version{0U};
  std::array<uint8_t, 3U> augmentation{};
  uint64_t codeAlignment{0U};
  uint64_t dataAlignment{0U};
  uint64_t augmentationLength{0U};
  uint8_t returnAddressRegister{0U};
  if (!reader_.setLimit(cieEnd)) {
    return false;
  }
  if (!reader_.readLittleEndian(ciePointerSize, cieId)) {
    return false;
  }
  if (cieId != 0U) {
    return false;
  }
  if (!reader_.readByte(version)) {
    return false;
  }
  if (version != 1U) {
    return false;
  }
  if (!reader_.readByte(augmentation[0U])) {
    return false;
  }
  if (!reader_.readByte(augmentation[1U])) {
    return false;
  }
  if (!reader_.readByte(augmentation[2U])) {
    return false;
  }
  if (augmentation[0U] != 0x7AU) {
    return false;
  }
  if (augmentation[1U] != 0x58U) {
    return false;
  }
  if (augmentation[2U] != 0U) {
    return false;
  }
  if (!reader_.readLEB128(false, 64U, codeAlignment)) {
    return false;
  }
  if (!reader_.readLEB128(true, 64U, dataAlignment)) {
    return false;
  }
  if (!reader_.readByte(returnAddressRegister)) {
    return false;
  }
  if (!reader_.readLEB128(false, 64U, augmentationLength)) {
    return false;
  }
  if (codeAlignment != 1U) {
    return false;
  }
  if ((dataAlignment != (uint64_t{0U} - dataAlignmentMagnitude)) && (dataAlignment != (uint64_t{0U} - 4U))) {
    return false;
  }
  if (augmentationLength != 0U) {
    return false;
  }
  returnAddressRegister_ = returnAddressRegister;
  dataAlignmentMagnitude_ = static_cast<uint8_t>(uint64_t{0U} - dataAlignment);
  cieCfiOffset_ = reader_.cursor();
  cieEnd_ = cieEnd;
  fdeOffset_ = cieEnd;
  return true;
}

FrameState Decoder::decodeUntil(uint32_t const exitPc, CfiObserver const &observer) VB_NOEXCEPT {
  assert(fdeOffset_ != 0U);
  if ((!reader_.setLimit(reader_.size())) || (!reader_.setCursor(fdeOffset_))) {
    return FrameState::invalid();
  }
  return scanCfi(exitPc, observer);
}

} // namespace eh_frame
} // namespace vb
