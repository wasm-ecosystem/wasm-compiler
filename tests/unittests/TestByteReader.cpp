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

#include "src/core/common/ByteReader.hpp"

namespace vb {
namespace {

enum class TestByte : uint8_t {
  Value = 0x42U,
};

} // namespace

TEST(TestByteReader, readsBytesAndHonorsCursorLimit) {
  std::array<uint8_t, 3U> const bytes{{0x11U, 0x42U, 0x33U}};
  ByteReader reader{Span<uint8_t const>{bytes}};
  ASSERT_TRUE(reader.setLimit(2U));
  ASSERT_TRUE(reader.skip(1U));
  EXPECT_EQ(reader.getPtr(), bytes.data() + 1U);

  TestByte value{TestByte::Value};
  EXPECT_TRUE(reader.readByte(value));
  EXPECT_EQ(value, TestByte::Value);
  EXPECT_EQ(reader.cursor(), 2U);
  EXPECT_EQ(reader.bytesLeft(), 0U);
  EXPECT_FALSE(reader.readByte(value));
  EXPECT_FALSE(reader.setCursor(3U));
}

TEST(TestByteReader, readsLittleEndianAndRejectsUnavailableWidth) {
  std::array<uint8_t, 4U> const bytes{{0x78U, 0x56U, 0x34U, 0x12U}};
  ByteReader reader{Span<uint8_t const>{bytes}};
  uint64_t value{0U};

  EXPECT_TRUE(reader.readLittleEndian(4U, value));
  EXPECT_EQ(value, 0x12345678U);
  EXPECT_EQ(reader.cursor(), 4U);
  EXPECT_FALSE(reader.readLittleEndian(1U, value));
  EXPECT_FALSE(reader.readLittleEndian(0U, value));
}

TEST(TestByteReader, readsSignedAndUnsignedLeb128AndRejectsMalformedInput) {
  std::array<uint8_t, 3U> const unsignedBytes{{0xe5U, 0x8eU, 0x26U}};
  ByteReader unsignedReader{Span<uint8_t const>{unsignedBytes}};
  uint64_t value{0U};
  EXPECT_TRUE(unsignedReader.readLEB128(false, 32U, value));
  EXPECT_EQ(value, 624485U);

  std::array<uint8_t, 1U> const signedBytes{{0x7fU}};
  ByteReader signedReader{Span<uint8_t const>{signedBytes}};
  EXPECT_TRUE(signedReader.readLEB128(true, 64U, value));
  EXPECT_EQ(value, UINT64_MAX);

  std::array<uint8_t, 1U> const truncatedBytes{{0x80U}};
  ByteReader truncatedReader{Span<uint8_t const>{truncatedBytes}};
  EXPECT_FALSE(truncatedReader.readLEB128(false, 64U, value));

  std::array<uint8_t, 2U> const invalidPaddingBytes{{0xffU, 0x7fU}};
  ByteReader invalidPaddingReader{Span<uint8_t const>{invalidPaddingBytes}};
  EXPECT_FALSE(invalidPaddingReader.readLEB128(false, 8U, value));
}

} // namespace vb
