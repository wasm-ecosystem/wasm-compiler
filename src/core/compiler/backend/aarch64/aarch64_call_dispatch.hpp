///
/// @file aarch64_call_dispatch.hpp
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

#ifndef AARCH64_CALL_DISPATCH_HPP
#define AARCH64_CALL_DISPATCH_HPP

#include <cassert>

#include "src/config.hpp"
#ifdef JIT_TARGET_AARCH64

#include <cstdint>

#include "aarch64_assembler.hpp"
#include "aarch64_cc.hpp"

#include "src/core/compiler/backend/aarch64/aarch64_backend.hpp"
#include "src/core/compiler/common/ParallelMoveResolver.hpp"
#include "src/core/compiler/common/RegMask.hpp"
#include "src/core/compiler/common/Stack.hpp"
namespace vb {
namespace aarch64 {
/// @brief Base class for function call dispatch on AArch64
class CallBase {
protected:
  /// @brief Constructor for CallBase
  /// @param backend Reference to the AArch64 backend
  /// @param sigIndex Function signature index
  /// @param stackParamWidth Width of stack parameters
  /// @param stackReturnWidth Width of stack return values
  CallBase(AArch64_Backend &backend, uint32_t const sigIndex, uint32_t const stackParamWidth, uint32_t const stackReturnWidth) VB_THROW
      : backend_(backend),
        sigIndex_(sigIndex),
        stackParamWidth_(stackParamWidth),
        numReturnValues_(backend.moduleInfo_.getNumReturnValuesForSignature(sigIndex)),
        stackReturnWidth_(stackReturnWidth),
        of_stacktraceRecordAndDebugInfo_(0U),
        of_jobMemoryPtrPtr_(0U),
        of_lr_(0U) {
    prepareStackFrame();
  }

  CallBase(CallBase const &) = delete;
  CallBase(CallBase &&) = delete;
  CallBase &operator=(CallBase const &) & = delete;
  CallBase &operator=(CallBase &&) & = delete;
  ~CallBase() = default;

public:
  /// @brief Store link register to stack
  inline void storeLR() {
    static_assert((ImplementationLimits::numParams * 8U) <= (0xFFFU * 8U), "Too many arguments");
    backend_.as_.INSTR(STR_xT_deref_xN_imm12zxls3_t).setT(REG::LR).setN(REG::SP).setImm12zxls3(SafeUInt<15U>::fromUnsafe(of_lr_))();
  }
  /// @brief Restore link register from stack
  inline void restoreLR() {
    backend_.as_.INSTR(LDR_xT_deref_xN_imm12zxls3_t).setT(REG::LR).setN(REG::SP).setImm12zxls3(SafeUInt<15U>::fromUnsafe(of_lr_))();
  }
  /// @brief Get job memory pointer pointer offset
  inline uint32_t getJobMemoryPtrPtrOffset() const VB_NOEXCEPT {
    return of_jobMemoryPtrPtr_;
  }

  /// @brief Emit function call wrapper with stack trace information
  void emitFncCallWrapper(uint32_t const fncIndex, FunctionRef<void()> const &emitFunctionCallLambda);

  /// @brief getter of stack parameter width
  inline uint32_t getStackParamWidth() const VB_NOEXCEPT {
    return stackParamWidth_;
  }

private:
  /// @brief Prepare stack frame for function call
  void prepareStackFrame();

protected:
  AArch64_Backend &backend_;        ///< Reference to the AArch64 backend
  uint32_t const sigIndex_;         ///< Function signature index
  uint32_t const stackParamWidth_;  ///< Width of stack parameters
  uint32_t const numReturnValues_;  ///< Number of return values
  uint32_t const stackReturnWidth_; ///< Width of stack return values

private:
  // init by prepareStackFrame
  uint32_t of_stacktraceRecordAndDebugInfo_; ///< Offset for stacktrace record
  uint32_t of_jobMemoryPtrPtr_;              ///< Offset for job memory pointer
  uint32_t of_lr_;                           ///< Offset for link register
};
/// @brief Direct V2 import call handler for AArch64
// coverity[autosar_cpp14_m3_4_1_violation]
class DirectV2Import final : public CallBase {
public:
  /// @brief Constructor for DirectV2Import
  /// @param backend Reference to the AArch64 backend
  /// @param sigIndex Function signature index
  DirectV2Import(AArch64_Backend &backend, uint32_t const sigIndex) VB_THROW
      : CallBase(backend, sigIndex, backend.moduleInfo_.getNumParamsForSignature(sigIndex) * 8U,
                 backend.moduleInfo_.getNumReturnValuesForSignature(sigIndex) * 8U) {
  }
  /// @brief Consume function parameter sources into the preserved call frame
  void iterateParams(Stack::iterator const paramsBase);
  /// @brief Set up argument and result pointers and context after restoring the call frame
  void preparePointersAndCtx();
  /// @brief Iterate through function results
  void iterateResults();
};

/// @brief Base class for V1 calling convention
class V1CallBase : public CallBase {
protected:
  /// @brief Constructor for V1CallBase
  /// @param backend Reference to the AArch64 backend
  /// @param sigIndex Function signature index
  /// @param stackParamWidth Width of stack parameters
  V1CallBase(AArch64_Backend &backend, uint32_t const sigIndex, uint32_t const stackParamWidth) VB_THROW
      : CallBase(backend, sigIndex, stackParamWidth, backend.common_.getStackReturnValueWidth(sigIndex)),
        copyResolver(backend.compiler_.getCompilerMemoryAllocFnc(), backend.compiler_.getCompilerMemoryFreeFnc(),
                     backend.compiler_.getCompilerMemoryCtx(), resolverCapacity),
        tracker{} {
  }

