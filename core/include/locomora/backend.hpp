// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <functional>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "locomora/rng.hpp"
#include "locomora/trajectory.hpp"
#include "locomora/walk.hpp"

namespace locomora {

/// Static description of a motion backend.
struct BackendInfo {
  std::string id;            ///< stable machine-readable id, e.g. "kinematic"
  std::string display_name;  ///< human-readable name
  std::string description;
  bool physics_based = false;  ///< false for kinematic replay, true for physics engines
};

/// Output of a motion backend: the motion plus measurements taken on it.
struct GeneratedWalk {
  Trajectory trajectory;
  WalkDiagnostics diagnostics;
};

/// A source of body motion. Concrete backends (kinematic first, physics-based
/// later) implement this interface and register themselves in the
/// BackendRegistry, so the rest of the engine never depends on a particular
/// simulator.
class MotionBackend {
 public:
  MotionBackend() = default;
  MotionBackend(const MotionBackend&) = delete;
  MotionBackend& operator=(const MotionBackend&) = delete;
  virtual ~MotionBackend() = default;

  [[nodiscard]] virtual BackendInfo info() const = 0;

  /// Generates one walk. All randomness must come from `rng` (never from the
  /// clock or global state), so the result is a pure function of
  /// (request, rng state). `rng` is not modified; backends derive their own
  /// streams with Rng::split(). Throws std::invalid_argument for an invalid
  /// request.
  [[nodiscard]] virtual GeneratedWalk generate(const WalkRequest& request,
                                               const Rng& rng) const = 0;
};

/// Name -> factory map for motion backends.
///
/// Not thread-safe: register backends during start-up, before any other
/// thread uses the registry.
class BackendRegistry {
 public:
  using Factory = std::function<std::unique_ptr<MotionBackend>()>;

  /// Process-wide registry. It already contains the built-in backends ("kinematic").
  static BackendRegistry& instance();

  /// Registers a factory under `id`. Returns false (and changes nothing) if
  /// `id` is empty, the factory is empty, or the id is already taken.
  bool add(std::string id, Factory factory);

  /// Registered ids in lexicographic order.
  [[nodiscard]] std::vector<std::string> ids() const;

  /// Creates a backend, or returns nullptr for an unknown id.
  [[nodiscard]] std::unique_ptr<MotionBackend> create(std::string_view id) const;

  /// Removes all registrations (intended for tests).
  void clear() noexcept;

 private:
  std::map<std::string, Factory, std::less<>> factories_;
};

}  // namespace locomora
