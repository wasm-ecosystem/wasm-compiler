///
/// @file OSMemoryPageSize.hpp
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
#ifndef OS_MEMORY_PAGE_SIZE_HPP
#define OS_MEMORY_PAGE_SIZE_HPP

#include <cstdint>

#include "src/config.hpp"
#if !LINEAR_MEMORY_BOUNDS_CHECKS
#include "src/utils/MemUtils.hpp"
#endif

namespace vb {
namespace MemUtils {

/// @brief Return the OS page size for binary modules, or zero for active protection.
inline uint32_t getModuleOSMemoryPageSize() VB_NOEXCEPT {
#if LINEAR_MEMORY_BOUNDS_CHECKS
  return 0U;
#else
  return static_cast<uint32_t>(getOSMemoryPageSize());
#endif
}

} // namespace MemUtils
} // namespace vb

#endif
