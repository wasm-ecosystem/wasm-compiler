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

#include <atomic>
#include <cassert>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <iomanip>
#include <iostream>
#include <iterator>
#include <optional>
#include <random>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

#include "FuzzTools.hpp"

#include "src/WasmModule/WasmModule.hpp"
#include "src/core/common/VbExceptions.hpp"
#include "src/core/common/function_traits.hpp"
#include "src/core/common/util.hpp"
#include "src/core/runtime/TrapException.hpp"
#include "src/utils/STDCompilerLogger.hpp"
#include "src/utils/StackTop.hpp"

#if ACTIVE_STACK_OVERFLOW_CHECK
#include "src/utils/StackTop.hpp"
#endif

#if __APPLE__
namespace fs = std::__fs::filesystem;
#else
namespace fs = std::filesystem;
#endif

bool isLogDetails = false;
bool isExitOnFirstError = false;

namespace {

uint32_t functionsExecuted = 0, failedExecutions = 0;
fs::path tempDirPath;
std::vector<FuzzTools::ReferenceValue> actualValues;
std::vector<FuzzTools::Record> actualRecords;
std::string seed;
bool next = false;
bool reproduceWithModule = false;
bool reproduceWithSeed = false;

int64_t timeTakenGeneratingBinary = 0;
int64_t timeTakenGeneratingReferenceOutput = 0;
int64_t timeTakenExecutingVB = 0;

struct FuzzData {
  std::vector<uint8_t> bytecode;
  FuzzTools::ReferenceOutput referenceOutput;
};
FuzzData fuzzData;

bool isF32NanBits(uint32_t bits) {
  return std::isnan(vb::bit_cast<float>(bits));
}

bool isF64NanBits(uint64_t bits) {
  return std::isnan(vb::bit_cast<double>(bits));
}

bool referenceValuesMatch(FuzzTools::ReferenceValue const &actual, FuzzTools::ReferenceValue const &expected) {
  if (actual.type != expected.type) {
    return false;
  }
  if (actual.bits == expected.bits) {
    return true;
  }

  switch (actual.type) {
  case FuzzTools::ValueType::F32:
    return isF32NanBits(static_cast<uint32_t>(actual.bits)) && isF32NanBits(static_cast<uint32_t>(expected.bits));
  case FuzzTools::ValueType::F64:
    return isF64NanBits(actual.bits) && isF64NanBits(expected.bits);
  case FuzzTools::ValueType::I32:
  case FuzzTools::ValueType::I64:
    return false;
  default:
    return false;
  }
}

void record(FuzzTools::ImportFunction function, std::initializer_list<FuzzTools::ReferenceValue> params) {
  actualRecords.push_back({function, params});
}

bool recordsMatch(std::vector<FuzzTools::Record> const &actual, std::vector<FuzzTools::Record> const &expected) {
  if (actual.size() != expected.size()) {
    return false;
  }
  for (size_t i = 0; i < actual.size(); ++i) {
    if (actual[i].function != expected[i].function || actual[i].params.size() != expected[i].params.size()) {
      return false;
    }
    for (size_t paramIndex = 0; paramIndex < actual[i].params.size(); ++paramIndex) {
      if (!referenceValuesMatch(actual[i].params[paramIndex], expected[i].params[paramIndex])) {
        return false;
      }
    }
  }
  return true;
}

} // namespace

void generateBinary() {
  try {
    fuzzData.bytecode = FuzzTools::generateBinary<FuzzTools::GenerationMode::Native>(seed);
  } catch (FuzzTools::Error const &error) {
    std::cerr << "Binaryen generation failed: " << error.what() << std::endl;
    std::exit(EXIT_FAILURE);
  }
}

void generateReferenceOutput() {
  try {
    fuzzData.referenceOutput = FuzzTools::generateReferenceOutput(fuzzData.bytecode);
  } catch (FuzzTools::Error const &error) {
    std::cerr << "WABT reference execution failed: " << error.what() << std::endl;
    std::exit(EXIT_FAILURE);
  }
}

static void saveWasmFile(fs::path const &path, std::vector<uint8_t> const &bytecode) {
  std::ofstream output{path, std::ios::binary};
  output.write(vb::pCast<char const *>(bytecode.data()), static_cast<std::streamsize>(bytecode.size()));
  output.close();
  if (!output) {
    std::cerr << "Cannot write Wasm report: " << path << std::endl;
    std::exit(EXIT_FAILURE);
  }
}

