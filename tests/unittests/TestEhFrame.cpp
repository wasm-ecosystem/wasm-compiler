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
#include <gtest/gtest.h>
#include <limits>

#include "src/core/common/EhFrameDecoder.hpp"
#include "src/core/common/EhFrameEncoder.hpp"

namespace vb {
namespace {

void writeExample(Span<uint8_t> const output, uint32_t &encodedSize) {
  eh_frame::Encoder encoder{output, 30U};
  ASSERT_TRUE(encoder.writeCie());
  ASSERT_TRUE(encoder.beginFde(0x1000U, 42U));
  ASSERT_TRUE(encoder.advanceLoc(4U));
  ASSERT_TRUE(encoder.defCfaOffset(32U));
  ASSERT_TRUE(encoder.advanceLoc(4U));
  ASSERT_TRUE(encoder.offsetReturnAddress(1U));
  ASSERT_TRUE(encoder.advanceLoc(4U));
  ASSERT_TRUE(encoder.defCfaOffset(96U));
  ASSERT_TRUE(encoder.advanceLoc(8U));
  ASSERT_TRUE(encoder.defCfaOffset(32U));
  ASSERT_TRUE(encoder.advanceLoc(4U));
  ASSERT_TRUE(encoder.sameValueReturnAddress());
  ASSERT_TRUE(encoder.advanceLoc(4U));
  ASSERT_TRUE(encoder.defCfaOffset(0U));
  ASSERT_TRUE(encoder.endFde(0x20U));
  encodedSize = encoder.position();
}

} // namespace

TEST(TestEhFrame, encodesAndStreamsDesignedFde) {
  std::array<uint8_t, 96U> output{};
  uint32_t encodedSize{0U};
  writeExample(Span<uint8_t>{output.data(), output.size()}, encodedSize);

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
  eh_frame::Decoder decoder{Span<uint8_t const>{output.data(), encodedSize}};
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

TEST(TestEhFrame, rejectsInsufficientOutputBuffer) {
  std::array<uint8_t, 23U> output{};
  eh_frame::Encoder encoder{Span<uint8_t>{output.data(), output.size()}, 30U};
  EXPECT_FALSE(encoder.writeCie());
}

TEST(TestEhFrame, usesConfiguredReturnAddressRegister) {
  std::array<uint8_t, 96U> output{};
  eh_frame::Encoder encoder{Span<uint8_t>{output.data(), output.size()}, 64U};
  ASSERT_TRUE(encoder.writeCie());
  ASSERT_TRUE(encoder.beginFde(0x1000U, 1U));
  ASSERT_TRUE(encoder.advanceLoc(4U));
  ASSERT_TRUE(encoder.offsetReturnAddress(1U));
  ASSERT_TRUE(encoder.advanceLoc(4U));
  ASSERT_TRUE(encoder.sameValueReturnAddress());
  ASSERT_TRUE(encoder.endFde(12U));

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
  eh_frame::Decoder decoder{Span<uint8_t const>{output.data(), encoder.position()}};
  ASSERT_TRUE(decoder.init());
  eh_frame::FrameState const state{decoder.decodeUntil(0x1008U, callback)};
  ASSERT_NE(state.returnAddressLocation.type, eh_frame::FrameLocation::Type::None);
  EXPECT_EQ(state.returnAddressLocation.type, eh_frame::FrameLocation::Type::Register);
  EXPECT_EQ(state.returnAddressLocation.value.registerNumber, 64U);
  EXPECT_EQ(step, 4U);
}

TEST(TestEhFrame, looksUpMultiplePcsAfterOneInit) {
  std::array<uint8_t, 128U> output{};
  eh_frame::Encoder encoder{Span<uint8_t>{output.data(), output.size()}, 30U};
  ASSERT_TRUE(encoder.writeCie());
  ASSERT_TRUE(encoder.beginFde(0x1000U, 17U));
  ASSERT_TRUE(encoder.advanceLoc(4U));
  ASSERT_TRUE(encoder.defCfaOffset(16U));
  ASSERT_TRUE(encoder.endFde(8U));
  ASSERT_TRUE(encoder.beginFde(0x2000U, 42U));
  ASSERT_TRUE(encoder.advanceLoc(4U));
  ASSERT_TRUE(encoder.defCfaOffset(32U));
  ASSERT_TRUE(encoder.offsetReturnAddress(2U));
  ASSERT_TRUE(encoder.advanceLoc(4U));
  ASSERT_TRUE(encoder.sameValueReturnAddress());
  ASSERT_TRUE(encoder.endFde(12U));

  eh_frame::Decoder decoder{Span<uint8_t const>{output.data(), encoder.position()}};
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
  std::array<uint8_t, 96U> output{};
  eh_frame::Encoder encoder{Span<uint8_t>{output.data(), output.size()}, 30U};
  ASSERT_TRUE(encoder.writeCie());
  ASSERT_TRUE(encoder.beginFde(0x1000U, 9U));
  ASSERT_TRUE(encoder.advanceLoc(63U));
  ASSERT_TRUE(encoder.advanceLoc(64U));
  ASSERT_TRUE(encoder.advanceLoc(256U));
  ASSERT_TRUE(encoder.advanceLoc(65536U));
  uint32_t const maxOffset{std::numeric_limits<uint32_t>::max()};
  ASSERT_TRUE(encoder.defCfaOffset(maxOffset));
  ASSERT_TRUE(encoder.endFde(65920U));

  constexpr std::array<uint32_t, 4U> expectedDeltas{{63U, 64U, 256U, 65536U}};
  constexpr std::array<uint32_t, 4U> expectedPcs{{0x103fU, 0x107fU, 0x117fU, 0x1117fU}};
  size_t step{0U};
  auto const observe = [&step, &expectedDeltas, &expectedPcs, maxOffset](eh_frame::CfiInstruction const &instruction,
                                                                         eh_frame::FrameState const &state) {
    EXPECT_EQ(state.functionIndex, 9U);
    EXPECT_EQ(state.cfaRegister, 31U);
    if (step < expectedDeltas.size()) {
      EXPECT_EQ(instruction.opcode, eh_frame::CfiOpcode::AdvanceLoc);
      EXPECT_EQ(instruction.operands.advanceLoc, expectedDeltas[step]);
      EXPECT_EQ(instruction.pc, expectedPcs[step]);
      EXPECT_EQ(state.cfaOffset, 0U);
      EXPECT_EQ(state.returnAddressLocation.type, eh_frame::FrameLocation::Type::Register);
      EXPECT_EQ(state.returnAddressLocation.value.registerNumber, 30U);
    } else {
      EXPECT_EQ(step, expectedDeltas.size());
      EXPECT_EQ(instruction.opcode, eh_frame::CfiOpcode::DefCfaOffset);
      EXPECT_EQ(instruction.operands.cfaOffset, maxOffset);
      EXPECT_EQ(instruction.pc, expectedPcs.back());
      EXPECT_EQ(state.cfaOffset, maxOffset);
      EXPECT_EQ(state.returnAddressLocation.type, eh_frame::FrameLocation::Type::Register);
      EXPECT_EQ(state.returnAddressLocation.value.registerNumber, 30U);
    }
    ++step;
  };
  eh_frame::CfiObserver const callback{observe};
  eh_frame::Decoder decoder{Span<uint8_t const>{output.data(), encoder.position()}};
  ASSERT_TRUE(decoder.init());
  eh_frame::FrameState const state{decoder.decodeUntil(0x1117fU, callback)};
  ASSERT_NE(state.returnAddressLocation.type, eh_frame::FrameLocation::Type::None);
  EXPECT_EQ(state.cfaOffset, maxOffset);
  EXPECT_EQ(step, expectedDeltas.size() + 1U);
  eh_frame::Decoder truncatedDecoder{Span<uint8_t const>{output.data(), encoder.position() - 1U}};
  ASSERT_TRUE(truncatedDecoder.init());
  EXPECT_EQ(truncatedDecoder.decodeUntil(0x1000U).returnAddressLocation.type, eh_frame::FrameLocation::Type::None);
  eh_frame::Decoder truncatedCie{Span<uint8_t const>{output.data(), 23U}};
  EXPECT_FALSE(truncatedCie.init());
}

} // namespace vb
