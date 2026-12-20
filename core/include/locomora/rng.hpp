// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <cstdint>

namespace locomora {

/// Deterministic pseudo-random number generator (PCG32, XSH-RR variant).
///
/// Why not <random>? The C++ standard fixes the engines but leaves the
/// distributions (std::normal_distribution, ...) implementation-defined, so
/// the same seed gives different numbers on libstdc++, libc++ and MSVC.
/// Locomora datasets must be regenerable from (config, seed), so the stream
/// itself is defined here.
///
/// Guarantees:
///  - next_u32(), below() and uniform() give bit-identical results on every
///    platform and compiler.
///  - normal() uses std::log/std::cos, so its last bits may differ between C
///    libraries. Do not rely on bit-exact normal() across platforms.
class Rng {
 public:
  /// `stream` selects one of 2^63 independent sequences for the same seed.
  explicit Rng(std::uint64_t seed, std::uint64_t stream = 0) noexcept;

  /// Next 32 uniformly distributed bits.
  std::uint32_t next_u32() noexcept;

  /// Uniform integer in [0, bound), without modulo bias. bound == 0 returns 0.
  std::uint32_t below(std::uint32_t bound) noexcept;

  /// Uniform double in [0, 1) with 53 random bits.
  double uniform() noexcept;

  /// Uniform double in [lo, hi).
  double uniform(double lo, double hi) noexcept;

  /// Normal distribution (Box-Muller; one value is produced per call).
  double normal(double mean = 0.0, double stddev = 1.0) noexcept;

  /// Derive an independent generator for sub-task `id` (for example one per
  /// simulated walk). The result depends only on (seed, stream, id), never on
  /// how many numbers this generator has already produced, so parallel
  /// workers get reproducible streams in any scheduling order.
  [[nodiscard]] Rng split(std::uint64_t id) const noexcept;

  [[nodiscard]] std::uint64_t seed() const noexcept { return seed_; }
  [[nodiscard]] std::uint64_t stream() const noexcept { return stream_; }

 private:
  std::uint64_t seed_;
  std::uint64_t stream_;
  std::uint64_t state_ = 0;
  std::uint64_t inc_ = 0;
};

}  // namespace locomora