void generate() {
  auto const binaryClockStart = std::chrono::system_clock::now();
  generateBinary();
  saveWasmFile(tempDirPath / "fuzz.wasm", fuzzData.bytecode);
  timeTakenGeneratingBinary += std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::system_clock::now() - binaryClockStart).count();

  auto const referenceClockStart = std::chrono::system_clock::now();
  generateReferenceOutput();
  timeTakenGeneratingReferenceOutput +=
      std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::system_clock::now() - referenceClockStart).count();
}

static std::vector<uint8_t> loadWasmFile(fs::path const &path) {
  std::ifstream jobStream{path, std::ios::binary};
  if (!jobStream) {
    throw std::runtime_error("Cannot open Wasm file: " + path.string());
  }
  std::vector<uint8_t> bytecode{std::istreambuf_iterator<char>{jobStream}, {}};
  if (jobStream.bad()) {
    throw std::runtime_error("Cannot read Wasm file: " + path.string());
  }
  return bytecode;
}

void executionFailed() {
  if (reproduceWithModule) {
    // execute --reproduceWithModule do not need store seeds
    std::cout << "Execution in reproduce mode failed" << std::endl;
    std::exit(-1);
  }

  static std::string lastFailedSeed{};

  if (seed == lastFailedSeed) {
    // avoid to store the same module multiple times.
    return;
  }
  lastFailedSeed = seed;

  failedExecutions++;

  fs::path const failedModulesDirectory = tempDirPath / "failedmodules";
  if (!fs::exists(failedModulesDirectory)) {
    fs::create_directory(failedModulesDirectory);
  }

  std::string newFileName;
  for (int i = 0; fs::exists(failedModulesDirectory / newFileName) && i < 100000; ++i) {
    newFileName = "fuzz_" + std::to_string(i) + ".wasm";
  }
  if (!isExitOnFirstError) {
    saveWasmFile(failedModulesDirectory / newFileName, fuzzData.bytecode);
  }

  std::ofstream file;
  fs::path const failedSeedsPath = tempDirPath / "failedseeds.txt";
  std::cout << "Seed " << seed << " failed, will be written to " << failedSeedsPath << " (" << newFileName << ")\n\n";

  constexpr uint32_t mode = static_cast<uint32_t>(std::ios::out) | static_cast<uint32_t>(std::ios::app);
  file.open(failedSeedsPath.string(), static_cast<std::ios::openmode>(mode));
  if (file.fail()) {
    throw std::ios_base::failure(std::strerror(errno));
  }

  file.exceptions(static_cast<std::ios_base::iostate>(static_cast<uint32_t>(file.exceptions()) | static_cast<uint32_t>(std::ios::failbit) |
                                                      static_cast<uint32_t>(std::ifstream::badbit)));

  auto t = std::time(nullptr);
  auto tm = *std::localtime(&t);
  file << std::put_time(&tm, "%d-%m-%Y %H:%M:%S") << " (" << newFileName << ")\n" << seed << "\n\n";
  file.flush();
  file.close();

  next = true;

  if (isExitOnFirstError) {
    std::exit(-1);
  }
}

namespace FuzzingSupport {

void logI32(uint32_t value, void *const ctx) {
  static_cast<void>(ctx);
  record(FuzzTools::ImportFunction::LogI32, {{FuzzTools::ValueType::I32, value}});
}

void logI64(uint64_t value, void *const ctx) {
  static_cast<void>(ctx);
  record(FuzzTools::ImportFunction::LogI64, {{FuzzTools::ValueType::I64, value}});
}

void logF32(float value, void *const ctx) {
  static_cast<void>(ctx);
  record(FuzzTools::ImportFunction::LogF32, {{FuzzTools::ValueType::F32, vb::bit_cast<uint32_t>(value)}});
}

void logF64(double value, void *const ctx) {
  static_cast<void>(ctx);
  record(FuzzTools::ImportFunction::LogF64, {{FuzzTools::ValueType::F64, vb::bit_cast<uint64_t>(value)}});
}

void callExport(uint32_t param1, uint32_t flags, void *const ctx) {
  static_cast<void>(ctx);
  record(FuzzTools::ImportFunction::CallExport, {{FuzzTools::ValueType::I32, param1}, {FuzzTools::ValueType::I32, flags}});
}

uint32_t sleep(uint32_t param1, uint32_t param2, void *const ctx) {
  static_cast<void>(ctx);
  record(FuzzTools::ImportFunction::Sleep, {{FuzzTools::ValueType::I32, param1}, {FuzzTools::ValueType::I32, param2}});
  return 0;
}

uint32_t callExportCatch(uint32_t param1, void *const ctx) {
  static_cast<void>(ctx);
  record(FuzzTools::ImportFunction::CallExportCatch, {{FuzzTools::ValueType::I32, param1}});
  return 0;
}

} // namespace FuzzingSupport

