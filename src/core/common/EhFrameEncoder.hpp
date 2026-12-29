///
/// @file EhFrameEncoder.hpp
/// @copyright Copyright (C) 2025 Bayerische Motoren Werke Aktiengesellschaft (BMW AG)
/// SPDX-License-Identifier: Apache-2.0
///
#ifndef EHFRAMEENCODER_HPP
#define EHFRAMEENCODER_HPP

#include <cstdint>

#include "EhFrame.hpp"
#include "ExtendableMemory.hpp"
#include "Span.hpp"

#include "src/config.hpp"
#include "src/core/compiler/common/ManagedBinary.hpp"

namespace vb {
namespace eh_frame {

///
/// @brief Encode the project's .eh_frame format
///
class Encoder final {
public:
  /// @brief Initialize an encoder with a growable, owned output buffer
  /// @param realloc Allocator for the section
  /// @param ctx Allocator context
  inline Encoder(ReallocFnc const realloc, void *const ctx) VB_NOEXCEPT : output_{nullptr, 0U},
                                                                          position_{0U},
                                                                          activeRecordOffset_{0U},
                                                                          activeRangeOffset_{0U},
                                                                          returnAddressRegister_{0U},
                                                                          memory_{realloc, nullptr, 0U, ctx},
                                                                          entryCfaOffset_{0U},
                                                                          alignmentMagnitude_{0U},
                                                                          functionActive_{false},
                                                                          functionStart_{0U},
                                                                          rowPc_{0U},
                                                                          cfaOffset_{0U} {
  }

  /// @brief Write the CIE to the owned buffer
  /// @param rules Backend entry rules
  void writeCie(EntryRules const &rules);

  /// @brief Transfer ownership of the completed section
  /// @return Encoded section, or an empty binary if emission was disabled
  ManagedBinary takeSection() VB_NOEXCEPT;

  /// @brief Begin an FDE in the owned section
  /// @param pc Binary-relative function start
  /// @param functionIndex Wasm function index, or UINT32_MAX for a helper
  void beginFunction(uint32_t const pc, uint32_t const functionIndex);

  /// @brief Finish the current FDE and patch its length and range
  /// @param pc Binary-relative end of the function
  /// @return Whether there was an active FDE to finish
  bool endFunction(uint32_t const pc);

  /// @brief Set the CFA offset at a binary-relative PC
  /// @param pc Binary-relative instruction offset
  /// @param offset CFA offset in bytes
  void setCfaOffset(uint32_t const pc, uint32_t const offset);

  /// @brief Set the CFA base at a binary-relative PC
  /// @param pc Binary-relative instruction offset
  /// @param reg CFI register number
  void setCfaRegister(uint32_t const pc, uint32_t const reg);

  /// @brief Record a return address saved on the stack
  /// @param pc Binary-relative instruction offset
  /// @param spOffset Signed displacement from SP to the return address
  void setReturnAddressOnStack(uint32_t const pc, int32_t const spOffset);

  /// @brief Record a return address held in its register
  /// @param pc Binary-relative instruction offset
  void setReturnAddressInRegister(uint32_t const pc);

  /// @brief Record a return address saved in register-relative memory
  /// @param pc Binary-relative instruction offset
  /// @param reg CFI base register number
  /// @param displacement Signed displacement from the base
  void setReturnAddressAt(uint32_t const pc, uint32_t const reg, int32_t const displacement);

  ///
  /// @brief Get the current output position
  ///
  /// @return Output position
  ///
  uint32_t position() const VB_NOEXCEPT;

private:
  /// @brief Reserve enough space for one record header or row in the owned section
  void reserve();

  /// @brief Reserve space for and advance to a row in the owned section
  /// @param pc Binary-relative instruction offset
  void advanceTo(uint32_t const pc);

  ///
  /// @brief Write the CIE and its initial frame rules
  ///
  /// @param stackPointerRegister Register holding the stack pointer at entry
  /// @param cfaOffset Entry CFA offset
  /// @param returnAddressOffsetFactor Entry return-address offset factor; zero means the return address is in a register
  /// @param alignmentMagnitude Magnitude of the negative data alignment factor
  /// @return True if the CIE was written
  ///
  bool writeCie(uint8_t const stackPointerRegister, uint32_t const cfaOffset, uint32_t const returnAddressOffsetFactor,
                uint8_t const alignmentMagnitude) VB_NOEXCEPT;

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

  /// @brief Change the CFA base register without changing its offset
  /// @param registerNumber New base register
  /// @return True if the instruction was emitted
  ///
  bool defCfaRegister(uint32_t const registerNumber) VB_NOEXCEPT;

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

  /// @brief Recover the return address from memory at a register plus a displacement
  /// @param reg Base register, from 0 through 31
  /// @param displacement Signed displacement in bytes
  /// @return True if the expression was emitted
  ///
  bool returnAddressAt(uint32_t const reg, int32_t const displacement) VB_NOEXCEPT;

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
  ExtendableMemory memory_;       ///< Owned, relocatable section storage
  uint32_t entryCfaOffset_;       ///< Initial CFA offset from the CIE
  uint8_t alignmentMagnitude_;    ///< Magnitude of the CIE data alignment factor
  bool functionActive_;           ///< Whether an owned FDE is open
  uint32_t functionStart_;        ///< Binary-relative start of the current FDE
  uint32_t rowPc_;                ///< Binary-relative PC of the last emitted row
  uint32_t cfaOffset_;            ///< Last emitted CFA offset
};

} // namespace eh_frame
} // namespace vb

#endif
