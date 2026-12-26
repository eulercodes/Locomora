// SPDX-License-Identifier: Apache-2.0
#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <utility>
#include <vector>

#include "doctest.h"
#include "locomora/math.hpp"
#include "locomora/spline.hpp"

using locomora::PeriodicSpline;

namespace {
std::vector<std::pair<double, double>> sine_knots(int n) {
  std::vector<std::pair<double, double>> k;
  for (int i = 0; i < n; ++i) {
    const double p = static_cast<double>(i) / n;
    k.emplace_back(p, std::sin(2.0 * locomora::kPi * p));
  }
  return k;
}
}  // namespace

TEST_CASE("spline passes through its knots") {
  const std::vector<std::pair<double, double>> knots = {
      {0.0, 1.0}, {0.2, -2.0}, {0.45, 3.5}, {0.7, 0.0}, {0.9, -1.0}};
  const PeriodicSpline s(knots);
  for (const auto& [p, v] : knots) {
    CHECK(s.value(p) == doctest::Approx(v).epsilon(1e-12));
  }
}

TEST_CASE("spline is periodic and smooth across the wrap") {
  const PeriodicSpline s({{0.1, 2.0}, {0.4, -1.0}, {0.6, 0.5}, {0.8, 3.0}});
  CHECK(s.value(0.3) == doctest::Approx(s.value(1.3)));
  CHECK(s.value(0.3) == doctest::Approx(s.value(-0.7)));
  const double eps = 1e-6;
  // value and first derivative are continuous at the phase 0 == 1 seam
  CHECK(s.value(1.0 - eps) == doctest::Approx(s.value(1.0 + eps)).epsilon(1e-5));
  CHECK(s.derivative(1.0 - eps) == doctest::Approx(s.derivative(1.0 + eps)).epsilon(1e-4));
  // second derivative continuous too (numerically)
  const double d2_left = (s.derivative(1.0 - eps) - s.derivative(1.0 - 2 * eps)) / eps;
  const double d2_right = (s.derivative(1.0 + 2 * eps) - s.derivative(1.0 + eps)) / eps;
  CHECK(d2_left == doctest::Approx(d2_right).epsilon(1e-3));
}

TEST_CASE("spline reproduces a smooth periodic function between the knots") {
  const PeriodicSpline s(sine_knots(16));
  double max_err = 0.0;
  double max_derr = 0.0;
  for (int i = 0; i < 1000; ++i) {
    const double p = static_cast<double>(i) / 1000.0;
    max_err = std::max(max_err, std::abs(s.value(p) - std::sin(2.0 * locomora::kPi * p)));
    max_derr = std::max(
        max_derr,
        std::abs(s.derivative(p) - 2.0 * locomora::kPi * std::cos(2.0 * locomora::kPi * p)));
  }
  CHECK(max_err < 2e-3);
  CHECK(max_derr < 5e-2);
}

TEST_CASE("derivative matches a finite difference") {
  const PeriodicSpline s({{0.0, 0.0}, {0.25, 1.0}, {0.5, 0.0}, {0.75, -2.0}});
  for (double p : {0.05, 0.3, 0.6, 0.95}) {
    const double h = 1e-6;
    const double fd = (s.value(p + h) - s.value(p - h)) / (2 * h);
    CHECK(s.derivative(p) == doctest::Approx(fd).epsilon(1e-6));
  }
}

TEST_CASE("mean of a sine spline is about zero") {
  CHECK(PeriodicSpline(sine_knots(12)).mean() == doctest::Approx(0.0).epsilon(1e-6).scale(1.0));
}

TEST_CASE("spline rejects invalid knots") {
  CHECK_THROWS_AS(PeriodicSpline({{0.0, 1.0}, {0.5, 2.0}}), std::invalid_argument);
  CHECK_THROWS_AS(PeriodicSpline({{0.0, 1.0}, {0.5, 2.0}, {0.5, 3.0}}), std::invalid_argument);
  CHECK_THROWS_AS(PeriodicSpline({{0.0, 1.0}, {0.5, 2.0}, {1.0, 3.0}}), std::invalid_argument);
  CHECK_THROWS_AS(PeriodicSpline({{0.6, 1.0}, {0.5, 2.0}, {0.7, 3.0}}), std::invalid_argument);
}
