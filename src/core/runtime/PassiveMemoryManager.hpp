///
/// @file PassiveMemoryManager.hpp
/// @copyright Copyright (C) 2026 Bayerische Motoren Werke Aktiengesellschaft (BMW AG)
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

#ifndef PASSIVE_MEMORYMANAGER_HPP
#define PASSIVE_MEMORYMANAGER_HPP

#include "src/core/runtime/IMemoryManager.hpp"

namespace vb {

/// @brief Memory manager with passive interruption page handling
/// @details In passive interruption mode, the interruption page immediately precedes basedata.
class PassiveMemoryManager : public IMemoryManager {
public:
  /// @brief Default destructor
  ~PassiveMemoryManager() override = default;

#if PASSIVE_INTERRUPTION_REQUEST
  /// @brief Revoke interruption page read permission
  /// @throws RuntimeError Interruption page is unavailable or changing its permissions failed
  void setInterruptionRequested() const;

  /// @brief Restore interruption page read permission
  /// @throws RuntimeError Interruption page is unavailable or restoring its permissions failed
  void resetInterruptionRequest() const;

  /// @brief Identify the interruption page without accessing its contents
  /// @param address Address to check
  /// @return true if the address lies in this manager's interruption page
  bool isInterruptionPage(void const *const address) const VB_NOEXCEPT;
#endif

protected:
  /// @brief Default constructor
  PassiveMemoryManager() VB_NOEXCEPT = default;
  /// @brief Copy constructor
  PassiveMemoryManager(PassiveMemoryManager const &) VB_NOEXCEPT = default;
  /// @brief Move constructor
  PassiveMemoryManager(PassiveMemoryManager &&) VB_NOEXCEPT = default;
  /// @brief Copy assignment
  PassiveMemoryManager &operator=(PassiveMemoryManager const &) &VB_NOEXCEPT = default;
  /// @brief Move assignment
  PassiveMemoryManager &operator=(PassiveMemoryManager &&) &VB_NOEXCEPT = default;
};

} // namespace vb

#endif // PASSIVE_MEMORYMANAGER_HPP
