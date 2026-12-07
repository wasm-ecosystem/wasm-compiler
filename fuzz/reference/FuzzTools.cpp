/*
 * Copyright (C) 2026 Bayerische Motoren Werke Aktiengesellschaft (BMW AG)
 * SPDX-License-Identifier: Apache-2.0
 */

#include <array>
#include <binaryen-c.h>
#include <cstdint>
#include <cstdlib>
#include <memory>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

#include "FuzzTools.hpp"
#include "wabt/binary-reader.h"
#include "wabt/error-formatter.h"
#include "wabt/interp/binary-reader-interp.h"
#include "wabt/interp/interp-util.h"
#include "wabt/interp/interp.h"
#include "wabt/stream.h"

namespace FuzzTools {

std::vector<uint8_t> generateBinary(std::string const &seed) {
  std::unique_ptr<std::remove_pointer_t<BinaryenModuleRef>, decltype(&BinaryenModuleDispose)> module{BinaryenModuleCreate(), &BinaryenModuleDispose};
  if (!module) {
    throw Error("Cannot create Binaryen module");
  }

  BinaryenFeatures const features = BinaryenFeatureMVP() | BinaryenFeatureMutableGlobals() | BinaryenFeatureSignExt() | BinaryenFeatureMultivalue() |
                                    BinaryenFeatureTailCall() | BinaryenFeatureBulkMemoryOpt();
  BinaryenModuleSetFeatures(module.get(), features);
  BinaryenSetOptimizeLevel(2);
  BinaryenSetGenerateStackIR(true);
  BinaryenSetOptimizeStackIR(true);

  BinaryenModuleTranslateToFuzz(module.get(), seed.data(), seed.size());
  BinaryenModuleOptimize(module.get());
  std::array<char const *, 1> passes{"denan"};
  BinaryenModuleRunPasses(module.get(), passes.data(), passes.size());
  if (!BinaryenModuleValidate(module.get())) {
    throw Error("Invalid module after Binaryen optimization");
  }

  BinaryenSetDebugInfo(false);
  BinaryenModuleAllocateAndWriteResult const output = BinaryenModuleAllocateAndWrite(module.get(), nullptr);
  std::unique_ptr<void, decltype(&std::free)> binary{output.binary, &std::free};
  std::unique_ptr<char, decltype(&std::free)> sourceMap{output.sourceMap, &std::free};
  if (!binary || output.binaryBytes == 0) {
    throw Error("Cannot write Binaryen module");
  }

  auto const *begin = static_cast<uint8_t const *>(binary.get());
  return {begin, begin + output.binaryBytes};
}

ReferenceOutput generateReferenceOutput(std::vector<uint8_t> const &wasm) {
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
  wabt::MemoryStream output;
  interp::RefVec imports;
  for (auto const &import : module->desc().imports) {
    if (import.type.type->kind != wabt::ExternalKind::Func) {
      imports.push_back(interp::Ref::Null);
      continue;
    }

    auto const functionType = *wabt::cast<interp::FuncType>(import.type.type.get());
    std::string const name = import.type.module + "." + import.type.name;
    auto hostFunction = interp::HostFunc::New(
        store, functionType,
        [&output, functionType, name](interp::Thread &, interp::Values const &parameters, interp::Values &results, interp::Trap::Ptr *trap) {
          output.Writef("called host ");
          interp::WriteCall(&output, name, functionType, parameters, results, *trap);
          return wabt::Result::Ok;
        });
    imports.push_back(hostFunction.ref());
  }

  interp::Trap::Ptr trap;
  interp::Instance::Ptr instance = interp::Instance::Instantiate(store, module.ref(), imports, &trap);
  if (!instance) {
    throw Error("Error initializing reference module: " + trap->message());
  }

  std::optional<std::string> startTrap;
  for (auto const &start : starts) {
    auto function = store.UnsafeGet<interp::Func>(instance->funcs()[start.func_index]);
    interp::Values const parameters;
    interp::Values results;
    interp::Trap::Ptr callTrap;
    if (wabt::Failed(function->Call(store, parameters, results, &callTrap))) {
      if (!callTrap) {
        throw Error("Reference start execution failed without a trap");
      }
      startTrap = callTrap->message();
      break;
    }
  }

  if (!startTrap) {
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
      // Export traps are reference results, not interpreter failures.
      static_cast<void>(function->Call(store, parameters, results, &callTrap));
      interp::WriteCall(&output, export_.type.name, *functionType, parameters, results, callTrap);
    }
  }

  if (wabt::Failed(output.result())) {
    throw Error("Cannot generate reference output");
  }
  auto const &data = output.output_buffer().data;
  return {std::string{data.begin(), data.end()}, std::move(startTrap)};
}

} // namespace FuzzTools
