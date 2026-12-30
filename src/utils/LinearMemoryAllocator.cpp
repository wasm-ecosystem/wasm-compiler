///
/// @file LinearMemoryAllocator.cpp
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
#include <atomic>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <utility>

#include "LinearMemoryAllocator.hpp"
#include "MemUtils.hpp"

#if PASSIVE_INTERRUPTION_REQUEST
#include "OSAPIChecker.hpp"
#endif

#include "src/config.hpp"
#include "src/core/common/VbExceptions.hpp"
#include "src/core/common/WasmConstants.hpp"
#include "src/core/common/util.hpp"
#include "src/core/runtime/IMemoryManager.hpp"
#include "src/core/runtime/PassiveMemoryManager.hpp"
#include "src/utils/VirtualMemoryAllocator.hpp"

namespace vb {

// coverity[autosar_cpp14_a12_1_1_violation]
LinearMemoryAllocator::LinearMemoryAllocator() VB_NOEXCEPT : basedataStart_(nullptr),
                                                             pagedBasedataSize_(0U),
                                                             linMemPages_(0U),
                                                             pagedMemoryLimit_(UINT64_MAX),
                                                             maxDesiredRamOnMemoryExtendFailed_(0U) {
}

// coverity[autosar_cpp14_a12_1_1_violation]
LinearMemoryAllocator::LinearMemoryAllocator(LinearMemoryAllocator &&other) VB_NOEXCEPT
    : virtualMemoryAllocator_(std::move(other.virtualMemoryAllocator_)),
      basedataStart_(other.basedataStart_),
      pagedBasedataSize_(other.pagedBasedataSize_),
      linMemPages_(other.linMemPages_),
      // coverity[autosar_cpp14_a8_4_5_violation]
      // coverity[autosar_cpp14_a12_8_4_violation]
      pagedMemoryLimit_(other.pagedMemoryLimit_.load()),
      maxDesiredRamOnMemoryExtendFailed_(other.maxDesiredRamOnMemoryExtendFailed_) {
  other.basedataStart_ = nullptr;
}

// coverity[autosar_cpp14_a6_2_1_violation]
LinearMemoryAllocator &LinearMemoryAllocator::operator=(LinearMemoryAllocator &&other) & VB_NOEXCEPT {
  swap(*this, std::move(other));
  return *this;
}

void LinearMemoryAllocator::init(uint32_t const basedataSize, uint32_t const initialLinMemPages) {
  static_assert(sizeof(size_t) > sizeof(uint32_t), "platform with unsupported size_t");
  assert(initialLinMemPages <= WasmConstants::maxWasmPages && "Too many pages");
  basedataStart_ = nullptr;

  pagedBasedataSize_ = MemUtils::roundUpToOSMemoryPageSize(static_cast<size_t>(basedataSize));
#if PASSIVE_INTERRUPTION_REQUEST
  size_t const interruptionPageSize{MemUtils::getOSMemoryPageSize()};
#else
  constexpr size_t interruptionPageSize{0U};
#endif
  linMemPages_ = initialLinMemPages;

  // Explicitly destruct the allocator and construct a new one in its place with maximum total size the job memory can
  // have plus a 4GB guard region after that This is needed because Wasm memory accesses are the sum of a 32-bit address
  // and a 32-bit offset
  virtualMemoryAllocator_ =
      VirtualMemoryAllocator(interruptionPageSize + pagedBasedataSize_ + WasmConstants::maxLinearMemorySize + offsetGuardRegionSize);

// Commit initial basedata memory
#if !EAGER_ALLOCATION
  size_t const initialCommit{pagedBasedataSize_};
#else
  size_t const initialCommit = pagedBasedataSize_ + (static_cast<size_t>(initialLinMemPages) * WasmConstants::wasmPageSize);
#endif
  // coverity[autosar_cpp14_a15_0_2_violation]
  if (!commit(initialCommit)) {
    virtualMemoryAllocator_ = VirtualMemoryAllocator{};
    basedataStart_ = nullptr;
    // coverity[autosar_cpp14_a15_0_2_violation]
    throw RuntimeError(ErrorCode::Could_not_extend_linear_memory);
  }

  uint8_t *const virtualMemoryStart{pCast<uint8_t *>(virtualMemoryAllocator_.data())};
  assert(pToNum(pAddI(virtualMemoryStart, pagedBasedataSize_)) % 8 == 0 && "Linear memory must be 8B aligned");

#if PASSIVE_INTERRUPTION_REQUEST
  // Initialize the interruption page read-only in one OS call, outside the allocator's RAM accounting.
  // coverity[autosar_cpp14_a15_0_2_violation]
  MemUtils::commitVirtualMemory(virtualMemoryStart, interruptionPageSize, MemUtils::CommitPermission::ReadOnly);
#endif
  basedataStart_ = pAddI(virtualMemoryStart, interruptionPageSize);
  assert(pToNum(basedataStart_) % 8 == 0 && "Module memory must be 8B aligned");
}

uint8_t *LinearMemoryAllocator::getBasedataStart() const VB_NOEXCEPT {
  return basedataStart_;
}

#if PASSIVE_INTERRUPTION_REQUEST
/// @brief Get the interruption page preceding basedata, or nullptr before initialization
static uint8_t *getInterruptionPage(PassiveMemoryManager const &manager) VB_NOEXCEPT {
  uint8_t *const basedataStart{manager.getBasedataStart()};
  return (basedataStart != nullptr) ? pSubI(basedataStart, MemUtils::getOSMemoryPageSize()) : nullptr;
}

void PassiveMemoryManager::setInterruptionRequested() const {
  uint8_t *const page{getInterruptionPage(*this)};
  if (page == nullptr) {
    throw RuntimeError(ErrorCode::Memory_allocation_failed);
  }
  checkSysCallReturn("Could not change interruption page permissions", MemUtils::setPermissionNone(page, MemUtils::getOSMemoryPageSize()));
}
void PassiveMemoryManager::resetInterruptionRequest() const {
  uint8_t *const page{getInterruptionPage(*this)};
  if (page == nullptr) {
    throw RuntimeError(ErrorCode::Memory_allocation_failed);
  }
  checkSysCallReturn("Could not restore interruption page permissions", MemUtils::setPermissionR(page, MemUtils::getOSMemoryPageSize()));
}

bool PassiveMemoryManager::isInterruptionPage(void const *const address) const VB_NOEXCEPT {
  uintptr_t const page{pToNum(getInterruptionPage(*this))};
  uintptr_t const fault{pToNum(address)};
  return ((page != 0U) && (fault >= page)) && ((fault - page) < MemUtils::getOSMemoryPageSize());
}
#endif

bool LinearMemoryAllocator::extend(uint32_t const newTotalLinMemPages) VB_NOEXCEPT {
  linMemPages_ = newTotalLinMemPages;

#if EAGER_ALLOCATION
  if (virtualMemoryAllocator_.data() != nullptr) {
    try {
      size_t const newRuntimeMemorySize{pagedBasedataSize_ + (static_cast<size_t>(newTotalLinMemPages) * WasmConstants::wasmPageSize)};
      return commit(newRuntimeMemorySize);
    } catch (vb::RuntimeError const &e) {
      static_cast<void>(e);
      return false;
    }
    // GCOVR_EXCL_START
    catch (...) {
      UNREACHABLE(return false, "Should catch other exception than vb::RuntimeError");
    }
    // GCOVR_EXCL_STOP
  }
#endif
  return true;
}

bool LinearMemoryAllocator::shrink(uint32_t const minimumLength) VB_NOEXCEPT {
  if (virtualMemoryAllocator_.data() == nullptr) {
    return false;
  }
  size_t const linMemCommitedSize{virtualMemoryAllocator_.getCommitedSize() - pagedBasedataSize_};
  if (linMemCommitedSize < static_cast<size_t>(minimumLength)) {
    // The shrink offset is bigger than commited size, cannot shrink
    return false;
  }
  try {
    size_t const newRuntimeMemorySize{pagedBasedataSize_ + MemUtils::roundDownToOSMemoryPageSize(static_cast<size_t>(minimumLength))};
    return commit(newRuntimeMemorySize);
    // coverity[autosar_cpp14_a15_3_4_violation]
  } catch (...) {
    return false;
  }
}

IMemoryManager::ProbeResult LinearMemoryAllocator::probe(uint32_t const linMemOffset) VB_NOEXCEPT {
  if (virtualMemoryAllocator_.data() == nullptr) {
    return ProbeResult::AllocationFailure;
  }

  size_t const linMemCommitedSize{virtualMemoryAllocator_.getCommitedSize() - pagedBasedataSize_};
  if (linMemOffset < linMemCommitedSize) {
    // Already commited
    return ProbeResult::Ok;
  } else if (static_cast<size_t>(linMemOffset) < (static_cast<size_t>(linMemPages_) * static_cast<size_t>(WasmConstants::wasmPageSize))) {
    // Commit new pages
    try {
      size_t const newRuntimeMemorySize{pagedBasedataSize_ + MemUtils::roundUpToOSMemoryPageSize(static_cast<size_t>(linMemOffset) + 1U)};
      return commit(newRuntimeMemorySize) ? ProbeResult::Ok : ProbeResult::AllocationFailure;
      // coverity[autosar_cpp14_a15_3_4_violation]
    } catch (...) {
      return ProbeResult::AllocationFailure;
    }
  } else {
    return ProbeResult::OutOfBounds;
  }
}

void LinearMemoryAllocator::setMemoryLimit(uint64_t const memoryLimit) {
  // Rounded down so we can guarantee to satisfy the limit
  uint64_t const pagedMemoryLimit{MemUtils::roundDownToOSMemoryPageSize(memoryLimit)};

  if (getMemoryUsage() > pagedMemoryLimit) {
    throw RuntimeError(ErrorCode::Limit_too_low__memory_already_in_use);
  } else {
    pagedMemoryLimit_.store(pagedMemoryLimit);
  }
}

bool LinearMemoryAllocator::commit(size_t const newPagedSize) {
  if (newPagedSize > pagedMemoryLimit_) {
    maxDesiredRamOnMemoryExtendFailed_ = newPagedSize;
    return false;
  }
  static_cast<void>(virtualMemoryAllocator_.resize(newPagedSize));
  return true;
}

uint32_t LinearMemoryAllocator::getLinearMemorySize() const VB_NOEXCEPT {
  uint64_t const linearMemorySize{getMemoryUsage() - pagedBasedataSize_};
  return static_cast<uint32_t>(linearMemorySize);
}

} // namespace vb
