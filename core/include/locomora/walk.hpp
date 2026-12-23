// SPDX-License-Identifier: Apache-2.0
#pragma once

namespace locomora {

/// Gait parameters of one walk.
struct WalkParams {
  double speed_mps = 1.3;         ///< mean forward speed
  double cadence_spm = 0.0;       ///< steps per minute; 0 = derive from speed
  double stride_time_cv = 0.02;   ///< stride-to-stride timing variability (std / mean), smooth
  double trunk_sway_scale = 1.0;  ///< scales pelvis and trunk oscillation amplitudes
};

/// Impairment parameters that belong to one leg.
struct SideImpairment {
  /// Multiplies how high the foot is lifted during swing (1 = normal, 0 = foot skims the
  /// ground, which makes the sole scrape; useful as a "drop foot" style perturbation).
  double swing_clearance_scale = 1.0;
};

/// Parametric impairments applied on top of the unimpaired walking pattern. These are
/// stylized kinematic perturbations, not physiological models of any disease (see
/// docs/ARCHITECTURE.md and docs/DATA_ETHICS.md).
struct Impairment {
  SideImpairment left;
  SideImpairment right;
  /// Left heel strike occurs at stride phase 0.5 + step_time_asymmetry (range +-0.08).
  double step_time_asymmetry = 0.0;
  /// Positive: the left foot lands further ahead of the pelvis than the right one, so the
  /// step that ends on the left foot is longer than the one that ends on the right (range +-0.25).
  double step_length_asymmetry = 0.0;
  /// Left leg length minus right leg length in metres (thigh and shank scaled together).
  double leg_length_diff_m = 0.0;
};

/// Everything that defines one walk besides the random seed.
struct WalkRequest {
  double height_m = 1.75;
  double duration_s = 20.0;
  double sim_rate_hz = 1000.0;
  WalkParams walk;
  Impairment impairment;
};

/// Quantities measured on the generated motion, for sanity checks and dataset metadata.
struct WalkDiagnostics {
  double stride_time_mean_s = 0.0;  ///< from phase, i.e. the generated strides
  double stride_time_cv = 0.0;
  int stride_count = 0;
  double mean_speed_mps = 0.0;           ///< pelvis, measured on the output
  double contact_slip_speed_mps = 0.0;   ///< RMS horizontal speed of stance-foot ground contacts
  double pelvis_vertical_range_m = 0.0;  ///< peak-to-peak pelvis height
  double min_swing_clearance_m = 0.0;    ///< lowest sole point height during mid-swing
  double ik_clamped_fraction = 0.0;  ///< fraction of leg samples where the target was out of reach
};

}  // namespace locomora
