// SPDX-License-Identifier: Apache-2.0
#include "locomora/rng.hpp"

#include <cmath>
#include <cstdint>

namespace locomora {
namespace {

constexpr std::uint64_t kMultiplier = 6364136223846793005ULL;

// SplitMix64 finalizer: a well-tested 64-bit bit mixer, used to derive child
// seeds in split().
constexpr std::uint64_t mix64(std::uint64_t x) noexcept {
  x += 0x9E3779B97F4A7C15ULL;
  x = (x ^ (x >> 30U)) * 0xBF58476D1CE4E5B9ULL;
  x = (x ^ (x >> 27U)) * 0x94D049BB133111EBULL;
  return x ^ (x >> 31U);
}

}  // namespace

Rng::Rng(std::uint64_t seed, std::uint64_t stream) noexcept : seed_(seed), stream_(stream) {
  // Reference PCG32 seeding procedure (pcg32_srandom_r).
  inc_ = (stream << 1U) | 1U;
  next_u32();
  state_ += seed;
  next_u32();
}

std::uint32_t Rng::next_u32() noexcept {
  const std::uint64_t old = state_;
  state_ = old * kMultiplier + inc_;
  const auto xorshifted = static_cast<std::uint32_t>(((old >> 18U) ^ old) >> 27U);
  const auto rot = static_cast<std::uint32_t>(old >> 59U);
  return (xorshifted >> rot) | (xorshifted << ((~rot + 1U) & 31U));
}

std::uint32_t Rng::below(std::uint32_t bound) noexcept {
  if (bound == 0U) {
    return 0U;
  }
  // Rejection sampling removes modulo bias (as in the reference pcg32_boundedrand_r).
  const std::uint32_t threshold = (~bound + 1U) % bound;
  for (;;) {
    const std::uint32_t r = next_u32();
    if (r >= threshold) {
      return r % bound;
    }
  }
}

double Rng::uniform() noexcept {
  // 27 + 26 = 53 random bits, as in the classic genrand_res53.
  const auto a = static_cast<double>(next_u32() >> 5U);
  const auto b = static_cast<double>(next_u32() >> 6U);
  return (a * 67108864.0 + b) * (1.0 / 9007199254740992.0);
}

double Rng::uniform(double lo, double hi) noexcept { return lo + (hi - lo) * uniform(); }

double Rng::normal(double mean, double stddev) noexcept {
  constexpr double kTwoPi = 6.283185307179586476925286766559;
  const double u1 = 1.0 - uniform();  // in (0, 1], so log() is finite
  const double u2 = uniform();
  return mean + stddev * std::sqrt(-2.0 * std::log(u1)) * std::cos(kTwoPi * u2);
}

Rng Rng::split(std::uint64_t id) const noexcept {
  const std::uint64_t child_seed = mix64(seed_ + mix64(id));
  const std::uint64_t child_stream = mix64(stream_ ^ mix64(id ^ 0xD1B54A32D192ED03ULL));
  return Rng(child_seed, child_stream);
}

}  // namespace locomora
