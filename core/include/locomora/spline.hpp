// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <utility>
#include <vector>

namespace locomora {

/// Periodic cubic spline through key points on one period [0, 1).
///
/// The curve is C2 everywhere, including across the wrap from phase 1 back to
/// phase 0, so derivatives (needed for sensor accelerations) have no jumps.
class PeriodicSpline {
 public:
  /// `knots` are (phase, value) pairs. Phases must lie in [0, 1) and be strictly
  /// increasing; at least 3 knots are required. The value at phase 1 equals the
  /// value at the first knot's phase + 1 (periodicity). Throws std::invalid_argument
  /// otherwise.
  explicit PeriodicSpline(const std::vector<std::pair<double, double>>& knots);

  /// Value at `phase` (any real number; wrapped into [0, 1)).
  [[nodiscard]] double value(double phase) const noexcept;

  /// First derivative with respect to phase.
  [[nodiscard]] double derivative(double phase) const noexcept;

  /// Mean of the curve over one period (numerical integration, 4096 samples).
  [[nodiscard]] double mean() const noexcept;

 private:
  std::vector<double> x_;  ///< knot phases
  std::vector<double> y_;  ///< knot values
  std::vector<double> m_;  ///< second derivatives at the knots
};

}  // namespace locomora
