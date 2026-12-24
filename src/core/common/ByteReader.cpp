///
/// @file ByteReader.cpp
/// @copyright Copyright (C) 2025 Bayerische Motoren Werke Aktiengesellschaft (BMW AG)
/// SPDX-License-Identifier: Apache-2.0
///
#include <cstddef>
#include <cstdint>
#include <cstring>

#include "ByteReader.hpp"
#include "Span.hpp"

#include "src/config.hpp"
#include "src/core/common/util.hpp"

namespace vb {

bool ByteReader::setCursor(size_t const cursor) VB_NOEXCEPT {
  if (cursor > limit_) {
    return false;
  }
  cursor_ = cursor;
  return true;
}

bool ByteReader::setLimit(size_t const limit) VB_NOEXCEPT {
  if ((limit > bytes_.size()) || (cursor_ > limit)) {
    return false;
  }
  limit_ = limit;
  return true;
}

bool ByteReader::skip(size_t const count) VB_NOEXCEPT {
  if (count > bytesLeft()) {
    return false;
  }
  cursor_ += count;
  return true;
}

bool ByteReader::readByteImpl(void *const value) VB_NOEXCEPT {
  if (cursor_ >= limit_) {
    return false;
  }
  static_cast<void>(std::memcpy(value, bytes_.data() + cursor_, sizeof(uint8_t)));
  ++cursor_;
  return true;
}

bool ByteReader::readLittleEndian(uint8_t const width, uint64_t &value) VB_NOEXCEPT {
  if (((width == 0U) || (width > sizeof(value))) || (static_cast<size_t>(width) > bytesLeft())) {
    return false;
  }
  value = 0U;
  for (uint8_t index{0U}; index < width; ++index) {
    uint8_t const byte{bytes_[cursor_]};
    ++cursor_;
    value |= static_cast<uint64_t>(byte) << (static_cast<uint32_t>(index) * 8U);
  }
  return true;
}

bool ByteReader::readLEB128(bool const signedInt, uint32_t const maxBits, uint64_t &value) VB_NOEXCEPT {
  if ((maxBits == 0U) || (maxBits > 64U)) {
    return false;
  }
  uint64_t result{0U};
  uint32_t bitsWritten{0U};
  uint8_t byte{0xFFU};
  while ((static_cast<uint32_t>(byte) & 0x80U) != 0U) {
    if (!readByte(byte)) {
      return false;
    }
    if (bitsWritten >= maxBits) {
      // One full byte too many -> malformed
      return false;
    }
    uint32_t const lowByte{static_cast<uint32_t>(byte) & 0x7F_U32};
    result |= static_cast<uint64_t>(lowByte) << static_cast<uint64_t>(bitsWritten);
    bitsWritten = bitsWritten + 7U;
    if (bitsWritten > maxBits) {
      // More bits written than allowed
      if (signedInt && ((static_cast<uint32_t>(byte) & (1_U32 << (6_U32 - (bitsWritten - maxBits)))) != 0_U32)) {
        // If it is signed and negative (sign bit set) "1" padding allowed
        uint32_t const bitMask{(0xFF_U32 << ((6_U32 - (bitsWritten - maxBits)) + 1_U32)) & 0b01111111_U32};
        if ((static_cast<uint32_t>(byte) & bitMask) != bitMask) {
          return false;
        }
      } else {
        // Zero padding allowed if unsigned or positive signed integer
        uint32_t const bitMask{(0xFF_U32 << ((6_U32 - (bitsWritten - maxBits)) + 1_U32)) & 0b01111111_U32};
        if ((static_cast<uint32_t>(byte) & bitMask) != 0U) {
          return false;
        }
      }
    }
  }
  // Can also be used if bitsWritten > maxBits because valid padding has already been established and is guaranteed to
  // correspond to the sign bit
  if ((signedInt && ((static_cast<uint32_t>(byte) & 0x40U) != 0U)) && (bitsWritten < 64_U32)) {
    // Sign extend
    uint64_t const signExtensionMask{0xFF'FF'FF'FF'FF'FF'FF'FFLLU << static_cast<uint64_t>(bitsWritten)};
    result |= signExtensionMask;
  }
  value = result;
  return true;
}

} // namespace vb
