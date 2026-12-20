// SPDX-License-Identifier: Apache-2.0
#include <array>
#include <cmath>
#include <cstdint>
#include <set>

#include "doctest.h"
#include "locomora/rng.hpp"

using locomora::Rng;

TEST_CASE("PCG32 reproduces the reference sequence") {
  // Values from the reference pcg32 demo: srandom(42, 54).
  Rng rng(42U, 54U);
  constexpr std::array<std::uint32_t, 6> kExpected = {0xa15c02b7U, 0x7b47f409U, 0xba1d3330U,
                                                      0x83d2f293U, 0xbfa4784bU, 0xcbed606eU};
  for (const std::uint32_t expected : kExpected) {
    CHECK(rng.next_u32() == expected);
  }
}

TEST_CASE("same seed gives the same stream, different seeds differ") {
  Rng a(123U);
  Rng b(123U);
  Rng c(124U);
  bool differs = false;
  for (int i = 0; i < 64; ++i) {
    const std::uint32_t va = a.next_u32();
    CHECK(va == b.next_u32());
    differs = differs || (va != c.next_u32());
  }
  CHECK(differs);
}

TEST_CASE("streams of the same seed are different sequences") {
  Rng a(7U, 0U);
  Rng b(7U, 1U);
  bool differs = false;
  for (int i = 0; i < 16; ++i) {
    differs = differs || (a.next_u32() != b.next_u32());
  }
  CHECK(differs);
}

TEST_CASE("uniform() stays in [0, 1) and has plausible moments") {
  Rng rng(1U);
  constexpr int kN = 200000;
  double sum = 0.0;
  double sum_sq = 0.0;
  for (int i = 0; i < kN; ++i) {
    const double u = rng.uniform();
    REQUIRE(u >= 0.0);
    REQUIRE(u < 1.0);
    sum += u;
    sum_sq += u * u;
  }
  const double mean = sum / kN;
  const double var = sum_sq / kN - mean * mean;
  CHECK(mean == doctest::Approx(0.5).epsilon(0.01));
  CHECK(var == doctest::Approx(1.0 / 12.0).epsilon(0.02));
}

TEST_CASE("uniform(lo, hi) respects its bounds") {
  Rng rng(2U);
  for (int i = 0; i < 10000; ++i) {
    const double v = rng.uniform(-3.5, 2.0);
    REQUIRE(v >= -3.5);
    REQUIRE(v < 2.0);
  }
}

TEST_CASE("normal() has the requested mean and standard deviation") {
  Rng rng(3U);
  constexpr int kN = 200000;
  double sum = 0.0;
  double sum_sq = 0.0;
  for (int i = 0; i < kN; ++i) {
    const double v = rng.normal(10.0, 2.0);
    REQUIRE(std::isfinite(v));
    sum += v;
    sum_sq += v * v;
  }
  const double mean = sum / kN;
  const double sd = std::sqrt(sum_sq / kN - mean * mean);
  CHECK(mean == doctest::Approx(10.0).epsilon(0.01));
  CHECK(sd == doctest::Approx(2.0).epsilon(0.02));
}

TEST_CASE("below() is bounded and covers the whole range") {
  Rng rng(4U);
  std::set<std::uint32_t> seen;
  for (int i = 0; i < 5000; ++i) {
    const std::uint32_t v = rng.below(10U);
    REQUIRE(v < 10U);
    seen.insert(v);
  }
  CHECK(seen.size() == 10U);
  CHECK(rng.below(0U) == 0U);
  CHECK(rng.below(1U) == 0U);
}

TEST_CASE("split() is deterministic and independent of consumption") {
  Rng parent(99U, 5U);
  const Rng child_before = parent.split(17U);
  for (int i = 0; i < 1000; ++i) {
    parent.next_u32();
  }
  const Rng child_after = parent.split(17U);

  Rng x = child_before;
  Rng y = child_after;
  for (int i = 0; i < 32; ++i) {
    CHECK(x.next_u32() == y.next_u32());
  }
}

TEST_CASE("split() gives distinct streams for distinct ids") {
  const Rng parent(99U);
  std::set<std::uint32_t> firsts;
  for (std::uint64_t id = 0; id < 256; ++id) {
    Rng child = parent.split(id);
    firsts.insert(child.next_u32());
  }
  // 256 draws from 2^32 values: a collision is astronomically unlikely.
  CHECK(firsts.size() == 256U);
}