  V1CallBase(V1CallBase const &) = delete;
  V1CallBase(V1CallBase &&) = delete;
  V1CallBase &operator=(V1CallBase const &) & = delete;
  V1CallBase &operator=(V1CallBase &&) & = delete;
  ~V1CallBase() = default;

public:
  /// @brief Consume parameters into the preserved call frame or queue register copies
  Stack::iterator iterateParamsBase(Stack::iterator const paramsBase, bool const isImported);
  /// @brief Iterate through function results
  void iterateResults();

  /// @brief Consume pending register copies before restoring the call frame.
  /// @param protectedRegs Registers that must stay live through cycle resolution.
  void resolveRegisterCopies(RegMask const protectedRegs) VB_THROW;

private:
  /// @brief GPR capacity for the merged register parallel-move resolver.
  static constexpr uint32_t gprResolverSize{
      static_cast<uint32_t>(std::max(NativeABI::gpParams.size(), static_cast<size_t>(WasmABI::regsForParams) + 1U))}; // +1 for the call indirect reg
  /// @brief FPR capacity for the merged register parallel-move resolver.
  static constexpr uint32_t fprResolverSize{static_cast<uint32_t>(std::max(NativeABI::fpParams.size(), static_cast<size_t>(WasmABI::regsForParams)))};
  /// @brief Total capacity for both GPR and FPR moves.
  static constexpr uint32_t resolverCapacity{gprResolverSize + fprResolverSize};

protected:
  /// @brief Merged register parallel-move resolver for both GPR and FPR parameters.
  ParallelMoveResolver copyResolver;
  RegStackTracker tracker; ///< Register stack tracker
};

/// @brief Import call V1 handler for AArch64
// coverity[autosar_cpp14_m3_4_1_violation]
class ImportCallV1 final : public V1CallBase {
public:
  using V1CallBase::V1CallBase;
  /// @brief Constructor for ImportCallV1
  /// @param backend Reference to the AArch64 backend
  /// @param sigIndex Function signature index
  ImportCallV1(AArch64_Backend &backend, uint32_t const sigIndex) VB_THROW
      : V1CallBase(backend, sigIndex, backend.getStackParamWidth(sigIndex, true)) {
  }

  /// @brief Iterate through imported function parameters
  inline Stack::iterator iterateParams(Stack::iterator const paramsBase) {
    return V1CallBase::iterateParamsBase(paramsBase, true);
  }
  /// @brief Load context after resolving parameter register copies and restoring the call frame
  void prepareCtx();
};

/// @brief Internal call handler for AArch64
// coverity[autosar_cpp14_m3_4_1_violation]
class InternalCall final : public V1CallBase {
public:
  using V1CallBase::V1CallBase;
  /// @brief Constructor for InternalCall
  /// @param backend Reference to the AArch64 backend
  /// @param sigIndex Function signature index
  InternalCall(AArch64_Backend &backend, uint32_t const sigIndex) VB_THROW
      : V1CallBase(backend, sigIndex, backend.getStackParamWidth(sigIndex, false)) {
  }

  /// @brief Handle indirect call register
  void handleIndirectCallReg(Stack::iterator const indirectCallIndex) VB_NOEXCEPT;

  /// @brief Iterate through internal function parameters
  inline Stack::iterator iterateParams(Stack::iterator const paramsBase) {
    return V1CallBase::iterateParamsBase(paramsBase, false);
  }
};

} // namespace aarch64
} // namespace vb

#endif
#endif
