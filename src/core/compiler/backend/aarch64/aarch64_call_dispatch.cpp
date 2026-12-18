///
/// @file aarch64_call_dispatch.cpp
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
// coverity[autosar_cpp14_a16_2_2_violation]
#include "src/config.hpp"
#ifdef JIT_TARGET_AARCH64

#include <array>
#include <cassert>
#include <cstdint>

#include "src/config.hpp"
#include "src/core/common/FunctionRef.hpp"
#include "src/core/common/Span.hpp"
#include "src/core/common/basedataoffsets.hpp"
#include "src/core/common/util.hpp"
#include "src/core/compiler/Compiler.hpp"
#include "src/core/compiler/backend/PlatformAdapter.hpp"
#include "src/core/compiler/backend/aarch64/aarch64_assembler.hpp"
#include "src/core/compiler/backend/aarch64/aarch64_backend.hpp"
#include "src/core/compiler/backend/aarch64/aarch64_call_dispatch.hpp"
#include "src/core/compiler/backend/aarch64/aarch64_cc.hpp"
#include "src/core/compiler/backend/aarch64/aarch64_encoding.hpp"
#include "src/core/compiler/backend/aarch64/aarch64_instruction.hpp"
#include "src/core/compiler/common/Common.hpp"
#include "src/core/compiler/common/ListIterator.hpp"
#include "src/core/compiler/common/MachineType.hpp"
#include "src/core/compiler/common/ModuleInfo.hpp"
#include "src/core/compiler/common/ParallelMoveResolver.hpp"
#include "src/core/compiler/common/RegMask.hpp"
#include "src/core/compiler/common/SafeInt.hpp"
#include "src/core/compiler/common/Stack.hpp"
#include "src/core/compiler/common/StackElement.hpp"
#include "src/core/compiler/common/StackType.hpp"
#include "src/core/compiler/common/VariableStorage.hpp"

