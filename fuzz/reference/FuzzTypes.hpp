/*
 * Copyright (C) 2026 Bayerische Motoren Werke Aktiengesellschaft (BMW AG)
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef FUZZ_REFERENCE_FUZZTYPES_HPP
#define FUZZ_REFERENCE_FUZZTYPES_HPP

#include <cstddef>
#include <cstdint>
#include <vector>

namespace FuzzTools {

enum class ValueType : uint8_t { I32, I64, F32, F64 };

enum class ImportFunction : uint32_t { LogI32, LogI64, LogF32, LogF64, CallExport, Sleep, CallExportCatch, ExportCall, StartTrap, ExportTrap };

struct ReferenceValue {
  ValueType type;
  uint64_t bits;
};

struct Record {
  ImportFunction function;
  std::vector<ReferenceValue> params;
};

constexpr size_t valueSize(ValueType type) noexcept {
  switch (type) {
  case ValueType::I32:
  case ValueType::F32:
    return sizeof(uint32_t);
  case ValueType::I64:
  case ValueType::F64:
    return sizeof(uint64_t);
  default:
    break;
  }
  return 0U;
}

} // namespace FuzzTools

#endif
