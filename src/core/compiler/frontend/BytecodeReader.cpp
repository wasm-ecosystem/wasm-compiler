///
/// @file BytecodeReader.cpp
/// @copyright Copyright (C) 2025 Bayerische Motoren Werke Aktiengesellschaft (BMW AG)
/// SPDX-License-Identifier: Apache-2.0
/// Licensed under the Apache License, Version 2.0 (the "License");
/// you may not use this file except in compliance with the License.
/// You may obtain a copy of the License at
///
///     http://www.apache.org/licenses/LICENSE-2.0
///
/// Unless required by applicable law or agreed to in writing, software
/// distributed under the License is distributed on an "AS IS" BASIS,
/// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
/// See the License for the specific language governing permissions and
/// limitations under the License.
///
#include <cstddef>
#include <cstdint>

#include "BytecodeReader.hpp"

#include "src/config.hpp"
#include "src/core/common/ByteReader.hpp"
#include "src/core/common/Span.hpp"
#include "src/core/common/VbExceptions.hpp"
#include "src/core/common/util.hpp"
namespace vb {

BytecodeReader::BytecodeReader(Span<uint8_t const> const &bytecode) VB_NOEXCEPT : reader_{bytecode}, bytecode_{bytecode} {
}

uint32_t BytecodeReader::readLEU32() {
  uint64_t value{0U};
  if (!reader_.readLittleEndian(4U, value)) {
    throw ValidationException(ErrorCode::Bytecode_out_of_range);
  }
  return static_cast<uint32_t>(value);
}

uint64_t BytecodeReader::readLEU64() {
  uint64_t value{0U};
  if (!reader_.readLittleEndian(8U, value)) {
    throw ValidationException(ErrorCode::Bytecode_out_of_range);
  }
  return value;
}

void BytecodeReader::jumpTo(uint8_t const *const ptr) {
  if ((ptr < bytecode_.data()) || (pToNum(ptr) > pToNum(pAddI(bytecode_.data(), bytecode_.size())))) {
    throw ValidationException(ErrorCode::Bytecode_out_of_range);
  }
  size_t const offset{static_cast<size_t>(pSubAddr(ptr, bytecode_.data()))};
  if (!reader_.setCursor(offset)) {
    throw ValidationException(ErrorCode::Bytecode_out_of_range);
  }
}

uint64_t BytecodeReader::readLEB128(bool const signedInt, uint32_t const maxBits) {
  uint64_t value{0U};
  if (!reader_.readLEB128(signedInt, maxBits, value)) {
    throw ValidationException(ErrorCode::Malformed_LEB128_integer__Out_of_bounds_);
  }
  return value;
}

} // namespace vb
