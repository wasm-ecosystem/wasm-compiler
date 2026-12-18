/*
 * Copyright (C) 2026 Bayerische Motoren Werke Aktiengesellschaft (BMW AG)
 * SPDX-License-Identifier: Apache-2.0
 */

#include <algorithm>
#include <cstdint>
#include <initializer_list>
#include <utility>
#include <vector>

#include "FuzzTools.hpp"
#include "wabt/binary-reader.h"
#include "wabt/error-formatter.h"
#include "wabt/interp/binary-reader-interp.h"
#include "wabt/interp/interp-util.h"
#include "wabt/interp/interp.h"

namespace FuzzTools {

namespace {

bool hasSignature(wabt::interp::FuncType const &functionType, std::initializer_list<wabt::Type> params, std::initializer_list<wabt::Type> results) {
  return std::equal(functionType.params.begin(), functionType.params.end(), params.begin(), params.end()) &&
         std::equal(functionType.results.begin(), functionType.results.end(), results.begin(), results.end());
}

ValueType getValueType(wabt::Type type) {
  switch (type) {
  case wabt::Type::I32:
    return ValueType::I32;
  case wabt::Type::I64:
    return ValueType::I64;
  case wabt::Type::F32:
    return ValueType::F32;
  case wabt::Type::F64:
    return ValueType::F64;
  default:
    throw Error("Unsupported reference result type");
  }
}

ReferenceValue getReferenceValue(wabt::Type type, wabt::interp::Value const &value) {
  switch (type) {
  case wabt::Type::I32:
    return {ValueType::I32, value.Get<uint32_t>()};
  case wabt::Type::I64:
    return {ValueType::I64, value.Get<uint64_t>()};
  case wabt::Type::F32:
    return {ValueType::F32, wabt::Bitcast<uint32_t>(value.Get<float>())};
  case wabt::Type::F64:
    return {ValueType::F64, wabt::Bitcast<uint64_t>(value.Get<double>())};
  default:
    throw Error("Unsupported reference result type");
  }
}

void appendRecord(std::vector<Record> &records, ImportFunction function, wabt::interp::ValueTypes const &types, wabt::interp::Values const &values) {
  Record instruction{function, {}};
  for (size_t i = 0; i < values.size(); ++i) {
    instruction.params.push_back(getReferenceValue(types[i], values[i]));
  }
  records.push_back(std::move(instruction));
}

template <ImportFunction Function>
wabt::interp::HostFunc::Callback makeImportCallback(wabt::interp::FuncType const &functionType, std::vector<Record> &records) {
  return [functionType, &records](wabt::interp::Thread &, wabt::interp::Values const &parameters, wabt::interp::Values &results,
                                  wabt::interp::Trap::Ptr *) {
    static_cast<void>(results);
    appendRecord(records, Function, functionType.params, parameters);
    return wabt::Result::Ok;
  };
}

wabt::interp::HostFunc::Callback makeImportCallback(wabt::interp::FuncType const &functionType, std::vector<Record> &records) {
  using Type = wabt::Type;
  if (hasSignature(functionType, {Type::I32}, {}))
    return makeImportCallback<ImportFunction::LogI32>(functionType, records);
  if (hasSignature(functionType, {Type::I64}, {}))
    return makeImportCallback<ImportFunction::LogI64>(functionType, records);
  if (hasSignature(functionType, {Type::F32}, {}))
    return makeImportCallback<ImportFunction::LogF32>(functionType, records);
  if (hasSignature(functionType, {Type::F64}, {}))
    return makeImportCallback<ImportFunction::LogF64>(functionType, records);
  if (hasSignature(functionType, {Type::I32, Type::I32}, {}))
    return makeImportCallback<ImportFunction::CallExport>(functionType, records);
  if (hasSignature(functionType, {Type::I32, Type::I32}, {Type::I32}))
    return makeImportCallback<ImportFunction::Sleep>(functionType, records);
  if (hasSignature(functionType, {Type::I32}, {Type::I32}))
    return makeImportCallback<ImportFunction::CallExportCatch>(functionType, records);
  throw Error("Unsupported reference import signature");
}

} // namespace

ReferenceOutput generateReferenceOutput(std::vector<uint8_t> const &wasm) {
  ReferenceOutput output;
  namespace interp = wabt::interp;

  wabt::Features const features;
  wabt::ReadBinaryOptions const options{features, nullptr, true, true, true};
  wabt::Errors errors;
  interp::ModuleDesc description;
  if (wabt::Failed(interp::ReadBinaryInterp("fuzz.wasm", wasm, options, &errors, &description))) {
    throw Error(wabt::FormatErrorsToString(errors, wabt::Location::Type::Binary));
  }

  // Run starts separately to distinguish their traps from instantiation errors.
  auto const starts = std::move(description.starts);
  description.starts.clear();
  interp::Store store{features};
  interp::Module::Ptr module = interp::Module::New(store, std::move(description));
  interp::RefVec imports;
  for (auto const &import : module->desc().imports) {
    if (import.type.type->kind != wabt::ExternalKind::Func) {
      imports.push_back(interp::Ref::Null);
      continue;
    }

    auto const functionType = *wabt::cast<interp::FuncType>(import.type.type.get());
    auto hostFunction = interp::HostFunc::New(store, functionType, makeImportCallback(functionType, output.records));
    imports.push_back(hostFunction.ref());
  }

  interp::Trap::Ptr trap;
  interp::Instance::Ptr instance = interp::Instance::Instantiate(store, module.ref(), imports, &trap);
  if (!instance) {
    throw Error("Error initializing reference module: " + trap->message());
  }

  bool startTrapped = false;
  for (auto const &start : starts) {
    auto function = store.UnsafeGet<interp::Func>(instance->funcs()[start.func_index]);
    interp::Values const parameters;
    interp::Values results;
    interp::Trap::Ptr callTrap;
    if (wabt::Failed(function->Call(store, parameters, results, &callTrap))) {
      if (!callTrap) {
        throw Error("Reference start execution failed without a trap");
      }
      startTrapped = true;
      output.records.push_back({ImportFunction::StartTrap, {}});
      break;
    }
  }

  std::vector<ReferenceOutput::ExportCall> exportCalls;
  if (!startTrapped) {
    for (auto const &export_ : module->desc().exports) {
      if (export_.type.type->kind != wabt::ExternalKind::Func) {
        continue;
      }
      auto const *functionType = wabt::cast<interp::FuncType>(export_.type.type.get());
      if (!functionType->params.empty()) {
        continue;
      }
      auto function = store.UnsafeGet<interp::Func>(instance->funcs()[export_.index]);
      interp::Values const parameters;
      interp::Values results;
      interp::Trap::Ptr callTrap;
      uint32_t const ordinal = static_cast<uint32_t>(exportCalls.size());
      ReferenceOutput::ExportCall exportCall;
      exportCall.ordinal = ordinal;
      exportCall.name = export_.type.name;
      output.records.push_back({ImportFunction::ExportCall, {{ValueType::I32, ordinal}}});
      bool const callFailed = wabt::Failed(function->Call(store, parameters, results, &callTrap));
      if (callFailed && !callTrap) {
        throw Error("Reference export execution failed without a trap");
      }

      if (callTrap) {
        output.records.push_back({ImportFunction::ExportTrap, {{ValueType::I32, ordinal}}});
      }
      for (wabt::Type resultType : functionType->results) {
        exportCall.resultTypes.push_back(getValueType(resultType));
      }
      if (!callTrap) {
        for (size_t i = 0; i < results.size(); ++i) {
          output.values.push_back(getReferenceValue(functionType->results[i], results[i]));
        }
      }
      exportCalls.push_back(std::move(exportCall));
    }
  }

  output.exportCalls = std::move(exportCalls);
  return output;
}

} // namespace FuzzTools