void fuzz() {
  std::vector<uint8_t> const &bytecode = fuzzData.bytecode;
  actualValues.clear();
  actualRecords.clear();
  next = false;

  const auto staticallyLinkedSymbols = vb::make_array(
      DYNAMIC_LINK("fuzzing-support", "log-i32", FuzzingSupport::logI32), DYNAMIC_LINK("fuzzing-support", "log-i64", FuzzingSupport::logI64),
      DYNAMIC_LINK("fuzzing-support", "log-f32", FuzzingSupport::logF32), DYNAMIC_LINK("fuzzing-support", "log-f64", FuzzingSupport::logF64),
      DYNAMIC_LINK("fuzzing-support", "call-export", FuzzingSupport::callExport), DYNAMIC_LINK("fuzzing-support", "sleep", FuzzingSupport::sleep),
      DYNAMIC_LINK("fuzzing-support", "call-export-catch", FuzzingSupport::callExportCatch));
  vb::STDCompilerLogger stdCompilerLogger{};
  vb::WasmModule wasmModule{stdCompilerLogger};
  bool highRegisterPressure;
#ifdef VB_FORCE_HIGH_REGISTER_PRESSURE
  highRegisterPressure = true;
#else
  highRegisterPressure = false;
#endif

  auto const executionClockStart = std::chrono::system_clock::now();
  try {
    vb::Span<uint8_t const> const bytecodeSpan{bytecode.data(), bytecode.size()};
    vb::Span<vb::NativeSymbol const> const symbolSpan{staticallyLinkedSymbols.data(), staticallyLinkedSymbols.size()};
    vb::WasmModule::CompileResult const compileResult = wasmModule.compile(bytecodeSpan, symbolSpan, highRegisterPressure);

    wasmModule.initFromCompiledBinary(compileResult.getModule().span(), symbolSpan, compileResult.getDebugSymbol().span());
    if (isLogDetails) {
      std::cout << "Executing module with seed: " << seed << "\n";
    }

    // Create runtime
    uint8_t const *const stackTop{vb::pCast<uint8_t const *>(vb::getStackTop())};

    bool startTrapped = false;
    try {
      wasmModule.start(stackTop);
    } catch (vb::TrapException const &trapException) {
      if (trapException.getTrapCode() == vb::TrapCode::STACKFENCEBREACHED) {
        throw;
      }
      startTrapped = true;
      record(FuzzTools::ImportFunction::StartTrap, {});
    }
    if (isLogDetails && startTrapped) {
      std::cout << "start() trapped\n";
    }

    for (FuzzTools::ReferenceOutput::ExportCall const &exportCall : fuzzData.referenceOutput.exportCalls) {
      if (next || startTrapped) {
        break;
      }

      std::vector<uint8_t> results(exportCall.resultTypes.size() * 8U);
      bool exportTrapped = false;
      record(FuzzTools::ImportFunction::ExportCall, {{FuzzTools::ValueType::I32, exportCall.ordinal}});
      try {
        vb::Span<char const> const exportName{exportCall.name.data(), exportCall.name.size()};
        wasmModule.callRawExportedFunctionByName(exportName, stackTop, nullptr, results.empty() ? nullptr : results.data());
      } catch (vb::TrapException const &trapException) {
        if (trapException.getTrapCode() == vb::TrapCode::STACKFENCEBREACHED) {
          throw;
        }
        exportTrapped = true;
        record(FuzzTools::ImportFunction::ExportTrap, {{FuzzTools::ValueType::I32, exportCall.ordinal}});
      }

      if (!exportTrapped) {
        for (size_t i = 0; i < exportCall.resultTypes.size(); ++i) {
          uint8_t const *const resultSlot = results.data() + i * 8U;
          switch (exportCall.resultTypes[i]) {
          case FuzzTools::ValueType::I32:
          case FuzzTools::ValueType::F32: {
            uint32_t bits = 0U;
            std::memcpy(&bits, resultSlot, sizeof(bits));
            actualValues.push_back({exportCall.resultTypes[i], bits});
            break;
          }
          case FuzzTools::ValueType::I64:
          case FuzzTools::ValueType::F64: {
            uint64_t bits = 0U;
            std::memcpy(&bits, resultSlot, sizeof(bits));
            actualValues.push_back({exportCall.resultTypes[i], bits});
            break;
          }
          default:
            assert(false && "Unreachable");
            break;
          }
        }
      }
      if (isLogDetails) {
        std::cout << "Export call" << (exportTrapped ? " trapped\n" : " executed\n");
      }
      functionsExecuted++;
    }

    if (!next) {
      if (!recordsMatch(actualRecords, fuzzData.referenceOutput.records)) {
        std::cout << "Ordered record trace mismatch.\n";
        executionFailed();
      }
      std::vector<FuzzTools::ReferenceValue> const &expectedValues = fuzzData.referenceOutput.values;
      if (actualValues.size() != expectedValues.size()) {
        std::cout << "Raw result count mismatch: actual " << actualValues.size() << ", expected " << expectedValues.size() << "\n";
        executionFailed();
      } else {
        for (size_t i = 0; i < actualValues.size(); ++i) {
          if (!referenceValuesMatch(actualValues[i], expectedValues[i])) {
            std::cout << "Raw result mismatch at index " << i << ": actual type " << static_cast<unsigned>(actualValues[i].type) << " bits 0x"
                      << std::hex << actualValues[i].bits << ", expected type " << static_cast<unsigned>(expectedValues[i].type) << " bits 0x"
                      << expectedValues[i].bits << std::dec << "\n";
            executionFailed();
            break;
          }
        }
      }
    }
  } catch (vb::ImplementationLimitationException const &implementationLimitationException) {
    // skip due to implement limitation
    std::cout << "WARN: " << implementationLimitationException.what() << "\n";
  } catch (vb::TrapException const &trapException) {
    switch (trapException.getTrapCode()) {
    case vb::TrapCode::STACKFENCEBREACHED:
      std::cout << "WARN: " << trapException.what() << "\n";
      break;
    default:
      std::cout << trapException.what() << "\n";
      executionFailed();
      break;
    }
  } catch (std::exception const &e) {
    std::cout << "WARN: " << e.what() << "\n";
    executionFailed();
  }
  next = false;

  timeTakenExecutingVB += std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::system_clock::now() - executionClockStart).count();
}

