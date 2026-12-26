// SPDX-License-Identifier: Apache-2.0
#include <cstddef>

#include "doctest.h"
#include "locomora/skeleton.hpp"

using namespace locomora;

TEST_CASE("segment names round-trip") {
  for (std::size_t i = 0; i < kNumSegments; ++i) {
    const auto s = static_cast<Segment>(i);
    Segment back{};
    REQUIRE(segment_from_name(segment_name(s), back));
    CHECK(back == s);
  }
  Segment dummy{};
  CHECK_FALSE(segment_from_name("elbow", dummy));
}

TEST_CASE("body dimensions follow the proportions table") {
  const BodyDimensions b = make_body(1.80);
  const Proportions p;
  CHECK(b.thigh_right == doctest::Approx((p.hip_height - p.knee_height) * 1.80));
  CHECK(b.shank_right == doctest::Approx((p.knee_height - p.ankle_height) * 1.80));
  // The legs together put the hip joints at hip_height.
  CHECK(b.leg_length(Side::Right) == doctest::Approx(p.hip_height * 1.80));
  CHECK(b.leg_length(Side::Left) == doctest::Approx(b.leg_length(Side::Right)));
  CHECK(b.heel_behind_ankle + b.toe_ahead_of_ankle == doctest::Approx(b.foot_length));
}

TEST_CASE("left leg scale changes only the left thigh and shank") {
  const BodyDimensions sym = make_body(1.75);
  const BodyDimensions b = make_body(1.75, 1.02);
  CHECK(b.thigh_left == doctest::Approx(1.02 * sym.thigh_left));
  CHECK(b.shank_left == doctest::Approx(1.02 * sym.shank_left));
  CHECK(b.thigh_right == doctest::Approx(sym.thigh_right));
  CHECK(b.ankle_height == doctest::Approx(sym.ankle_height));
}
