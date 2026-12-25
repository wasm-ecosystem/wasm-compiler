///
/// @file ByteReader.hpp
/// @copyright Copyright (C) 2025 Bayerische Motoren Werke Aktiengesellschaft (BMW AG)
/// SPDX-License-Identifier: Apache-2.0
///
#ifndef BYTEREADER_HPP
#define BYTEREADER_HPP

#include <cstddef>
#include <cstdint>
#include <type_traits>

#include "Span.hpp"

namespace vb {

///
/// @brief Read values from a byte span
///
class ByteReader final {
public:
  ///
  /// @brief Initialize the reader
  ///
  /// @param bytes Input data
  ///
  explicit ByteReader(Span<uint8_t const> const &bytes) VB_NOEXCEPT : bytes_{bytes}, cursor_{0U}, limit_{bytes.size()} {
  }

  ///
  /// @brief Get the current position
  ///
  /// @return Current position
  ///
  size_t cursor() const VB_NOEXCEPT {
    return cursor_;
  }

  ///
  /// @brief Get the size of the input
  ///
  /// @return Input size
  ///
  size_t size() const VB_NOEXCEPT {
    return bytes_.size();
  }

  ///
  /// @brief Get the number of remaining bytes
  ///
  /// @return Remaining byte count
  ///
  size_t bytesLeft() const VB_NOEXCEPT {
    return limit_ - cursor_;
  }

  ///
  /// @brief Get the pointer at the current position
  ///
  /// @return Current input pointer
  ///
  uint8_t const *getPtr() const VB_NOEXCEPT {
    return bytes_.data() + cursor_;
  }

  ///
  /// @brief Set the current position
  ///
  /// @param cursor New position
  /// @return True if the position is valid
  ///
  bool setCursor(size_t const cursor) VB_NOEXCEPT;

  ///
  /// @brief Set the read limit
  ///
  /// @param limit New limit
  /// @return True if the limit is valid
  ///
  bool setLimit(size_t const limit) VB_NOEXCEPT;

  ///
  /// @brief Skip bytes
  ///
  /// @param count Number of bytes
  /// @return True if the bytes are available
  ///
  bool skip(size_t const count) VB_NOEXCEPT;

  ///
  /// @brief Read one byte into a one-byte value
  ///
  /// @tparam Dest Destination type
  /// @param value Receives the byte
  /// @return True if a byte is available
  ///
  template <class Dest> bool readByte(Dest &value) VB_NOEXCEPT {
    static_assert(std::is_trivially_copyable<Dest>::value, "readByte requires a trivially copyable destination");
    static_assert(sizeof(Dest) == 1U, "readByte destination must be one byte");
    return readByteImpl(&value);
  }

  ///
  /// @brief Read a little-endian integer
  ///
  /// @param width Integer width in bytes
  /// @param value Receives the integer
  /// @return True if the integer is available
  ///
  bool readLittleEndian(uint8_t const width, uint64_t &value) VB_NOEXCEPT;

  ///
  /// @brief Read a signed or unsigned LEB128 integer
  ///
  /// @param signedInt Whether the integer is signed
  /// @param maxBits Integer width in bits
  /// @param value Receives the integer
  /// @return True if the integer is valid
  ///
  bool readLEB128(bool const signedInt, uint32_t const maxBits, uint64_t &value) VB_NOEXCEPT;

private:
  ///
  /// @brief Read one byte into the provided destination
  ///
  /// @param value Destination for the byte
  /// @return True if a byte is available
  ///
  bool readByteImpl(void *const value) VB_NOEXCEPT;

  Span<uint8_t const> bytes_; ///< Input data
  size_t cursor_;             ///< Current position
  size_t limit_;              ///< Read limit
};

} // namespace vb

#endif
