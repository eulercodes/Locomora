// SPDX-License-Identifier: Apache-2.0
#include "locomora/spline.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <stdexcept>
#include <utility>
#include <vector>

namespace locomora {
namespace {

// Solves the dense n x n system A x = b with partial pivoting (n is tiny here).
std::vector<double> solve_dense(std::vector<std::vector<double>> a, std::vector<double> b) {
  const std::size_t n = b.size();
  for (std::size_t col = 0; col < n; ++col) {
    std::size_t pivot = col;
    for (std::size_t r = col + 1; r < n; ++r) {
      if (std::abs(a[r][col]) > std::abs(a[pivot][col])) {
        pivot = r;
      }
    }
    if (std::abs(a[pivot][col]) < 1e-14) {
      throw std::invalid_argument("PeriodicSpline: singular system");
    }
    std::swap(a[col], a[pivot]);
    std::swap(b[col], b[pivot]);
    for (std::size_t r = col + 1; r < n; ++r) {
      const double f = a[r][col] / a[col][col];
      for (std::size_t c = col; c < n; ++c) {
        a[r][c] -= f * a[col][c];
      }
      b[r] -= f * b[col];
    }
  }
  std::vector<double> x(n);
  for (std::size_t i = n; i-- > 0;) {
    double s = b[i];
    for (std::size_t c = i + 1; c < n; ++c) {
      s -= a[i][c] * x[c];
    }
    x[i] = s / a[i][i];
  }
  return x;
}

}  // namespace

PeriodicSpline::PeriodicSpline(const std::vector<std::pair<double, double>>& knots) {
  const std::size_t n = knots.size();
  if (n < 3) {
    throw std::invalid_argument("PeriodicSpline: need at least 3 knots");
  }
  for (std::size_t i = 0; i < n; ++i) {
    const double p = knots[i].first;
    if (!(p >= 0.0 && p < 1.0)) {
      throw std::invalid_argument("PeriodicSpline: knot phases must be in [0, 1)");
    }
    if (i > 0 && !(p > knots[i - 1].first)) {
      throw std::invalid_argument("PeriodicSpline: knot phases must be strictly increasing");
    }
    x_.push_back(p);
    y_.push_back(knots[i].second);
  }

  // Interval i runs from knot i to knot i+1 (the last one wraps to knot 0 + 1).
  std::vector<double> h(n);
  for (std::size_t i = 0; i < n; ++i) {
    const double next = (i + 1 < n) ? x_[i + 1] : x_[0] + 1.0;
    h[i] = next - x_[i];
  }

  // Cyclic system for the second derivatives M_i:
  //   h[i-1]/6 M[i-1] + (h[i-1]+h[i])/3 M[i] + h[i]/6 M[i+1] = d[i]
  std::vector<std::vector<double>> a(n, std::vector<double>(n, 0.0));
  std::vector<double> rhs(n);
  for (std::size_t i = 0; i < n; ++i) {
    const std::size_t prev = (i + n - 1) % n;
    const std::size_t next = (i + 1) % n;
    a[i][prev] += h[prev] / 6.0;
    a[i][i] += (h[prev] + h[i]) / 3.0;
    a[i][next] += h[i] / 6.0;
    rhs[i] = (y_[next] - y_[i]) / h[i] - (y_[i] - y_[prev]) / h[prev];
  }
  m_ = solve_dense(std::move(a), std::move(rhs));
}

namespace {

struct Segment {
  std::size_t i;  ///< left knot index
  std::size_t j;  ///< right knot index (wrapped)
  double x0;      ///< left knot phase
  double h;       ///< interval width
  double t;       ///< offset of the query inside the interval, in [0, h)
};

}  // namespace

static Segment locate(const std::vector<double>& x, double phase) noexcept {
  const std::size_t n = x.size();
  double p = phase - std::floor(phase);  // [0, 1)
  // Before the first knot we are inside the wrap-around interval (last knot -> first knot + 1).
  std::size_t i;
  if (p < x[0]) {
    p += 1.0;
    i = n - 1;
  } else {
    const auto it = std::upper_bound(x.begin(), x.end(), p);
    i = static_cast<std::size_t>(it - x.begin()) - 1U;
  }
  const double next = (i + 1 < n) ? x[i + 1] : x[0] + 1.0;
  return {i, (i + 1) % n, x[i], next - x[i], p - x[i]};
}

double PeriodicSpline::value(double phase) const noexcept {
  const Segment s = locate(x_, phase);
  const double a = (s.h - s.t) / s.h;
  const double b = s.t / s.h;
  return a * y_[s.i] + b * y_[s.j] +
         ((a * a * a - a) * m_[s.i] + (b * b * b - b) * m_[s.j]) * (s.h * s.h) / 6.0;
}

double PeriodicSpline::derivative(double phase) const noexcept {
  const Segment s = locate(x_, phase);
  const double a = (s.h - s.t) / s.h;
  const double b = s.t / s.h;
  return (y_[s.j] - y_[s.i]) / s.h - (3.0 * a * a - 1.0) / 6.0 * s.h * m_[s.i] +
         (3.0 * b * b - 1.0) / 6.0 * s.h * m_[s.j];
}

double PeriodicSpline::mean() const noexcept {
  constexpr int kSamples = 4096;
  double sum = 0.0;
  for (int k = 0; k < kSamples; ++k) {
    sum += value((static_cast<double>(k) + 0.5) / kSamples);
  }
  return sum / kSamples;
}

}  // namespace locomora
