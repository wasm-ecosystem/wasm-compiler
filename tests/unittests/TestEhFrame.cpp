/*
 * Copyright (C) 2025 Bayerische Motoren Werke Aktiengesellschaft (BMW AG)
 * SPDX-License-Identifier: Apache-2.0
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#include <array>
#include <cstdint>
#include <cstdlib>
#include <gtest/gtest.h>
#include <limits>

#include "src/core/common/EhFrameDecoder.hpp"
#include "src/core/common/EhFrameEncoder.hpp"
#include "src/core/common/VbExceptions.hpp"
#include "src/core/compiler/common/ManagedBinary.hpp"

namespace vb {
namespace {

void resizeEhFrameMemory(ExtendableMemory &memory, uint32_t const size, void *const context) {
  static_cast<void>(context);
  if (size == 0U) {
    std::free(memory.data());
    memory.reset(nullptr, 0U);
    return;
  }
  void *const resized{std::realloc(memory.data(), static_cast<size_t>(size))};
  if (resized != nullptr) {
    memory.reset(static_cast<uint8_t *>(resized), size);
  }
}

constexpr eh_frame::EntryRules entryRules{31U, 30U, 0U, 0U, eh_frame::dataAlignmentMagnitude};

void writeExample(eh_frame::Encoder &encoder) {
  encoder.writeCie(entryRules);
  encoder.beginFunction(0x1000U, 42U);
  encoder.setCfaOffset(0x1004U, 32U);
  encoder.setReturnAddressOnStack(0x1008U, 24);
  encoder.setCfaOffset(0x100cU, 96U);
  encoder.setCfaOffset(0x1014U, 32U);
  encoder.setReturnAddressInRegister(0x1018U);
  encoder.setCfaOffset(0x101cU, 0U);
  ASSERT_TRUE(encoder.endFunction(0x1020U));
}

} // namespace

TEST(TestEhFrame, encodesAndStreamsDesignedFde) {
  eh_frame::Encoder encoder{resizeEhFrameMemory, nullptr};
  writeExample(encoder);
  ManagedBinary const output{encoder.takeSection()};

  size_t step{0U};
  using eh_frame::CfiOpcode;
  using eh_frame::FrameLocation;
  struct ExpectedStep final {
    CfiOpcode opcode;
    uint32_t pc;
    uint32_t operand;
    uint32_t operand2;
    uint32_t cfaOffset;
    FrameLocation::Type returnAddressType;
    uint32_t returnAddressValue;
  };
  constexpr std::array<ExpectedStep, 12U> expectedSteps{{
      {CfiOpcode::AdvanceLoc, 0x1004U, 4U, 0U, 0U, FrameLocation::Type::Register, 30U},
      {CfiOpcode::DefCfaOffset, 0x1004U, 32U, 0U, 32U, FrameLocation::Type::Register, 30U},
      {CfiOpcode::AdvanceLoc, 0x1008U, 4U, 0U, 32U, FrameLocation::Type::Register, 30U},
      {CfiOpcode::Offset, 0x1008U, 30U, 1U, 32U, FrameLocation::Type::Stack, 8U},
      {CfiOpcode::AdvanceLoc, 0x100cU, 4U, 0U, 32U, FrameLocation::Type::Stack, 8U},
      {CfiOpcode::DefCfaOffset, 0x100cU, 96U, 0U, 96U, FrameLocation::Type::Stack, 8U},
      {CfiOpcode::AdvanceLoc, 0x1014U, 8U, 0U, 96U, FrameLocation::Type::Stack, 8U},
      {CfiOpcode::DefCfaOffset, 0x1014U, 32U, 0U, 32U, FrameLocation::Type::Stack, 8U},
      {CfiOpcode::AdvanceLoc, 0x1018U, 4U, 0U, 32U, FrameLocation::Type::Stack, 8U},
      {CfiOpcode::SameValue, 0x1018U, 30U, 0U, 32U, FrameLocation::Type::Register, 30U},
      {CfiOpcode::AdvanceLoc, 0x101cU, 4U, 0U, 32U, FrameLocation::Type::Register, 30U},
      {CfiOpcode::DefCfaOffset, 0x101cU, 0U, 0U, 0U, FrameLocation::Type::Register, 30U},
  }};
  auto const observe = [&expectedSteps, &step](eh_frame::CfiInstruction const &instruction, eh_frame::FrameState const &state) {
    ASSERT_LT(step, expectedSteps.size());
    ExpectedStep const &expected{expectedSteps[step]};
    EXPECT_EQ(instruction.opcode, expected.opcode);
    EXPECT_EQ(instruction.pc, expected.pc);
    switch (instruction.opcode) {
    case CfiOpcode::AdvanceLoc:
      EXPECT_EQ(instruction.operands.advanceLoc, expected.operand);
      break;
    case CfiOpcode::Offset:
      EXPECT_EQ(instruction.operands.offset.registerNumber, expected.operand);
      EXPECT_EQ(instruction.operands.offset.offsetFactor, expected.operand2);
      break;
    case CfiOpcode::SameValue:
    case CfiOpcode::DefCfaRegister:
      EXPECT_EQ(instruction.operands.registerNumber, expected.operand);
      break;
    case CfiOpcode::DefCfa:
      EXPECT_EQ(instruction.operands.defCfa.registerNumber, expected.operand);
      EXPECT_EQ(instruction.operands.defCfa.byteOffset, expected.operand2);
      break;
    case CfiOpcode::DefCfaOffset:
      EXPECT_EQ(instruction.operands.cfaOffset, expected.operand);
      break;
    default:
      FAIL() << "Unexpected CFI opcode";
    }
    EXPECT_EQ(state.functionIndex, 42U);
    EXPECT_EQ(state.cfaRegister, 31U);
    EXPECT_EQ(state.cfaOffset, expected.cfaOffset);
    EXPECT_EQ(state.returnAddressLocation.type, expected.returnAddressType);
    if (expected.returnAddressType == FrameLocation::Type::Stack) {
      EXPECT_EQ(state.returnAddressLocation.value.stackOffset, expected.returnAddressValue);
    } else {
      EXPECT_EQ(state.returnAddressLocation.value.registerNumber, expected.returnAddressValue);
    }
    ++step;
  };
  eh_frame::CfiObserver const callback{observe};
  eh_frame::Decoder decoder{output.span()};
  ASSERT_TRUE(decoder.init());
  eh_frame::FrameState const state{decoder.decodeUntil(0x101cU, callback)};
  ASSERT_NE(state.returnAddressLocation.type, eh_frame::FrameLocation::Type::None);
  EXPECT_EQ(state.functionIndex, 42U);
  EXPECT_EQ(state.cfaRegister, 31U);
  EXPECT_EQ(state.cfaOffset, 0U);
  EXPECT_EQ(state.returnAddressLocation.type, eh_frame::FrameLocation::Type::Register);
  EXPECT_EQ(state.returnAddressLocation.value.registerNumber, 30U);
  EXPECT_EQ(step, expectedSteps.size());
}

TEST(TestEhFrame, failsWhenOutputCannotGrow) {
  eh_frame::Encoder encoder{nullptr, nullptr};
  EXPECT_THROW(encoder.writeCie(entryRules), RuntimeError);
}

TEST(TestEhFrame, writesConfiguredCieEntryRules) {
  eh_frame::Encoder encoder{resizeEhFrameMemory, nullptr};
  encoder.writeCie(eh_frame::EntryRules{7U, 30U, 16U, 1U, eh_frame::dataAlignmentMagnitude});
  encoder.beginFunction(0x4000U, 8U);
  ASSERT_TRUE(encoder.endFunction(0x4004U));

  ManagedBinary const output{encoder.takeSection()};
  eh_frame::Decoder decoder{output.span()};
  ASSERT_TRUE(decoder.init());
  eh_frame::FrameState const state{decoder.decodeUntil(0x4000U)};
  EXPECT_EQ(state.functionIndex, 8U);
  EXPECT_EQ(state.cfaRegister, 7U);
  EXPECT_EQ(state.cfaOffset, 16U);
  EXPECT_EQ(state.returnAddressLocation.type, eh_frame::FrameLocation::Type::Stack);
  EXPECT_EQ(state.returnAddressLocation.value.stackOffset, 8U);
}

TEST(TestEhFrame, usesConfiguredReturnAddressRegister) {
  eh_frame::Encoder encoder{resizeEhFrameMemory, nullptr};
  encoder.writeCie(eh_frame::EntryRules{31U, 64U, 0U, 0U, eh_frame::dataAlignmentMagnitude});
  encoder.beginFunction(0x1000U, 1U);
  encoder.setReturnAddressOnStack(0x1004U, -8);
  encoder.setReturnAddressInRegister(0x1008U);
  ASSERT_TRUE(encoder.endFunction(0x100cU));

  size_t step{0U};
  auto const observe = [&step](eh_frame::CfiInstruction const &instruction, eh_frame::FrameState const &state) {
    EXPECT_EQ(state.functionIndex, 1U);
    EXPECT_EQ(state.cfaRegister, 31U);
    EXPECT_EQ(state.cfaOffset, 0U);
    switch (step++) {
    case 0U:
      EXPECT_EQ(instruction.opcode, eh_frame::CfiOpcode::AdvanceLoc);
      EXPECT_EQ(instruction.pc, 0x1004U);
      EXPECT_EQ(instruction.operands.advanceLoc, 4U);
      EXPECT_EQ(state.returnAddressLocation.type, eh_frame::FrameLocation::Type::Register);
      EXPECT_EQ(state.returnAddressLocation.value.registerNumber, 64U);
      break;
    case 1U:
      EXPECT_EQ(instruction.opcode, eh_frame::CfiOpcode::Offset);
      EXPECT_EQ(instruction.pc, 0x1004U);
      EXPECT_EQ(instruction.operands.offset.registerNumber, 64U);
      EXPECT_EQ(instruction.operands.offset.offsetFactor, 1U);
      EXPECT_EQ(state.returnAddressLocation.type, eh_frame::FrameLocation::Type::Stack);
      EXPECT_EQ(state.returnAddressLocation.value.stackOffset, 8U);
      break;
    case 2U:
      EXPECT_EQ(instruction.opcode, eh_frame::CfiOpcode::AdvanceLoc);
      EXPECT_EQ(instruction.pc, 0x1008U);
      EXPECT_EQ(instruction.operands.advanceLoc, 4U);
      EXPECT_EQ(state.returnAddressLocation.type, eh_frame::FrameLocation::Type::Stack);
      EXPECT_EQ(state.returnAddressLocation.value.stackOffset, 8U);
      break;
    case 3U:
      EXPECT_EQ(instruction.opcode, eh_frame::CfiOpcode::SameValue);
      EXPECT_EQ(instruction.pc, 0x1008U);
      EXPECT_EQ(instruction.operands.registerNumber, 64U);
      EXPECT_EQ(state.returnAddressLocation.type, eh_frame::FrameLocation::Type::Register);
      EXPECT_EQ(state.returnAddressLocation.value.registerNumber, 64U);
      break;
    default:
      ADD_FAILURE() << "Unexpected decoded instruction";
      break;
    }
  };
  eh_frame::CfiObserver const callback{observe};
  ManagedBinary const output{encoder.takeSection()};
  eh_frame::Decoder decoder{output.span()};
  ASSERT_TRUE(decoder.init());
  eh_frame::FrameState const state{decoder.decodeUntil(0x1008U, callback)};
  ASSERT_NE(state.returnAddressLocation.type, eh_frame::FrameLocation::Type::None);
  EXPECT_EQ(state.returnAddressLocation.type, eh_frame::FrameLocation::Type::Register);
  EXPECT_EQ(state.returnAddressLocation.value.registerNumber, 64U);
  EXPECT_EQ(step, 4U);
}

TEST(TestEhFrame, recordsCfaAndReturnAddressRules) {
  eh_frame::Encoder encoder{resizeEhFrameMemory, nullptr};
  encoder.writeCie(entryRules);
  encoder.beginFunction(0x3000U, 7U);
  encoder.setCfaOffset(0x3004U, 16U);
  encoder.setCfaRegister(0x3008U, 29U);
  encoder.setReturnAddressAt(0x300cU, 28U, -88);
  encoder.setReturnAddressOnStack(0x3010U, -8);
  encoder.setReturnAddressInRegister(0x3014U);
  ASSERT_TRUE(encoder.endFunction(0x3018U));

  ManagedBinary const output{encoder.takeSection()};
  eh_frame::Decoder decoder{output.span()};
  ASSERT_TRUE(decoder.init());

  constexpr std::array<eh_frame::CfiOpcode, 10U> expectedOpcodes{{
      eh_frame::CfiOpcode::AdvanceLoc,
      eh_frame::CfiOpcode::DefCfaOffset,
      eh_frame::CfiOpcode::AdvanceLoc,
      eh_frame::CfiOpcode::DefCfaRegister,
      eh_frame::CfiOpcode::AdvanceLoc,
      eh_frame::CfiOpcode::ReturnAddressExpression,
      eh_frame::CfiOpcode::AdvanceLoc,
      eh_frame::CfiOpcode::Offset,
      eh_frame::CfiOpcode::AdvanceLoc,
      eh_frame::CfiOpcode::SameValue,
  }};
  constexpr std::array<uint32_t, 10U> expectedPcs{{0x3004U, 0x3004U, 0x3008U, 0x3008U, 0x300cU, 0x300cU, 0x3010U, 0x3010U, 0x3014U, 0x3014U}};
  size_t instructionIndex{0U};
  auto const observe = [&instructionIndex, &expectedOpcodes, &expectedPcs](eh_frame::CfiInstruction const &instruction,
                                                                           eh_frame::FrameState const &) {
    ASSERT_LT(instructionIndex, expectedOpcodes.size());
    EXPECT_EQ(instruction.opcode, expectedOpcodes[instructionIndex]);
    EXPECT_EQ(instruction.pc, expectedPcs[instructionIndex]);
    switch (instruction.opcode) {
    case eh_frame::CfiOpcode::DefCfaOffset:
      EXPECT_EQ(instruction.operands.cfaOffset, 16U);
      break;
    case eh_frame::CfiOpcode::DefCfaRegister:
      EXPECT_EQ(instruction.operands.registerNumber, 29U);
      break;
    case eh_frame::CfiOpcode::ReturnAddressExpression:
      EXPECT_EQ(instruction.operands.address.baseRegister, 28U);
      EXPECT_EQ(instruction.operands.address.displacement, -88);
      break;
    case eh_frame::CfiOpcode::Offset:
      EXPECT_EQ(instruction.operands.offset.registerNumber, 30U);
      EXPECT_EQ(instruction.operands.offset.offsetFactor, 3U);
      break;
    case eh_frame::CfiOpcode::SameValue:
      EXPECT_EQ(instruction.operands.registerNumber, 30U);
      break;
    default:
      break;
    }
    ++instructionIndex;
  };

  eh_frame::FrameState state{decoder.decodeUntil(0x3014U, eh_frame::CfiObserver{observe})};
  ASSERT_NE(state.returnAddressLocation.type, eh_frame::FrameLocation::Type::None);
  EXPECT_EQ(instructionIndex, expectedOpcodes.size());
  EXPECT_EQ(state.cfaRegister, 29U);
  EXPECT_EQ(state.cfaOffset, 16U);
  EXPECT_EQ(state.returnAddressLocation.type, eh_frame::FrameLocation::Type::Register);
  EXPECT_EQ(state.returnAddressLocation.value.registerNumber, 30U);

  state = decoder.decodeUntil(0x300cU);
  ASSERT_EQ(state.returnAddressLocation.type, eh_frame::FrameLocation::Type::Memory);
  EXPECT_EQ(state.returnAddressLocation.value.address.baseRegister, 28U);
  EXPECT_EQ(state.returnAddressLocation.value.address.displacement, -88);
  state = decoder.decodeUntil(0x3010U);
  ASSERT_EQ(state.returnAddressLocation.type, eh_frame::FrameLocation::Type::Stack);
  EXPECT_EQ(state.returnAddressLocation.value.stackOffset, 24U);
}

TEST(TestEhFrame, recordsReturnAddressAtCfa) {
  eh_frame::Encoder encoder{resizeEhFrameMemory, nullptr};
  encoder.writeCie(eh_frame::EntryRules{31U, 30U, 0U, 0U, eh_frame::dataAlignmentMagnitude});
  encoder.beginFunction(0x5000U, 11U);
  encoder.setReturnAddressOnStack(0x5004U, 0);
  ASSERT_TRUE(encoder.endFunction(0x5008U));

  ManagedBinary const output{encoder.takeSection()};
  eh_frame::Decoder decoder{output.span()};
  ASSERT_TRUE(decoder.init());
  bool offsetAtCfaObserved{false};
  auto const observe = [&offsetAtCfaObserved](eh_frame::CfiInstruction const &instruction, eh_frame::FrameState const &state) {
    if (instruction.opcode == eh_frame::CfiOpcode::Offset) {
      EXPECT_EQ(instruction.pc, 0x5004U);
      EXPECT_EQ(instruction.operands.offset.offsetFactor, 0U);
      EXPECT_EQ(state.returnAddressLocation.type, eh_frame::FrameLocation::Type::Stack);
      EXPECT_EQ(state.returnAddressLocation.value.stackOffset, 0U);
      offsetAtCfaObserved = true;
    }
  };
  eh_frame::FrameState const state{decoder.decodeUntil(0x5004U, eh_frame::CfiObserver{observe})};
  EXPECT_TRUE(offsetAtCfaObserved);
  EXPECT_EQ(state.returnAddressLocation.type, eh_frame::FrameLocation::Type::Stack);
  EXPECT_EQ(state.returnAddressLocation.value.stackOffset, 0U);
}

TEST(TestEhFrame, looksUpMultiplePcsAfterOneInit) {
  eh_frame::Encoder encoder{resizeEhFrameMemory, nullptr};
  encoder.writeCie(entryRules);
  encoder.beginFunction(0x1000U, 17U);
  encoder.setCfaOffset(0x1004U, 16U);
  ASSERT_TRUE(encoder.endFunction(0x1008U));
  encoder.beginFunction(0x2000U, 42U);
  encoder.setCfaOffset(0x2004U, 32U);
  encoder.setReturnAddressOnStack(0x2004U, 16);
  encoder.setReturnAddressInRegister(0x2008U);
  ASSERT_TRUE(encoder.endFunction(0x200cU));

  ManagedBinary const output{encoder.takeSection()};
  eh_frame::Decoder decoder{output.span()};
  ASSERT_TRUE(decoder.init());
  size_t step{0U};
  auto const observe = [&step](eh_frame::CfiInstruction const &instruction, eh_frame::FrameState const &current) {
    EXPECT_EQ(current.functionIndex, 42U);
    EXPECT_EQ(current.cfaRegister, 31U);
    switch (step++) {
    case 0U:
      EXPECT_EQ(instruction.opcode, eh_frame::CfiOpcode::AdvanceLoc);
      EXPECT_EQ(instruction.pc, 0x2004U);
      EXPECT_EQ(instruction.operands.advanceLoc, 4U);
      EXPECT_EQ(current.cfaOffset, 0U);
      EXPECT_EQ(current.returnAddressLocation.type, eh_frame::FrameLocation::Type::Register);
      EXPECT_EQ(current.returnAddressLocation.value.registerNumber, 30U);
      break;
    case 1U:
      EXPECT_EQ(instruction.opcode, eh_frame::CfiOpcode::DefCfaOffset);
      EXPECT_EQ(instruction.pc, 0x2004U);
      EXPECT_EQ(instruction.operands.cfaOffset, 32U);
      EXPECT_EQ(current.cfaOffset, 32U);
      EXPECT_EQ(current.returnAddressLocation.type, eh_frame::FrameLocation::Type::Register);
      EXPECT_EQ(current.returnAddressLocation.value.registerNumber, 30U);
      break;
    case 2U:
      EXPECT_EQ(instruction.opcode, eh_frame::CfiOpcode::Offset);
      EXPECT_EQ(instruction.pc, 0x2004U);
      EXPECT_EQ(instruction.operands.offset.registerNumber, 30U);
      EXPECT_EQ(instruction.operands.offset.offsetFactor, 2U);
      EXPECT_EQ(current.cfaOffset, 32U);
      EXPECT_EQ(current.returnAddressLocation.type, eh_frame::FrameLocation::Type::Stack);
      EXPECT_EQ(current.returnAddressLocation.value.stackOffset, 16U);
      break;
    default:
      ADD_FAILURE() << "Unexpected decoded instruction";
      break;
    }
  };
  eh_frame::FrameState state{decoder.decodeUntil(0x2007U, eh_frame::CfiObserver{observe})};
  ASSERT_NE(state.returnAddressLocation.type, eh_frame::FrameLocation::Type::None);
  EXPECT_EQ(step, 3U);
  EXPECT_EQ(state.functionIndex, 42U);
  EXPECT_EQ(state.cfaOffset, 32U);
  EXPECT_EQ(state.returnAddressLocation.type, eh_frame::FrameLocation::Type::Stack);
  EXPECT_EQ(state.returnAddressLocation.value.stackOffset, 16U);
  state = decoder.decodeUntil(0x2008U);
  ASSERT_NE(state.returnAddressLocation.type, eh_frame::FrameLocation::Type::None);
  EXPECT_EQ(state.returnAddressLocation.type, eh_frame::FrameLocation::Type::Register);
  EXPECT_EQ(state.returnAddressLocation.value.registerNumber, 30U);
  EXPECT_EQ(decoder.decodeUntil(0x200cU).returnAddressLocation.type, eh_frame::FrameLocation::Type::None);
  state = decoder.decodeUntil(0x1000U);
  ASSERT_NE(state.returnAddressLocation.type, eh_frame::FrameLocation::Type::None);
  EXPECT_EQ(state.functionIndex, 17U);
  EXPECT_EQ(state.cfaOffset, 0U);
  EXPECT_EQ(state.returnAddressLocation.type, eh_frame::FrameLocation::Type::Register);
  EXPECT_EQ(state.returnAddressLocation.value.registerNumber, 30U);
}

TEST(TestEhFrame, handlesWidePcAdvancesLargeCfaOffsetAndTruncatedFde) {
  eh_frame::Encoder encoder{resizeEhFrameMemory, nullptr};
  encoder.writeCie(entryRules);
  encoder.beginFunction(0x1000U, 9U);
  uint32_t const maxOffset{std::numeric_limits<uint32_t>::max()};
  encoder.setCfaOffset(0x103fU, 8U);
  encoder.setCfaOffset(0x107fU, 16U);
  encoder.setCfaOffset(0x117fU, 24U);
  encoder.setCfaOffset(0x1117fU, maxOffset);
  ASSERT_TRUE(encoder.endFunction(0x1000U + 65920U));

  constexpr std::array<uint32_t, 4U> expectedDeltas{{63U, 64U, 256U, 65536U}};
  constexpr std::array<uint32_t, 4U> expectedPcs{{0x103fU, 0x107fU, 0x117fU, 0x1117fU}};
  constexpr std::array<uint32_t, 4U> expectedOffsets{{8U, 16U, 24U, maxOffset}};
  size_t step{0U};
  auto const observe = [&step, &expectedDeltas, &expectedPcs, &expectedOffsets](eh_frame::CfiInstruction const &instruction,
                                                                                eh_frame::FrameState const &state) {
    EXPECT_EQ(state.functionIndex, 9U);
    EXPECT_EQ(state.cfaRegister, 31U);
    size_t const index{step / 2U};
    if ((step % 2U) == 0U) {
      EXPECT_EQ(instruction.opcode, eh_frame::CfiOpcode::AdvanceLoc);
      EXPECT_EQ(instruction.operands.advanceLoc, expectedDeltas[index]);
      EXPECT_EQ(instruction.pc, expectedPcs[index]);
      EXPECT_EQ(state.cfaOffset, (index == 0U) ? 0U : expectedOffsets[index - 1U]);
    } else {
      EXPECT_EQ(instruction.opcode, eh_frame::CfiOpcode::DefCfaOffset);
      EXPECT_EQ(instruction.operands.cfaOffset, expectedOffsets[index]);
      EXPECT_EQ(instruction.pc, expectedPcs[index]);
      EXPECT_EQ(state.cfaOffset, expectedOffsets[index]);
    }
    if (step < (expectedDeltas.size() * 2U)) {
      EXPECT_EQ(state.returnAddressLocation.type, eh_frame::FrameLocation::Type::Register);
      EXPECT_EQ(state.returnAddressLocation.value.registerNumber, 30U);
    }
    ++step;
  };
  eh_frame::CfiObserver const callback{observe};
  ManagedBinary const output{encoder.takeSection()};
  eh_frame::Decoder decoder{output.span()};
  ASSERT_TRUE(decoder.init());
  eh_frame::FrameState const state{decoder.decodeUntil(0x1117fU, callback)};
  ASSERT_NE(state.returnAddressLocation.type, eh_frame::FrameLocation::Type::None);
  EXPECT_EQ(state.cfaOffset, maxOffset);
  EXPECT_EQ(step, expectedDeltas.size() * 2U);
  eh_frame::Decoder truncatedDecoder{Span<uint8_t const>{output.data(), output.size() - 1U}};
  ASSERT_TRUE(truncatedDecoder.init());
  EXPECT_EQ(truncatedDecoder.decodeUntil(0x1000U).returnAddressLocation.type, eh_frame::FrameLocation::Type::None);
  eh_frame::Decoder truncatedCie{Span<uint8_t const>{output.data(), 23U}};
  EXPECT_FALSE(truncatedCie.init());
}

} // namespace vb
