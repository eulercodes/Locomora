// SPDX-License-Identifier: Apache-2.0
#include <string>

#include "doctest.h"
#include "locomora/version.hpp"

TEST_CASE("version string matches the numeric components") {
  const std::string expected = std::to_string(locomora::kVersionMajor) + "." +
                               std::to_string(locomora::kVersionMinor) + "." +
                               std::to_string(locomora::kVersionPatch);
  CHECK(std::string(locomora::kVersion) == expected);
}
