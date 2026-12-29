///
/// @file EhFrameDecoder.hpp
/// @copyright Copyright (C) 2025 Bayerische Motoren Werke Aktiengesellschaft (BMW AG)
/// SPDX-License-Identifier: Apache-2.0
///
#ifndef EHFRAMEDECODER_HPP
#define EHFRAMEDECODER_HPP

#include <cstdint>

#include "ByteReader.hpp"
#include "EhFrame.hpp"
#include "FunctionRef.hpp"
#include "Span.hpp"

#include "src/config.hpp"

namespace vb {
namespace eh_frame {

/// @brief Storage for a recovered value's register or CFA-relative stack offset
union FrameLocationStorage final {
  uint32_t registerNumber;    ///< Register containing the value
  uint32_t stackOffset;       ///< Bytes below the CFA
  CfiAddressOperands address; ///< Address relative to a register other than the CFA
};

/// @brief Location of a recovered value
class FrameLocation final {
public:
  /// @brief Location kind
  enum class Type : uint8_t {
    None,     ///< No matching recovery rule
    Register, ///< Value is in a register
    Stack,    ///< Value is at an offset below the CFA
    Memory,   ///< Value is at a register plus a signed displacement
  };

  Type type{Type::None};          ///< Active location member
  FrameLocationStorage value{0U}; ///< Active location data
};

/// @brief Recovered frame locations at a program counter
class FrameState final {
public:
  ///
  /// @brief Create an invalid frame state
  ///
  static FrameState invalid() VB_NOEXCEPT {
    return FrameState{};
  }

  uint32_t functionIndex{0U};            ///< Wasm function index
  uint32_t cfaRegister{0U};              ///< Base register for the caller SP
  uint32_t cfaOffset{0U};                ///< Bytes added to the base register to obtain the caller SP (CFA)
  FrameLocation returnAddressLocation{}; ///< Return-address location
};

/// @brief Observe a decoded CFI instruction and the recovered frame state after it
using CfiObserver = FunctionRef<void(CfiInstruction const &, FrameState const &)>;

///
/// @brief Look up the frame state in an .eh_frame section
///
class Decoder final {
public:
  ///
  /// @brief Initialize a decoder
  ///
  /// @param ehFrameSection Serialized .eh_frame data, valid for the lifetime of the decoder
  ///
  inline explicit Decoder(Span<uint8_t const> const &ehFrameSection) VB_NOEXCEPT : reader_(ehFrameSection),
                                                                                   fdeOffset_(0U),
                                                                                   cieCfiOffset_(0U),
                                                                                   cieEnd_(0U),
                                                                                   returnAddressRegister_(0U),
                                                                                   dataAlignmentMagnitude_(dataAlignmentMagnitude) {
  }

  ///
  /// @brief Read the CIE header and locate the first FDE
  ///
  /// @return True if the CIE header was read successfully
  ///
  bool init() VB_NOEXCEPT;

  ///
  /// @brief Decode the matching FDE through the exit PC after initialization
  ///
  /// @param exitPc Inclusive machine-code offset at which to stop
  /// @param observer Optional non-throwing observer of each instruction through the exit PC
  /// @return Recovered frame state; returnAddressLocation.type is None when no usable FDE covers the address
  ///
  FrameState decodeUntil(uint32_t const exitPc, CfiObserver const &observer = CfiObserver{nullptr}) VB_NOEXCEPT;

private:
  /// @brief Decoded metadata describing one FDE's code range
  class FdeHeader final {
  public:
    uint32_t functionIndex{0U}; ///< Wasm function index
    uint32_t pc{0U};            ///< Initial machine-code offset
    uint32_t addressRange{0U};  ///< Machine-code range length
  };

  ///
  /// @brief Read the next FDE header and bound the reader to that record
  ///
  /// @param header Receives the decoded FDE header
  /// @return True if the FDE header is valid
  ///
  bool readFdeHeader(FdeHeader &header) VB_NOEXCEPT;

  ///
  /// @brief Find the FDE covering the requested PC and interpret its CFI
  ///
  /// @param exitPc Inclusive stopping PC
  /// @param observer Optional instruction observer
  /// @return Frame state; returnAddressLocation.type is None if no usable FDE covers the address
  ///
  FrameState scanCfi(uint32_t const exitPc, CfiObserver const &observer) VB_NOEXCEPT;

  ///
  /// @brief Interpret the CIE and FDE instructions to produce a frame state
  ///
  /// @param header Matching FDE header
  /// @param exitPc Inclusive stopping PC
  /// @param observer Optional FDE instruction observer
  /// @return Frame state; returnAddressLocation.type is None if interpretation failed
  ///
  FrameState interpretCfi(FdeHeader const &header, uint32_t const exitPc, CfiObserver const &observer) VB_NOEXCEPT;

  ByteReader reader_;              ///< Reader for the serialized section and current CIE or FDE
  size_t fdeOffset_;               ///< Offset of the first FDE after initialization
  size_t cieCfiOffset_;            ///< Offset of the CIE instructions
  size_t cieEnd_;                  ///< End offset of the CIE record
  uint8_t returnAddressRegister_;  ///< CIE return-address register
  uint8_t dataAlignmentMagnitude_; ///< CIE data alignment magnitude
};

} // namespace eh_frame
} // namespace vb

#endif
