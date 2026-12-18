/*
 * Copyright (C) 2025 Bayerische Motoren Werke Aktiengesellschaft (BMW AG)
 * SPDX-License-Identifier: Apache-2.0
 */

#include <cstdint>
#include <pybind11/pybind11.h>
#include <string>
#include <utility>
#include <vector>

#include "FuzzTools.hpp"

namespace py = pybind11;

PYBIND11_MODULE(vb_fuzz_native, module) {
  py::enum_<FuzzTools::ValueType>(module, "ValueType")
      .value("I32", FuzzTools::ValueType::I32)
      .value("I64", FuzzTools::ValueType::I64)
      .value("F32", FuzzTools::ValueType::F32)
      .value("F64", FuzzTools::ValueType::F64);

  py::enum_<FuzzTools::ImportFunction>(module, "ImportFunction")
      .value("LogI32", FuzzTools::ImportFunction::LogI32)
      .value("LogI64", FuzzTools::ImportFunction::LogI64)
      .value("LogF32", FuzzTools::ImportFunction::LogF32)
      .value("LogF64", FuzzTools::ImportFunction::LogF64)
      .value("CallExport", FuzzTools::ImportFunction::CallExport)
      .value("Sleep", FuzzTools::ImportFunction::Sleep)
      .value("CallExportCatch", FuzzTools::ImportFunction::CallExportCatch)
      .value("ExportCall", FuzzTools::ImportFunction::ExportCall)
      .value("StartTrap", FuzzTools::ImportFunction::StartTrap)
      .value("ExportTrap", FuzzTools::ImportFunction::ExportTrap);

  module.def("generate_binary", [](std::string const &seed) {
    std::vector<uint8_t> const wasm = FuzzTools::generateBinary<FuzzTools::GenerationMode::Qemu>(seed);
    return py::bytes(reinterpret_cast<char const *>(wasm.data()), wasm.size());
  });

  module.def("generate_reference_output", [](py::bytes const &wasmBytes) {
    std::string const wasmData = py::cast<std::string>(wasmBytes);
    std::vector<uint8_t> const wasm(wasmData.begin(), wasmData.end());
    FuzzTools::ReferenceOutput const reference = FuzzTools::generateReferenceOutput(wasm);

    py::dict result;

    py::list values;
    for (FuzzTools::ReferenceValue const &value : reference.values) {
      values.append(py::make_tuple(value.type, value.bits));
    }
    result["values"] = std::move(values);

    auto convertRecords = [](std::vector<FuzzTools::Record> const &records) {
      py::list converted;
      for (FuzzTools::Record const &instruction : records) {
        py::list params;
        for (FuzzTools::ReferenceValue const &param : instruction.params) {
          params.append(py::make_tuple(param.type, param.bits));
        }
        converted.append(py::make_tuple(instruction.function, std::move(params)));
      }
      return converted;
    };
    result["records"] = convertRecords(reference.records);

    py::list exportCalls;
    for (FuzzTools::ReferenceOutput::ExportCall const &call : reference.exportCalls) {
      py::list resultTypes;
      for (FuzzTools::ValueType type : call.resultTypes) {
        resultTypes.append(type);
      }
      exportCalls.append(py::make_tuple(call.ordinal, py::bytes(call.name.data(), call.name.size()), std::move(resultTypes)));
    }
    result["export_calls"] = std::move(exportCalls);
    return result;
  });
}
