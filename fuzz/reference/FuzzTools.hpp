/*
 * Copyright (C) 2026 Bayerische Motoren Werke Aktiengesellschaft (BMW AG)
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef FUZZ_REFERENCE_FUZZTOOLS_HPP
#define FUZZ_REFERENCE_FUZZTOOLS_HPP

#include <cstdint>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

namespace FuzzTools {

class Error : public std::runtime_error {
public:
  using std::runtime_error::runtime_error;
};

struct ReferenceOutput {
  std::string text;
  std::optional<std::string> startTrap;
};

std::vector<uint8_t> generateBinary(std::string const &seed);
ReferenceOutput generateReferenceOutput(std::vector<uint8_t> const &wasm);

} // namespace FuzzTools

#endif
