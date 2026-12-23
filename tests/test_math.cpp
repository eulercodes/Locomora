// SPDX-License-Identifier: Apache-2.0
#include <cmath>

#include "doctest.h"
#include "locomora/math.hpp"

using locomora::kPi;
using locomora::Quat;
using locomora::Vec3;

namespace {
void check_vec(Vec3 a, Vec3 b, double tol = 1e-12) {
  CHECK(a.x == doctest::Approx(b.x).epsilon(tol).scale(1.0));
  CHECK(a.y == doctest::Approx(b.y).epsilon(tol).scale(1.0));
  CHECK(a.z == doctest::Approx(b.z).epsilon(tol).scale(1.0));
}
}  // namespace

TEST_CASE("axis rotations follow the right-hand rule") {
  // +90 degrees about z takes x to y.
  check_vec(locomora::rotate(locomora::rot_z(0.5 * kPi), {1, 0, 0}), {0, 1, 0});
  // +90 degrees about y takes z to x (and x to -z).
  check_vec(locomora::rotate(locomora::rot_y(0.5 * kPi), {0, 0, 1}), {1, 0, 0});
  check_vec(locomora::rotate(locomora::rot_y(0.5 * kPi), {1, 0, 0}), {0, 0, -1});
  // +90 degrees about x takes y to z.
  check_vec(locomora::rotate(locomora::rot_x(0.5 * kPi), {0, 1, 0}), {0, 0, 1});
}

TEST_CASE("quaternion product applies the right factor first") {
  const Quat a = locomora::rot_z(0.5 * kPi);
  const Quat b = locomora::rot_x(0.5 * kPi);
  const Vec3 v{0, 1, 0};
  // b first: y -> z, then a (about z) leaves z unchanged.
  check_vec(locomora::rotate(a * b, v), {0, 0, 1});
  // a first: y -> -x, then b (about x) leaves x unchanged.
  check_vec(locomora::rotate(b * a, v), {-1, 0, 0});
}

TEST_CASE("rotate_inverse undoes rotate") {
  const Quat q = locomora::normalized(locomora::from_ypr(0.3, -0.7, 1.1));
  const Vec3 v{0.4, -1.2, 2.5};
  check_vec(locomora::rotate_inverse(q, locomora::rotate(q, v)), v);
}

TEST_CASE("rotation preserves length and conjugate is the inverse") {
  const Quat q = locomora::normalized(locomora::from_ypr(1.0, 0.2, -0.4));
  const Vec3 v{3, 4, 12};
  CHECK(locomora::norm(locomora::rotate(q, v)) == doctest::Approx(13.0));
  const Quat id = q * locomora::conjugate(q);
  CHECK(id.w == doctest::Approx(1.0));
  CHECK(id.x == doctest::Approx(0.0).epsilon(1e-12).scale(1.0));
}

TEST_CASE("from_ypr composes yaw, pitch, roll in that order") {
  // Pure yaw of 90 degrees turns the body x axis to world y.
  check_vec(locomora::rotate(locomora::from_ypr(0.5 * kPi, 0, 0), {1, 0, 0}), {0, 1, 0});
  // Pitch is applied in the yawed frame.
  const Quat q = locomora::from_ypr(0.5 * kPi, 0.5 * kPi, 0);
  check_vec(locomora::rotate(q, {0, 0, 1}),
            locomora::rotate(locomora::rot_z(0.5 * kPi), {1, 0, 0}));
}

TEST_CASE("cross and dot products") {
  check_vec(locomora::cross({1, 0, 0}, {0, 1, 0}), {0, 0, 1});
  CHECK(locomora::dot({1, 2, 3}, {4, -5, 6}) == doctest::Approx(12.0));
}
