/*
 * Copyright (C) 2025 Bayerische Motoren Werke Aktiengesellschaft (BMW AG)
 * SPDX-License-Identifier: Apache-2.0
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <memory>
#include <random>
#include <sstream>
#include <string>

#include "dbg_fuzz.hpp"
#include "fuzz/reference/FuzzTypes.hpp"

#include "src/WasmModule/WasmModule.hpp"
#include "src/core/common/BinaryModule.hpp"
#include "src/core/common/function_traits.hpp"
#include "src/core/runtime/TrapException.hpp"
#include "src/utils/STDCompilerLogger.hpp"
#include "src/utils/StackTop.hpp"

constexpr uint32_t fuzzHelperBufferSize = 100000U;

GDB_FUZZ_INPUT_BINARY_INIT(fuzzHelperBufferSize) // NOLINT(modernize-avoid-c-arrays)
GDB_FUZZ_OUTPUT(fuzzHelperBufferSize)            // NOLINT(modernize-avoid-c-arrays)
std::array<uint8_t, fuzzHelperBufferSize> safeInput;

std::array<uint64_t, fuzzHelperBufferSize / 8U> largeBuffer;
uint8_t *buffer = vb::pCast<uint8_t *>(largeBuffer.data());

extern "C" {
// Keep this breakpoint hook out of line and observable in optimized builds.
#if defined(__GNUC__)
__attribute__((noinline))
#endif
int32_t GDB_FUZZ_UPDATE(int32_t x) noexcept {
  static volatile uint32_t breakpointMarker{};
  breakpointMarker = breakpointMarker + static_cast<uint32_t>(x);
  return x + 1;
}
}

void basic_memcpy(uint8_t *dest, const volatile uint8_t *src, uint32_t len) noexcept {
  for (uint32_t i = 0; i < len; i++) {
    dest[i] = src[i];
  }
}

constexpr bool logDetailsAndExitOnFirstError = false;

#ifndef __CPTC__

vb::WasmModule::ReallocFunction reallocFunction{&std::realloc};
vb::WasmModule::MallocFunction mallocFunction{&std::malloc};
vb::WasmModule::FreeFunction freeFunction{&std::free};

#elif (CXX_TARGET == ISA_TRICORE)

alignas(8) std::array<uint8_t, 1024U * 290U> jobMemoryRegion{};

alignas(8) std::array<uint8_t, 1024U * 200U> binaryMemoryRegion{};

bool regionInUse1{false};
bool regionInUse2{false};

void *reallocDispatch(void *const ptr, size_t const size) {
  static_cast<void>(size);
  if (ptr == nullptr) {
    if (!regionInUse1) {
      regionInUse1 = true;
      return jobMemoryRegion.data();
    } else if (!regionInUse2) {
      regionInUse2 = true;
      return binaryMemoryRegion.data();
    } else {
      assert(false && "No memory region available for realloc");
    }
  } else if (ptr == static_cast<void *>(jobMemoryRegion.data())) {
    if (size > jobMemoryRegion.size()) {
      assert(false && "Reallocating job memory region to larger size than available");
    }

  } else if (ptr == static_cast<void *>(binaryMemoryRegion.data())) {
    if (size > binaryMemoryRegion.size()) {
      assert(false && "Reallocating binary memory region to larger size than available");
    }
  } else {
    assert(false && "Reallocating memory region that is not job or binary memory region");
  }

  return ptr;
}

void freeDispatch(void *const ptr) {
  if (ptr == static_cast<void *>(jobMemoryRegion.data())) {
    regionInUse1 = false;
  } else if (ptr == static_cast<void *>(binaryMemoryRegion.data())) {
    regionInUse2 = false;
  } else {
    free(ptr);
  }
}

vb::WasmModule::MallocFunction mallocFunction{&std::malloc};
vb::WasmModule::ReallocFunction reallocFunction{&reallocDispatch};
vb::WasmModule::FreeFunction freeFunction{&freeDispatch};
#endif

extern "C" {
volatile uint32_t functionsExecuted = 0;
}

static void executionFailed(std::string const &message) noexcept {
  if (GDB_FUZZ_ITERATION_FAILED) {
    return;
  }

  std::cout << "FAILED due to: " << message << std::endl;

  static_cast<void>(memset(VBHELPER_GDB_FUZZ_OUTPUT_MESSAGE, 0, static_cast<size_t>(sizeof(VBHELPER_GDB_FUZZ_OUTPUT_MESSAGE))));

  VBHELPER_GDB_FUZZ_OUTPUT_MESSAGE_SIZE =
      std::min(static_cast<uint32_t>(message.size()), static_cast<uint32_t>(sizeof(VBHELPER_GDB_FUZZ_OUTPUT_MESSAGE)));
  memcpy(VBHELPER_GDB_FUZZ_OUTPUT_MESSAGE, message.data(), static_cast<size_t>(VBHELPER_GDB_FUZZ_OUTPUT_MESSAGE_SIZE));

  GDB_FUZZ_ITERATION_FAILED = true;

  //   if (logDetailsAndExitOnFirstError) { exit(0); }
}

static uint32_t readPlanU32(uint8_t const *const plan, uint32_t const planLength, uint32_t &offset) {
  if (offset > planLength || planLength - offset < sizeof(uint32_t)) {
    throw std::runtime_error("Truncated reference plan");
  }
  uint32_t value;
  memcpy(&value, plan + offset, sizeof(value));
  offset += sizeof(uint32_t);
  return value;
}

namespace FuzzingSupport {
// Successful runs use the message buffer for the trace; failures overwrite it with the error message.
void record(FuzzTools::ImportFunction function, uint64_t const bits = 0U) noexcept {
  if (VBHELPER_GDB_FUZZ_ITERATION_SKIPPED) {
    return;
  }
  // The function tag determines the signature; two i32 arguments share the payload.
  struct {
    uint32_t function;
    uint32_t low;
    uint32_t high;
  } const data{static_cast<uint32_t>(function), static_cast<uint32_t>(bits), static_cast<uint32_t>(bits >> 32U)};
  static_assert(sizeof(data) == 12U, "Unexpected trace record padding");
  constexpr uint32_t recordSize = sizeof(data);
  uint32_t const length = VBHELPER_GDB_FUZZ_OUTPUT_TRACE_LENGTH;
  if (length > fuzzHelperBufferSize - recordSize) {
    VBHELPER_GDB_FUZZ_ITERATION_SKIPPED = true;
    return;
  }
  memcpy(VBHELPER_GDB_FUZZ_OUTPUT_MESSAGE + length, &data, sizeof(data));
  VBHELPER_GDB_FUZZ_OUTPUT_TRACE_LENGTH = length + recordSize;
}
void logI32(uint32_t const value, void *const ctx) noexcept {
  static_cast<void>(ctx);
  record(FuzzTools::ImportFunction::LogI32, value);
}
void logI64(uint64_t const value, void *const ctx) noexcept {
  static_cast<void>(ctx);
  record(FuzzTools::ImportFunction::LogI64, value);
}
void logF32(float const value, void *const ctx) noexcept {
  static_cast<void>(ctx);
  record(FuzzTools::ImportFunction::LogF32, vb::bit_cast<uint32_t>(value));
}
void logF64(double const value, void *const ctx) noexcept {
  static_cast<void>(ctx);
  record(FuzzTools::ImportFunction::LogF64, vb::bit_cast<uint64_t>(value));
}

void callExport(uint32_t param1, uint32_t flags, void *const ctx) {
  static_cast<void>(ctx);
  record(FuzzTools::ImportFunction::CallExport, (static_cast<uint64_t>(flags) << 32U) | param1);
}

uint32_t sleep(uint32_t param1, uint32_t param2, void *const ctx) {
  static_cast<void>(ctx);
  record(FuzzTools::ImportFunction::Sleep, (static_cast<uint64_t>(param2) << 32U) | param1);
  return 0;
}

uint32_t callExportCatch(uint32_t param1, void *const ctx) {
  static_cast<void>(ctx);
  record(FuzzTools::ImportFunction::CallExportCatch, param1);
  return 0;
}
} // namespace FuzzingSupport

static void resetGlobalFlagsBeforeFuzz() noexcept {
  VBHELPER_GDB_FUZZ_OUTPUT_RESULT_LENGTH = 0;
  VBHELPER_GDB_FUZZ_OUTPUT_TRACE_LENGTH = 0;
  VBHELPER_GDB_FUZZ_OUTPUT_MESSAGE_SIZE = 0;
  VBHELPER_GDB_FUZZ_ITERATION_SKIPPED = false;
}

static void fuzz(uint8_t const *const stackTop) noexcept {
  static_cast<void>(GDB_FUZZ_UPDATE(5));
  resetGlobalFlagsBeforeFuzz();

  uint32_t const inputLength = GDB_FUZZ_INPUT_BINARY_ACTUAL_LENGTH;
  uint32_t const planLength = GDB_FUZZ_INPUT_PLAN_LENGTH;
  if (inputLength > safeInput.size() || planLength > inputLength) {
    executionFailed("Invalid fuzz input lengths");
    return;
  }
  basic_memcpy(safeInput.data(), GDB_FUZZ_INPUT_BINARY, inputLength);

  uint8_t const *const referencePlan = safeInput.data();
  uint32_t const bytecodeLength = inputLength - planLength;
  uint8_t const *const bytecodeStart = safeInput.data() + planLength;
  vb::Span<uint8_t const> const bytecode = vb::Span<uint8_t const>(bytecodeStart, bytecodeLength);

  static const auto linkedSymbols = vb::make_array(
      DYNAMIC_LINK("fuzzing-support", "log-i32", FuzzingSupport::logI32), DYNAMIC_LINK("fuzzing-support", "log-i64", FuzzingSupport::logI64),
      DYNAMIC_LINK("fuzzing-support", "log-f32", FuzzingSupport::logF32), DYNAMIC_LINK("fuzzing-support", "log-f64", FuzzingSupport::logF64),
      DYNAMIC_LINK("fuzzing-support", "call-export", FuzzingSupport::callExport), DYNAMIC_LINK("fuzzing-support", "sleep", FuzzingSupport::sleep),
      DYNAMIC_LINK("fuzzing-support", "call-export-catch", FuzzingSupport::callExportCatch));

  vb::STDCompilerLogger logger{};
  // Keep the compiled storage alive until after the runtime is destroyed.
  vb::WasmModule::CompileResult compileResult;
  vb::WasmModule wasmModule{logger};

  try {
    uint32_t planOffset = 0U;
    uint32_t const exportCallCount = readPlanU32(referencePlan, planLength, planOffset);
    if (exportCallCount > (planLength - planOffset) / (3U * sizeof(uint32_t))) {
      throw std::runtime_error("Invalid export call count in reference plan");
    }

    vb::Span<vb::NativeSymbol const> const dynamicLinkedSymbols{linkedSymbols.data(), linkedSymbols.size()};
    if (VBHELPER_INPUT_IS_ALREADY_COMPILED) {
      basic_memcpy(buffer, bytecode.data(), static_cast<uint32_t>(bytecode.size()));
      vb::Span<const uint8_t> const execSpan = vb::Span<const uint8_t>(buffer, bytecode.size());

      wasmModule.initFromCompiledBinary(execSpan, dynamicLinkedSymbols, vb::Span<uint8_t const>());
    } else {
      bool highPressure;
#ifdef VB_FORCE_HIGH_REGISTER_PRESSURE
      highPressure = true;
#else
      highPressure = false;
#endif
      compileResult = wasmModule.compile(bytecode, dynamicLinkedSymbols, highPressure);
      wasmModule.initFromCompiledBinary(compileResult.getModule().span(), dynamicLinkedSymbols, compileResult.getDebugSymbol().span());
    }

    try {
      wasmModule.start(stackTop);
    } catch (vb::TrapException const &trapException) {
      if (trapException.getTrapCode() == vb::TrapCode::STACKFENCEBREACHED) {
        throw;
      }
      FuzzingSupport::record(FuzzTools::ImportFunction::StartTrap);
      return;
    }
    if (VBHELPER_GDB_FUZZ_ITERATION_SKIPPED) {
      return;
    }

    for (uint32_t i = 0U; i < exportCallCount; ++i) {
      uint32_t const ordinal = readPlanU32(referencePlan, planLength, planOffset);
      uint32_t const nameLength = readPlanU32(referencePlan, planLength, planOffset);
      if (nameLength > planLength - planOffset) {
        throw std::runtime_error("Truncated export name in reference plan");
      }
      vb::Span<char const> const exportName{vb::pCast<char const *>(referencePlan + planOffset), nameLength};
      planOffset += nameLength;
      uint32_t const resultCount = readPlanU32(referencePlan, planLength, planOffset);
      if (resultCount > (fuzzHelperBufferSize - VBHELPER_GDB_FUZZ_OUTPUT_RESULT_LENGTH) / sizeof(uint64_t)) {
        VBHELPER_GDB_FUZZ_ITERATION_SKIPPED = true;
        return;
      }

      // Raw calls write one 8-byte slot per result; Python decodes the reference type.
      uint8_t *const results = resultCount == 0U ? nullptr : VBHELPER_GDB_FUZZ_OUTPUT_RESULT + VBHELPER_GDB_FUZZ_OUTPUT_RESULT_LENGTH;
      FuzzingSupport::record(FuzzTools::ImportFunction::ExportCall, ordinal);
      if (VBHELPER_GDB_FUZZ_ITERATION_SKIPPED) {
        return;
      }
      try {
        wasmModule.callRawExportedFunctionByName(exportName, stackTop, nullptr, results);
        VBHELPER_GDB_FUZZ_OUTPUT_RESULT_LENGTH += resultCount * 8U;
      } catch (vb::TrapException const &trapException) {
        if (trapException.getTrapCode() == vb::TrapCode::STACKFENCEBREACHED) {
          throw;
        }
        FuzzingSupport::record(FuzzTools::ImportFunction::ExportTrap, ordinal);
      }
      if (VBHELPER_GDB_FUZZ_ITERATION_SKIPPED) {
        return;
      }
      functionsExecuted++;
    }

    if (planOffset != planLength) {
      throw std::runtime_error("Trailing data in reference plan");
    }
  } catch (vb::ImplementationLimitationException const &) {
    VBHELPER_GDB_FUZZ_ITERATION_SKIPPED = true;
  } catch (vb::TrapException const &e) {
    if (e.getTrapCode() == vb::TrapCode::STACKFENCEBREACHED) {
      VBHELPER_GDB_FUZZ_ITERATION_SKIPPED = true;
    } else {
      executionFailed(e.what());
    }
  } catch (std::exception &e) {
    executionFailed(e.what());
  }
}

int main() {
  vb::WasmModule::initEnvironment(mallocFunction, reallocFunction, freeFunction);
  buffer += 8U;
  uintptr_t rawBuffer = vb::pToNum(buffer);
  rawBuffer &= ~7U;
  buffer = vb::numToP<uint8_t *>(rawBuffer);

  std::cout << "Starting fuzzer  ...\n";
  uint8_t const *const stackTop{vb::pCast<uint8_t const *>(vb::getStackTop())};
  while (true) {
    fuzz(stackTop);
  }

  vb::WasmModule::destroyEnvironment();
}