std::string random_string(size_t length, std::function<char()> randChar) {
  std::string str(length, 0);
  std::generate_n(str.begin(), length, randChar);
  return str;
}

int main(int argc, char *argv[]) {
  std::string const identifier = "vb_fuzz";
  std::thread timeoutThread{};
  uint32_t timeout = 0;
  const char *inputTempPath = nullptr;
  vb::WasmModule::initEnvironment(&malloc, &realloc, &free);
  for (int i = 1; i < argc; i++) {
    if (0 == strcmp(argv[i], "--reproduceWithModule")) {
      reproduceWithModule = true;
    } else if (0 == strcmp(argv[i], "--reproduceWithSeed")) {
      reproduceWithSeed = true;
    } else if (0 == strcmp(argv[i], "--exit-on-first-error")) {
      isExitOnFirstError = true;
    } else if (0 == strcmp(argv[i], "--timeout")) {
      i++;
      if (i >= argc) {
        std::cerr << "invalid arguments: --timeout <time(second)>\n";
        std::exit(-1);
      }
      timeout = static_cast<uint32_t>(std::stoul(argv[i]));
    } else {
      inputTempPath = argv[i];
    }
  }
  if (inputTempPath == nullptr) {
    tempDirPath = fs::temp_directory_path() / identifier;
    std::cout << "No path specified. Using " << tempDirPath << "\n";
    create_directory(tempDirPath);
  } else {
    tempDirPath = inputTempPath;
    if (!fs::exists(tempDirPath)) {
      std::cout << tempDirPath << " does not exist. Exiting.\n";
      std::exit(-1);
    }
    if (!reproduceWithModule && !fs::is_directory(tempDirPath)) {
      // only --reproduceWithModule accept a wasm file input.
      std::cout << tempDirPath << " is not a directory. Exiting.\n";
      std::exit(-1);
    }
  }

  if (reproduceWithSeed) {
    isLogDetails = true;
    isExitOnFirstError = true;
    std::ifstream seedFile{tempDirPath / "seed.txt"};
    if (!seedFile) {
      std::cout << "No seed file: " << tempDirPath / "seed.txt" << std::endl;
      std::exit(1);
    }
    seed = std::string{(std::istreambuf_iterator<char>(seedFile)), std::istreambuf_iterator<char>()};
    generate();
    fuzz();
    return 0;
  }

  if (reproduceWithModule) {
    isLogDetails = true;
    isExitOnFirstError = true;
    if (fs::is_regular_file(tempDirPath)) {
      fs::path wasmFilePath = inputTempPath;
      if (fs::path(inputTempPath).extension() == ".wat") {
        wasmFilePath.replace_extension(".wasm");
        std::ostringstream shellCommand;
        shellCommand << "wat2wasm " << inputTempPath << " -o " << wasmFilePath.string();
        int const res = system(shellCommand.str().c_str());
        if (res != 0) {
          std::cerr << "wat2wasm failed for " << inputTempPath << std::endl;
          std::exit(-1);
        }
      } else if (fs::path(inputTempPath).extension() != ".wasm") {
        std::cerr << "Input file must be a .wasm or .wat file" << std::endl;
        std::exit(-1);
      }
      fuzzData.bytecode = loadWasmFile(wasmFilePath);
      generateReferenceOutput();
      fuzz();
      return 0;
    } else if (fs::is_directory(tempDirPath)) {
      for (const fs::directory_entry &entry : fs::directory_iterator(tempDirPath)) {
        if (entry.path().extension() == ".wasm") {
          fuzzData.bytecode = loadWasmFile(entry.path());
          std::cout << "\nStarting fuzzer with fuzzAssets: " << entry.path() << "\n" << std::endl;
          generateReferenceOutput();
          fuzz();
        }
      }
      return 0;
    }
  }

  std::atomic<bool> continueFuzz{true};

  if (timeout != 0) {
    timeoutThread = std::thread{[timeout, &continueFuzz]() {
      std::this_thread::sleep_for(std::chrono::seconds{timeout});
      std::cout << "finish fuzz due to timeout\n";
      continueFuzz = false;
    }};
  }

  std::cout << "Fuzzing in " << tempDirPath << "\n";

  constexpr std::array<char, 89> charset = {"0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ"
                                            "abcdefghijklmnopqrstuvwxyz"
                                            "!$%&/()=?*+'#_-.:,;@^<[]{}"};
  constexpr size_t max_index = (sizeof(charset) - 2);

  std::random_device rd;
  std::random_device::result_type const randomNum = rd();
  std::mt19937 mt(randomNum);
  std::uniform_int_distribution<int> dist(0, max_index);

  std::cout << "Starting fuzzer with seed " << randomNum << std::endl;
  uint64_t iteration = 0;

  uint32_t oldFunctionsExecuted = 0;
  int64_t oldTime = 0;
  auto const execStart = std::chrono::system_clock::now();
  while (continueFuzz) {
    seed = identifier + random_string(1000, [&]() -> char {
             return charset[static_cast<size_t>(dist(mt))];
           });
    generate();
    fuzz();

    iteration++;
    if (iteration % 10000 == 0) {
      int64_t const newTime = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now() - execStart).count();
      std::cout << std::fixed << std::setprecision(1) << functionsExecuted << " function calls (" << iteration << " modules) executed in "
                << static_cast<float>(newTime) / 1000 << " s (" << failedExecutions << " failed) - "
                << static_cast<float>(functionsExecuted - oldFunctionsExecuted) * 1000 / static_cast<float>(newTime - oldTime)
                << " f/s (last 10000), " << static_cast<float>(functionsExecuted) * 1000 / static_cast<float>(newTime) << " f/s (all)\n"
                << std::flush;
      float const factor = 100.0F / (1000 * 1000 * static_cast<float>(newTime - oldTime));
      std::cout << static_cast<float>(timeTakenGeneratingBinary) * factor << "% of time spent generating binaries, "
                << static_cast<float>(timeTakenGeneratingReferenceOutput) * factor << "% for executing reference interp, "
                << static_cast<float>(timeTakenExecutingVB) * factor << "% for VB execution\n\n";
      oldFunctionsExecuted = functionsExecuted;
      oldTime = newTime;
      timeTakenGeneratingBinary = 0;
      timeTakenGeneratingReferenceOutput = 0;
      timeTakenExecutingVB = 0;
    }
  }
  timeoutThread.join();
  vb::WasmModule::destroyEnvironment();
  return 0;
}