namespace vb {
namespace aarch64 {
namespace BD = Basedata; ///< shortcut of Basedata

void CallBase::prepareStackFrame() {
  // RSP <------------ Stack growth direction (downwards)                                <---- lastMaximumOffset
  // | Stack Params  | Stack Return Values | LR | Stacktrace Record + Debug Info | JobMemoryPtrPtr | Padding |

  uint32_t const stacktraceWidth{
      (backend_.compiler_.isStacktraceEnabled() || backend_.compiler_.getDebugMode()) ? AArch64_Backend::Widths::stacktraceRecord : 0U};
  uint32_t const debugInfoWidth{backend_.compiler_.getDebugMode() ? AArch64_Backend::Widths::debugInfo : 0U};

  of_lr_ = 0U + stackParamWidth_ + stackReturnWidth_;
  of_stacktraceRecordAndDebugInfo_ = of_lr_ + 8U;
  of_jobMemoryPtrPtr_ = of_stacktraceRecordAndDebugInfo_ + stacktraceWidth + debugInfoWidth;
  uint32_t const of_post{of_jobMemoryPtrPtr_ + AArch64_Backend::Widths::jobMemoryPtrPtr};

  // Reduce stack usage to minimum required and align stack before call
  uint32_t const lastMaximumOffset{backend_.common_.getCurrentMaximumUsedStackFramePosition()};
  uint32_t const newAlignedStackFrameSize{backend_.as_.alignStackFrameSize(lastMaximumOffset + of_post)};
  backend_.updateStackFrameSizeHelper(newAlignedStackFrameSize);
}

void DirectV2Import::iterateParams(Stack::iterator const paramsBase) {
  Stack::iterator currentParam{paramsBase};
  StackSlotCursor argSlotCursor{};
  backend_.moduleInfo_.iterateParamsForSignature(
      sigIndex_, FunctionRef<void(MachineType)>([this, &argSlotCursor, &currentParam](MachineType const paramType) {
        VariableStorage targetStorage{};
        VariableStorage const sourceStorage{backend_.moduleInfo_.getStorage(*currentParam)};
        uint32_t const offsetFromSP{argSlotCursor.next()};
        targetStorage = VariableStorage::stackMemory(paramType, backend_.moduleInfo_.fnc.getPreservedStackSize() - offsetFromSP);
        // (reg|stack)->stack
        backend_.emitMoveImpl(targetStorage, sourceStorage, false);
        backend_.common_.removeReference(currentParam);
        currentParam = backend_.stack_.erase(currentParam);
      }));
}

void DirectV2Import::preparePointersAndCtx() {
  RegStackTracker tracker{};
  REG const regForParamsPtr{backend_.getREGForArg(MachineType::I64, true, tracker)};
  assert(regForParamsPtr != REG::NONE && "Should have three regs for params, rets and ctx");
  backend_.as_.movSPToReg(regForParamsPtr);

  REG const regForRetsPtr{backend_.getREGForArg(MachineType::I64, true, tracker)};
  assert(regForParamsPtr != REG::NONE && "Should have three regs for params, rets and ctx");
  uint32_t const offsetInRets{0U + stackParamWidth_};
  backend_.as_.INSTR(ADD_xD_xN_imm12zxols12).setD(regForRetsPtr).setN(REG::SP).setImm12zx(SafeUInt<12U>::fromUnsafe(offsetInRets))();

  REG const regForCtx{backend_.getREGForArg(MachineType::I64, true, tracker)};
  assert(regForCtx != REG::NONE && "Should have three regs for params, rets and ctx");
  backend_.as_.INSTR(LDUR_xT_deref_xN_unscSImm9_t)
      .setT(regForCtx)
      .setN(WasmABI::REGS::linMem)
      .setUnscSImm9(SafeInt<9U>::fromConst<-BD::FromEnd::customCtxOffset>())();
}

void DirectV2Import::iterateResults() {
  if (numReturnValues_ > 0U) {
    StackSlotCursor retSlotCursor{stackParamWidth_};
    backend_.moduleInfo_.iterateResultsForSignature(
        sigIndex_, FunctionRef<void(MachineType)>([this, &retSlotCursor](MachineType const machineType) {
          uint32_t const offsetFromSP{retSlotCursor.next()};
          StackElement const returnValueElement{
              StackElement::tempResult(machineType, VariableStorage::stackMemory(machineType, backend_.moduleInfo_.fnc.stackFrameSize - offsetFromSP),
                                       backend_.moduleInfo_.getStackMemoryReferencePosition())};
          backend_.common_.pushAndUpdateReference(returnValueElement);
        }));
  }
}

Stack::iterator V1CallBase::iterateParamsBase(Stack::iterator const paramsBase, bool const isImported) {
  Stack::iterator currentParam{paramsBase};
  backend_.moduleInfo_.iterateParamsForSignature(
      sigIndex_, FunctionRef<void(MachineType)>([this, isImported, &currentParam](MachineType const paramType) {
        VariableStorage targetStorage{};
        REG const targetReg{backend_.getREGForArg(paramType, isImported, tracker)};
        VariableStorage const sourceStorage{backend_.moduleInfo_.getStorage(*currentParam)};

        if (targetReg != REG::NONE) {
          bool const sameReg{(sourceStorage.type == StorageType::REGISTER) && (sourceStorage.location.reg == targetReg)};
          if (!sameReg) {
            targetStorage = VariableStorage::reg(paramType, targetReg);
            copyResolver.push(targetStorage, sourceStorage);
          }
        } else {
          uint32_t const offsetFromSP{backend_.offsetInStackArgs(isImported, stackParamWidth_, tracker, paramType)};
          targetStorage = VariableStorage::stackMemory(paramType, backend_.moduleInfo_.fnc.getPreservedStackSize() - offsetFromSP);
          // (reg|stack)->stack
          backend_.emitMoveImpl(targetStorage, sourceStorage, false);
        }

        backend_.common_.removeReference(currentParam);
        currentParam = backend_.stack_.erase(currentParam);
      }));

  return currentParam;
}

void V1CallBase::iterateResults() {
  if (numReturnValues_ > 0U) {
    RegStackTracker returnValueTracker{};
    backend_.moduleInfo_.iterateResultsForSignature(
        // coverity[autosar_cpp14_a5_1_9_violation]
        sigIndex_, FunctionRef<void(MachineType)>([this, &returnValueTracker](MachineType const machineType) {
          StackElement returnValueElement{};
          REG const targetReg{backend_.getREGForReturnValue(machineType, returnValueTracker)};
          if (targetReg != REG::NONE) {
            returnValueElement = StackElement::scratchReg(targetReg, MachineTypeUtil::toStackTypeFlag(machineType));
          } else {
            uint32_t const offsetFromSP{0U + stackParamWidth_ + AArch64_Backend::offsetInStackReturnValues(returnValueTracker, machineType)};
            returnValueElement = StackElement::tempResult(
                machineType, VariableStorage::stackMemory(machineType, backend_.moduleInfo_.fnc.stackFrameSize - offsetFromSP),
                backend_.moduleInfo_.getStackMemoryReferencePosition());
          }
          backend_.common_.pushAndUpdateReference(returnValueElement);
        }));
  }
}

void CallBase::emitFncCallWrapper(uint32_t const fncIndex, FunctionRef<void()> const &emitFunctionCallLambda) {
  backend_.tryPushStacktraceAndDebugEntry(fncIndex, SafeUInt<12U>::fromUnsafe(of_stacktraceRecordAndDebugInfo_), 8U,
                                          backend_.moduleInfo_.bytecodePosOfLastParsedInstruction, callScrRegs[0], callScrRegs[1], callScrRegs[2]);
  emitFunctionCallLambda();
  backend_.tryPopStacktraceAndDebugEntry(of_stacktraceRecordAndDebugInfo_, callScrRegs[0]);
}

void ImportCallV1::prepareCtx() {
  REG const targetReg{backend_.getREGForArg(MachineType::I64, true, tracker)};
  REG const ctxReg{(targetReg != REG::NONE) ? targetReg : callScrRegs[0]};
  backend_.as_.INSTR(LDUR_xT_deref_xN_unscSImm9_t)
      .setT(ctxReg)
      .setN(WasmABI::REGS::linMem)
      .setUnscSImm9(SafeInt<9U>::fromConst<-BD::FromEnd::customCtxOffset>())();
  if (targetReg == REG::NONE) {
    uint32_t const offsetFromSP{backend_.offsetInStackArgs(true, stackParamWidth_, tracker, MachineType::I64)};
    VariableStorage const targetStorage{VariableStorage::stackMemory(MachineType::I64, backend_.moduleInfo_.fnc.stackFrameSize - offsetFromSP)};
    backend_.emitMoveIntImpl(targetStorage, VariableStorage::reg(MachineType::I64, ctxReg), false, false);
  }
}
// coverity[autosar_cpp14_a8_4_7_violation]
void InternalCall::handleIndirectCallReg(Stack::iterator const indirectCallIndex) VB_NOEXCEPT {
  // Set up the indirect call index in WasmABI::REGS::indirectCallReg
  constexpr VariableStorage indexTargetStorage{VariableStorage::reg(MachineType::I32, WasmABI::REGS::indirectCallReg)};
  VariableStorage const sourceStorage{backend_.moduleInfo_.getStorage(*indirectCallIndex)};

  if (!sourceStorage.inSameLocation(indexTargetStorage)) {
    copyResolver.push(indexTargetStorage, sourceStorage);
  }

  backend_.common_.removeReference(indirectCallIndex);
  static_cast<void>(backend_.stack_.erase(indirectCallIndex));
}

void V1CallBase::resolveRegisterCopies(RegMask const protectedRegs) VB_THROW {
  copyResolver.resolveLinear(
      // coverity[autosar_cpp14_a5_1_4_violation]
      // coverity[autosar_cpp14_a5_1_9_violation]
      ParallelMoveEmitter{[this](VariableStorage const &targetStorage, VariableStorage const &sourceStorage) VB_THROW {
        backend_.emitMoveImpl(targetStorage, sourceStorage, false);
      }});

  if (copyResolver.getRecordsCount() != 0U) {
    copyResolver.resolveCycle(
        // coverity[autosar_cpp14_a5_1_4_violation]
        // coverity[autosar_cpp14_a5_1_9_violation]
        ParallelMoveEmitter{[this](VariableStorage const &targetStorage, VariableStorage const &sourceStorage) VB_THROW {
          backend_.emitMoveImpl(targetStorage, sourceStorage, false);
        }},
        ParallelMoveTempProvider{[this, protectedRegs](VariableStorage const &sourceStorage) VB_THROW -> VariableStorage {
          return TBackend::selectDefaultParallelMoveTemp(copyResolver, sourceStorage.machineType, protectedRegs);
        }});
  }
}

} // namespace aarch64
} // namespace vb

#endif
