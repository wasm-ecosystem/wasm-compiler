///
/// @file EhFrameEncoder.hpp
/// @copyright Copyright (C) 2025 Bayerische Motoren Werke Aktiengesellschaft (BMW AG)
/// SPDX-License-Identifier: Apache-2.0
///
#ifndef EHFRAMEENCODER_HPP
#define EHFRAMEENCODER_HPP

#include <cstdint>

#include "EhFrame.hpp"
#include "Span.hpp"

#include "src/config.hpp"

namespace vb {
namespace eh_frame {

///
/// @brief Encode the project's .eh_frame format
///
class Encoder final {
public:
  ///
  /// @brief Initialize an encoder
  ///
  /// @param output Destination buffer
  /// @param returnAddressRegister Return-address register number
  ///
  Encoder(Span<uint8_t> const &output, uint8_t const returnAddressRegister) VB_NOEXCEPT;

  ///
  /// @brief Write the fixed CIE
  ///
  /// @return True if the CIE was written
  ///
  bool writeCie() VB_NOEXCEPT;

  ///
  /// @brief Begin an FDE
  ///
  /// @param initialLocation Start offset from the machine-code base
  /// @param functionIndex Wasm function index
  /// @return True if the FDE was started
  ///
  bool beginFde(uint32_t const initialLocation, uint32_t const functionIndex) VB_NOEXCEPT;

  ///
  /// @brief Finish the current FDE
  ///
  /// @param addressRange Function code size in bytes
  /// @return True if the FDE was finished
  ///
  bool endFde(uint32_t const addressRange) VB_NOEXCEPT;

  ///
  /// @brief Advance the FDE location
  ///
  /// @param delta PC delta
  /// @return True if the instruction was emitted
  ///
  bool advanceLoc(uint32_t const delta) VB_NOEXCEPT;

  ///
  /// @brief Set the CFA offset
  ///
  /// @param byteOffset CFA offset in bytes
  /// @return True if the instruction was emitted
  ///
  bool defCfaOffset(uint32_t const byteOffset) VB_NOEXCEPT;

  ///
  /// @brief Set the return address location relative to the CFA
  ///
  /// @param factoredOffset Offset factor
  /// @return True if the instruction was emitted
  ///
  bool offsetReturnAddress(uint32_t const factoredOffset) VB_NOEXCEPT;

  ///
  /// @brief Recover the return address from its current value
  ///
  /// @return True if the instruction was emitted
  ///
  bool sameValueReturnAddress() VB_NOEXCEPT;

  ///
  /// @brief Get the current output position
  ///
  /// @return Output position
  ///
  uint32_t position() const VB_NOEXCEPT;

private:
  ///
  /// @brief Write one byte
  ///
  /// @param value Byte to write
  /// @return True if the byte was written
  ///
  bool writeByte(uint8_t const value) VB_NOEXCEPT;

  ///
  /// @brief Write a fixed-width little-endian integer
  ///
  /// @param value Integer to write
  /// @param byteCount Integer width in bytes
  /// @return True if the integer was written
  ///
  bool writeLittleEndian(uint64_t const value, uint8_t const byteCount) VB_NOEXCEPT;

  ///
  /// @brief Write an unsigned LEB128 integer
  ///
  /// @param value Integer to write
  /// @return True if the integer was written
  ///
  bool writeUleb128(uint64_t value) VB_NOEXCEPT;

  ///
  /// @brief Encode a typed CFI instruction
  ///
  /// @param instruction Instruction and its active operands
  /// @return True if the instruction was emitted
  ///
  bool writeCfiInstruction(CfiInstruction const &instruction) VB_NOEXCEPT;

  ///
  /// @brief Update a fixed-width little-endian integer in the output
  ///
  /// @param offset Output offset
  /// @param value Integer to write
  /// @param byteCount Integer width in bytes
  ///
  void patchLittleEndian(uint32_t const offset, uint32_t const value, uint8_t const byteCount) VB_NOEXCEPT;

  Span<uint8_t> output_;          ///< Destination buffer
  uint32_t position_;             ///< Current output position
  uint32_t activeRecordOffset_;   ///< Current record offset
  uint32_t activeRangeOffset_;    ///< Current FDE range offset
  uint8_t returnAddressRegister_; ///< Return-address register number
};

} // namespace eh_frame
} // namespace vb

#endif
