// SPDX-License-Identifier: Apache-2.0
#pragma once

#include "locomora/backend.hpp"

namespace locomora {

/// Kinematic motion backend: a procedural walking pattern with controlled perturbations.
///
/// How it works: the pelvis follows a prescribed smooth path (forward speed, height, sway and
/// rotations). Each stance foot is planted at a world position and rolls heel -> flat -> toe;
/// each swing foot follows a smooth arc to the next heel strike. Hip and knee angles are then
/// obtained by solving the two-bone leg in 3D, so ground contact and double support are exact
/// by construction.
///
/// What it does not do: it contains no dynamics, so forces, muscle activity and compensatory
/// strategies (circumduction, vaulting, trunk lean to unload a leg) are not modeled; that is
/// the physics backend's job (milestone 0.7). The shapes are generic, not personalized, and
/// were not fitted to measured data.
class KinematicBackend final : public MotionBackend {
 public:
  [[nodiscard]] BackendInfo info() const override;
  [[nodiscard]] GeneratedWalk generate(const WalkRequest& request, const Rng& rng) const override;
};

}  // namespace locomora
