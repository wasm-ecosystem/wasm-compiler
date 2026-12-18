/*
 * Copyright (C) 2026 Bayerische Motoren Werke Aktiengesellschaft (BMW AG)
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef FUZZ_REFERENCE_FUZZTOOLS_HPP
#define FUZZ_REFERENCE_FUZZTOOLS_HPP

#include <array>
#include <binaryen-c.h>
#include <cstdint>
#include <cstdlib>
#include <memory>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <vector>

#include "FuzzTypes.hpp"

namespace FuzzTools {

class Error : public std::runtime_error {
public:
  using std::runtime_error::runtime_error;
};

struct ReferenceOutput {
  std::vector<Record> records;
  std::vector<ReferenceValue> values;
  struct ExportCall {
    uint32_t ordinal;
    std::string name;
    std::vector<ValueType> resultTypes;
  };
  std::vector<ExportCall> exportCalls;
};

// Qemu favors smaller Wasm for faster target compilation; Native favors faster
// generation. Running denan before O2 lets optimization remove unused helpers,
// but costs more than running O2 before denan.
enum class GenerationMode { Native, Qemu };

template <GenerationMode Mode> inline std::vector<uint8_t> generateBinary(std::string const &seed) {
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
  std::array<char const *, 1> passes{"denan"};
  if constexpr (Mode == GenerationMode::Native) {
    BinaryenModuleOptimize(module.get());
    BinaryenModuleRunPasses(module.get(), passes.data(), passes.size());
  } else {
    BinaryenModuleRunPasses(module.get(), passes.data(), passes.size());
    BinaryenModuleOptimize(module.get());
  }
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

ReferenceOutput generateReferenceOutput(std::vector<uint8_t> const &wasm);

} // namespace FuzzTools

#endif
