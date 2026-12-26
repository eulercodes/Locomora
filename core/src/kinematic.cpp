// SPDX-License-Identifier: Apache-2.0
#include "locomora/kinematic.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <stdexcept>
#include <string>
#include <vector>

#include "locomora/spline.hpp"

namespace locomora {
namespace {

// ---------------------------------------------------------------------------
// Tunable shape parameters of the procedural walker. All of them are generic and were chosen
// to give a plausible adult walking pattern; none was fitted to measured data.
// ---------------------------------------------------------------------------
constexpr double kStance = 0.60;     // toe-off at 60 % of the stride
constexpr double kFlatStart = 0.12;  // foot becomes flat (heel pivot ends)
constexpr double kFlatEnd = 0.38;    // heel starts to rise (toe pivot begins)

// Lead of the planted foot ahead of the pelvis at heel strike, as a fraction of the distance the
// pelvis travels during stance (0.5 would put the pelvis over the foot at mid-stance).
constexpr double kLeadFraction = 0.40;
// How straight the leg is allowed to be: chord / (thigh + shank) at mid-stance and at heel strike.
constexpr double kChordMidStance = 0.985;
constexpr double kChordHeelStrike = 0.975;
// Scale of the end-of-swing Hermite tangent (<1 stops the ankle overshooting the landing spot).
constexpr double kSwingEndTangent = 0.3;
constexpr double kSwingClearanceM = 0.05;      // extra lift of the ankle in mid-swing
constexpr double kFootHalfWidthFrac = 0.0257;  // lateral foot position, fraction of height
constexpr double kSpeedModulation = 0.06;      // forward speed varies +-6 % twice per stride

// Amplitudes of the stylized pelvis and trunk oscillations.
constexpr double kPelvisYawDeg = 4.0;
constexpr double kPelvisRollDeg = 2.5;
constexpr double kPelvisPitchDeg = 1.0;
constexpr double kPelvisSwayM = 0.03;
constexpr double kTrunkYawDeg = 3.0;
constexpr double kTrunkRollDeg = 1.5;
constexpr double kTrunkPitchMeanDeg = 3.0;
constexpr double kTrunkPitchOscDeg = 1.0;

// Absolute pitch of the foot sole relative to the ground (toe-down positive, degrees) versus
// the fraction of the stride: toe-up at heel strike, flat in mid-stance, heel rising to toe-off
// at 60 %, then swinging back up to the next heel strike.
const PeriodicSpline& foot_pitch_curve() {
  static const PeriodicSpline s({{0.00, -25.0},
                                 {0.06, -14.0},
                                 {0.12, 0.0},
                                 {0.20, 0.0},
                                 {0.30, 0.0},
                                 {0.38, 0.0},
                                 {0.48, 12.0},
                                 {0.55, 38.0},
                                 {0.60, 58.0},
                                 {0.66, 62.0},
                                 {0.73, 45.0},
                                 {0.87, 8.0},
                                 {0.95, -15.0}});
  return s;
}

struct FootGeom {
  double heel_behind;  // ankle -> heel, x
  double toe_ahead;    // ankle -> toe, x
  double ankle_h;      // ankle joint height above the sole
};

struct Xz {
  double x = 0.0;
  double z = 0.0;
};

// Foot pitch (radians, toe-down positive) during stance. Exactly flat in the flat-foot window.
double stance_pitch(double s) {
  if (s >= kFlatStart && s <= kFlatEnd) {
    return 0.0;
  }
  return deg2rad(foot_pitch_curve().value(s));
}

// Ankle position (x relative to the planted heel, z above the ground) at stance fraction
// s in [0, kStance]. Heel pivot -> flat foot -> toe pivot.
Xz stance_ankle(const FootGeom& f, double s) {
  const double th = stance_pitch(s);
  const double c = std::cos(th);
  const double sn = std::sin(th);
  // R_y(th) applied to a point (lx, lz) in the foot frame.
  auto rot = [&](double lx, double lz) { return Xz{lx * c + lz * sn, -lx * sn + lz * c}; };
  if (s < kFlatStart) {
    const Xz h = rot(-f.heel_behind, -f.ankle_h);  // heel stays at the origin
    return {-h.x, -h.z};
  }
  if (s <= kFlatEnd) {
    return {f.heel_behind, f.ankle_h};
  }
  const Xz t = rot(f.toe_ahead, -f.ankle_h);  // toe stays at heel + foot length, on the ground
  return {(f.heel_behind + f.toe_ahead) - t.x, -t.z};
}

// Ankle position in the world for leg phase `s` in [0, 1) of a stride whose heel strikes at
// world x = x_ic and whose next heel strike is at x_ic_next. Swing is a cubic Hermite arc that
// matches the stance motion at both ends, plus a smooth lift.
Xz ankle_world(const FootGeom& f, double s, double x_ic, double x_ic_next, double clearance) {
  if (s < kStance) {
    const Xz a = stance_ankle(f, s);
    return {x_ic + a.x, a.z};
  }
  constexpr double kDs = 1e-4;
  const double span = 1.0 - kStance;
  const double tau = (s - kStance) / span;

  const Xz end_stance = stance_ankle(f, kStance);
  const Xz before = stance_ankle(f, kStance - kDs);
  const Xz p0{x_ic + end_stance.x, end_stance.z};
  const Xz v0{(end_stance.x - before.x) / kDs * span, (end_stance.z - before.z) / kDs * span};

  const Xz start_next = stance_ankle(f, 0.0);
  const Xz after = stance_ankle(f, kDs);
  const Xz p1{x_ic_next + start_next.x, start_next.z};
  const Xz v1{kSwingEndTangent * (after.x - start_next.x) / kDs * span,
              kSwingEndTangent * (after.z - start_next.z) / kDs * span};

  const double t2 = tau * tau;
  const double t3 = t2 * tau;
  const double h00 = 2.0 * t3 - 3.0 * t2 + 1.0;
  const double h10 = t3 - 2.0 * t2 + tau;
  const double h01 = -2.0 * t3 + 3.0 * t2;
  const double h11 = t3 - t2;
  const double lift = clearance * std::sin(kPi * tau) * std::sin(kPi * tau);
  return {h00 * p0.x + h10 * v0.x + h01 * p1.x + h11 * v1.x,
          h00 * p0.z + h10 * v0.z + h01 * p1.z + h11 * v1.z + lift};
}

double foot_pitch_at(double s) {
  return s < kStance ? stance_pitch(s) : deg2rad(foot_pitch_curve().value(s));
}

// World position of the sole contact points (heel, toe) of a foot.
std::array<Vec3, 2> contact_points(const BodyDimensions& body, const SegmentPose& foot) {
  const double z = -body.ankle_height;
  return {foot.position + rotate(foot.orientation, {-body.heel_behind_ankle, 0.0, z}),
          foot.position + rotate(foot.orientation, {body.toe_ahead_of_ankle, 0.0, z})};
}

// Orthonormal frame for a leg segment: z points from the distal to the proximal joint, x is as
// close to the walking direction as possible.
Quat leg_segment_orientation(Vec3 proximal, Vec3 distal) {
  const Vec3 z = (proximal - distal) / norm(proximal - distal);
  Vec3 x = Vec3{1, 0, 0} - dot({1, 0, 0}, z) * z;
  const double nx = norm(x);
  x = nx > 1e-9 ? x / nx : Vec3{0, 1, 0};
  const Vec3 y = cross(z, x);
  return from_axes(x, y, z);
}

// A target that is out of reach is always pulled back to the nearest reachable point, but it is
// only reported as "clamped" when it was missed by more than this (smaller errors are invisible).
constexpr double kReachToleranceM = 0.002;

struct LegSolution {
  Vec3 knee;
  Vec3 ankle;  // pulled in if the target was out of reach
  bool clamped = false;
};

// Two-bone IK in 3D. The knee bends toward +x (the walking direction).
LegSolution solve_leg(Vec3 hip, Vec3 ankle_target, double thigh, double shank) {
  LegSolution out;
  Vec3 to_ankle = ankle_target - hip;
  double d = norm(to_ankle);
  const double d_max = 0.9995 * (thigh + shank);
  const double d_min = std::abs(thigh - shank) + 1e-3;
  out.ankle = ankle_target;
  if (d > d_max) {
    out.clamped = d - d_max > kReachToleranceM;
    out.ankle = hip + to_ankle * (d_max / d);
    to_ankle = out.ankle - hip;
    d = d_max;
  } else if (d < d_min) {
    out.clamped = d_min - d > kReachToleranceM;
    out.ankle = hip + to_ankle * (d_min / d);
    to_ankle = out.ankle - hip;
    d = d_min;
  }
  const Vec3 e = to_ankle / d;
  Vec3 n = Vec3{1, 0, 0} - dot({1, 0, 0}, e) * e;
  const double nn = norm(n);
  n = nn > 1e-9 ? n / nn : Vec3{0, 0, 1};
  const double cos_a =
      std::clamp((thigh * thigh + d * d - shank * shank) / (2.0 * thigh * d), -1.0, 1.0);
  const double sin_a = std::sqrt(1.0 - cos_a * cos_a);
  out.knee = hip + thigh * (cos_a * e + sin_a * n);
  return out;
}

void validate(const WalkRequest& r) {
  auto bad = [](const std::string& what) { throw std::invalid_argument("WalkRequest: " + what); };
  auto in = [](double v, double lo, double hi) { return v >= lo && v <= hi; };
  if (!in(r.height_m, 1.0, 2.3)) bad("height_m must be in [1.0, 2.3]");
  if (!(r.duration_s > 0.0 && r.duration_s <= 3600.0)) bad("duration_s must be in (0, 3600]");
  if (!in(r.sim_rate_hz, 200.0, 20000.0)) bad("sim_rate_hz must be in [200, 20000]");
  if (!in(r.walk.speed_mps, 0.2, 3.0)) bad("speed_mps must be in [0.2, 3.0]");
  if (r.walk.cadence_spm != 0.0 && !in(r.walk.cadence_spm, 40.0, 200.0))
    bad("cadence_spm must be 0 (auto) or in [40, 200]");
  if (!in(r.walk.stride_time_cv, 0.0, 0.15)) bad("stride_time_cv must be in [0, 0.15]");
  if (!in(r.walk.trunk_sway_scale, 0.0, 3.0)) bad("trunk_sway_scale must be in [0, 3]");
  for (const SideImpairment* s : {&r.impairment.left, &r.impairment.right}) {
    if (!in(s->swing_clearance_scale, 0.0, 2.0)) bad("swing_clearance_scale must be in [0, 2]");
  }
  if (!in(r.impairment.step_time_asymmetry, -0.08, 0.08))
    bad("step_time_asymmetry must be in [-0.08, 0.08]");
  if (!in(r.impairment.step_length_asymmetry, -0.25, 0.25))
    bad("step_length_asymmetry must be in [-0.25, 0.25]");
  if (!in(r.impairment.leg_length_diff_m, -0.1, 0.1))
    bad("leg_length_diff_m must be in [-0.1, 0.1]");
}

// Smooth random timing modulation: eps(t) = sum_k A_k sin(w_k t + theta_k) with
// std(eps) = sigma. Its integral is analytic, so the phase is smooth.
struct TimingModulation {
  static constexpr std::size_t kTerms = 6;
  std::array<double, kTerms> amp{};
  std::array<double, kTerms> omega{};
  std::array<double, kTerms> theta{};

  TimingModulation(double sigma, Rng rng) {
    constexpr std::array<double, kTerms> kFreqHz = {0.04, 0.08, 0.15, 0.25, 0.40, 0.60};
    for (std::size_t k = 0; k < kTerms; ++k) {
      amp[k] = sigma * std::sqrt(2.0 / kTerms);
      omega[k] = 2.0 * kPi * kFreqHz[k] * (1.0 + 0.2 * (rng.uniform() - 0.5));
      theta[k] = 2.0 * kPi * rng.uniform();
    }
  }
  // Integral of eps(t) = sum A sin(w t + theta) from 0 to t.
  [[nodiscard]] double integral(double t) const {
    double s = 0.0;
    for (std::size_t k = 0; k < amp.size(); ++k) {
      s += amp[k] * (std::cos(theta[k]) - std::cos(omega[k] * t + theta[k])) / omega[k];
    }
    return s;
  }
};

// Pelvis-drop profile: 1 at the two double-support instants (heel strikes at phase 0.05 and
// 0.55 + delta), 0 in mid-stance. The phase is warped smoothly so the second dip moves by
// `delta` while the profile stays infinitely differentiable (a shifted bump pair would leave
// jumps in the vertical acceleration).
double drop_profile(double phi, double delta) {
  const double h = 0.5 * (1.0 - std::cos(2.0 * kPi * (phi - 0.05)));
  const double h_at_second = 0.5 * (1.0 - std::cos(2.0 * kPi * (0.55 + delta - 0.05)));
  const double psi = phi - delta * h / h_at_second;
  return 0.5 * (1.0 + std::cos(4.0 * kPi * (psi - 0.05)));
}

}  // namespace

BackendInfo KinematicBackend::info() const {
  return {"kinematic", "Kinematic walking pattern",
          "Procedural walking with planted feet and two-bone IK legs; no dynamics.", false};
}

GeneratedWalk KinematicBackend::generate(const WalkRequest& req, const Rng& rng) const {
  validate(req);
  const WalkParams& w = req.walk;
  const Impairment& imp = req.impairment;

  const double right_leg = make_body(req.height_m).leg_length(Side::Right);
  const BodyDimensions body = make_body(req.height_m, 1.0 + imp.leg_length_diff_m / right_leg);
  const FootGeom foot{body.heel_behind_ankle, body.toe_ahead_of_ankle, body.ankle_height};

  const double cadence = w.cadence_spm > 0.0 ? w.cadence_spm : 112.0 * std::sqrt(w.speed_mps / 1.3);
  const double f_stride = cadence / 120.0;  // strides per second
  const double stride_len = w.speed_mps / f_stride;
  const double delta = imp.step_time_asymmetry;
  const double foot_half_width = kFootHalfWidthFrac * req.height_m;

  // Lead of the planted foot ahead of the pelvis at heel strike, per side.
  const double lead = kLeadFraction * kStance * stride_len;
  const double lead_left = lead * (1.0 + imp.step_length_asymmetry);
  const double lead_right = lead * (1.0 - imp.step_length_asymmetry);

  // Pelvis heights: mid-stance (leg nearly straight) and double support (set by the reach of the
  // leading leg at heel strike).
  const double chain_mean =
      0.5 * (body.thigh_left + body.shank_left + body.thigh_right + body.shank_right);
  const double z_mid = body.ankle_height + kChordMidStance * chain_mean;
  const Xz ankle_at_ic = stance_ankle(foot, 0.0);
  const double dx_ic = std::max(lead_left, lead_right) + ankle_at_ic.x;
  const double chain_min =
      std::min(body.thigh_left + body.shank_left, body.thigh_right + body.shank_right);
  const double reach = kChordHeelStrike * chain_min;
  const double z_ds = ankle_at_ic.z + std::sqrt(std::max(reach * reach - dx_ic * dx_ic, 0.0));
  const double z_drop = std::max(z_mid - z_ds, 0.0);

  Rng gait_rng = rng.split(0x6a17ULL);
  const double phase0 = gait_rng.uniform();
  const TimingModulation timing(w.stride_time_cv, gait_rng.split(1));

  const std::size_t n = static_cast<std::size_t>(std::floor(req.duration_s * req.sim_rate_hz)) + 1U;
  const double dt = 1.0 / req.sim_rate_hz;

  // The pelvis path is computed on an extended time range so that foot placements (which depend
  // on the pelvis position at earlier and later heel strikes) can always be looked up.
  const auto margin = static_cast<std::size_t>(std::ceil(3.0 / f_stride * req.sim_rate_hz));
  const std::size_t total = n + 2U * margin;
  std::vector<double> phi(total);
  std::vector<double> px(total, 0.0);
  {
    std::vector<double> vx(total);
    for (std::size_t e = 0; e < total; ++e) {
      const double t = (static_cast<double>(e) - static_cast<double>(margin)) * dt;
      phi[e] = phase0 + f_stride * (t + timing.integral(t));
      vx[e] = w.speed_mps * (1.0 + kSpeedModulation * std::cos(4.0 * kPi * (phi[e] - 0.05)));
    }
    for (std::size_t e = 1; e < total; ++e) {
      px[e] = px[e - 1] + 0.5 * (vx[e] + vx[e - 1]) * dt;
    }
    const double x0 = px[margin];
    for (double& v : px) {
      v -= x0;  // the pelvis is at x = 0 at t = 0
    }
  }

  // World x of the heel strike that starts leg stride `m` of `side`.
  auto heel_strike_x = [&](Side side, double m) {
    const double target = m + (side == Side::Left ? 0.5 + delta : 0.0);
    const auto it = std::upper_bound(phi.begin(), phi.end(), target);
    std::size_t e = static_cast<std::size_t>(it - phi.begin());
    e = std::clamp<std::size_t>(e == 0 ? 0 : e - 1, 0, total - 2);
    const double frac = (target - phi[e]) / (phi[e + 1] - phi[e]);
    const double x = px[e] + frac * (px[e + 1] - px[e]);
    return x + (side == Side::Left ? lead_left : lead_right);
  };

  GeneratedWalk out;
  out.trajectory.rate_hz = req.sim_rate_hz;
  out.trajectory.frames.resize(n);
  std::vector<double> phase(n);
  std::vector<double> pelvis_z(n);
  std::vector<double> pelvis_x(n);
  std::size_t clamped_legs = 0;

  for (std::size_t i = 0; i < n; ++i) {
    const double ph = phi[i + margin];
    phase[i] = ph;
    pelvis_x[i] = px[i + margin];

    const double c1 = std::cos(2.0 * kPi * ph);
    const double s1 = std::sin(2.0 * kPi * ph);
    const double c2 = std::cos(4.0 * kPi * ph);
    const double s2 = std::sin(4.0 * kPi * ph);
    const double sway = w.trunk_sway_scale;
    const Quat pelvis_q =
        from_ypr(deg2rad(sway * kPelvisYawDeg) * c1, deg2rad(sway * kPelvisPitchDeg) * s2,
                 -deg2rad(sway * kPelvisRollDeg) * s1);
    const Quat trunk_q = from_ypr(-deg2rad(sway * kTrunkYawDeg) * c1,
                                  deg2rad(kTrunkPitchMeanDeg + sway * kTrunkPitchOscDeg * c2),
                                  deg2rad(sway * kTrunkRollDeg) * s1);

    // Pelvis height: highest in mid-stance, lowest in double support, plus the offset of a
    // longer left leg (the pelvis rides higher while standing on it).
    const double drop = z_drop * drop_profile(ph, delta);
    const double leg_offset = -0.5 * imp.leg_length_diff_m * std::cos(2.0 * kPi * (ph - 0.3));
    pelvis_z[i] = z_mid - drop + leg_offset;
    const Vec3 pelvis_pos{pelvis_x[i], -sway * kPelvisSwayM * s1, pelvis_z[i]};

    Frame& f = out.trajectory.frames[i];
    auto set = [&f](Segment s, Vec3 p, Quat q) {
      f[static_cast<std::size_t>(s)] = SegmentPose{p, q};
    };
    set(Segment::Pelvis, pelvis_pos, pelvis_q);
    set(Segment::Trunk, pelvis_pos, trunk_q);
    set(Segment::Head, pelvis_pos + rotate(trunk_q, {0, 0, body.trunk_length}), trunk_q);

    for (const Side side : {Side::Left, Side::Right}) {
      const bool left = side == Side::Left;
      const double u = left ? ph - 0.5 - delta : ph;
      const double m = std::floor(u);
      const double s = u - m;

      const double clearance = kSwingClearanceM * (left ? imp.left.swing_clearance_scale
                                                        : imp.right.swing_clearance_scale);
      const Xz a =
          ankle_world(foot, s, heel_strike_x(side, m), heel_strike_x(side, m + 1.0), clearance);
      const Vec3 ankle_target{a.x, left ? foot_half_width : -foot_half_width, a.z};

      const double hip_y = left ? body.hip_half_spacing : -body.hip_half_spacing;
      const Vec3 hip = pelvis_pos + rotate(pelvis_q, {0, hip_y, 0});
      const double thigh_len = left ? body.thigh_left : body.thigh_right;
      const double shank_len = left ? body.shank_left : body.shank_right;
      const LegSolution leg = solve_leg(hip, ankle_target, thigh_len, shank_len);
      if (leg.clamped) {
        ++clamped_legs;
      }
      set(left ? Segment::ThighLeft : Segment::ThighRight, hip,
          leg_segment_orientation(hip, leg.knee));
      set(left ? Segment::ShankLeft : Segment::ShankRight, leg.knee,
          leg_segment_orientation(leg.knee, leg.ankle));
      set(left ? Segment::FootLeft : Segment::FootRight, leg.ankle, rot_y(foot_pitch_at(s)));
    }
  }

  // ---- diagnostics measured on the output ----
  WalkDiagnostics& d = out.diagnostics;
  d.ik_clamped_fraction = static_cast<double>(clamped_legs) / static_cast<double>(2U * n);
  d.stride_count =
      static_cast<int>(std::floor(phase.back())) - static_cast<int>(std::floor(phase.front()));
  std::vector<double> stride_times;
  {
    double last_cross = -1.0;
    for (std::size_t i = 1; i < n; ++i) {
      const double a = phase[i - 1];
      const double b = phase[i];
      if (std::floor(b) > std::floor(a)) {
        const double frac = (std::floor(b) - a) / (b - a);
        const double tc = (static_cast<double>(i - 1) + frac) * dt;
        if (last_cross >= 0.0) {
          stride_times.push_back(tc - last_cross);
        }
        last_cross = tc;
      }
    }
  }
  if (!stride_times.empty()) {
    double mean = 0.0;
    for (const double st : stride_times) mean += st;
    mean /= static_cast<double>(stride_times.size());
    double var = 0.0;
    for (const double st : stride_times) var += (st - mean) * (st - mean);
    var /= static_cast<double>(stride_times.size());
    d.stride_time_mean_s = mean;
    d.stride_time_cv = mean > 0.0 ? std::sqrt(var) / mean : 0.0;
  }
  d.mean_speed_mps = (pelvis_x.back() - pelvis_x.front()) / out.trajectory.duration();
  d.pelvis_vertical_range_m = *std::max_element(pelvis_z.begin(), pelvis_z.end()) -
                              *std::min_element(pelvis_z.begin(), pelvis_z.end());

  // Contact slip: horizontal speed of sole points that are on the ground (within 5 mm) while
  // their leg is in stance (leg phase in [0.02, kStance - 0.02]; the margins skip the transients
  // at heel strike and toe-off). Min clearance: lowest sole point in mid-swing.
  {
    double sum_sq = 0.0;
    std::size_t count = 0;
    double min_clear = 1e9;
    for (std::size_t i = 1; i + 1 < n; ++i) {
      for (const Side side : {Side::Left, Side::Right}) {
        const double leg_phase = side == Side::Left ? phase[i] - 0.5 - delta : phase[i];
        const double s = leg_phase - std::floor(leg_phase);
        const Segment foot_seg = side == Side::Left ? Segment::FootLeft : Segment::FootRight;
        const auto now = contact_points(body, out.trajectory.pose(i, foot_seg));
        if (s >= 0.02 && s <= kStance - 0.02) {
          const auto before = contact_points(body, out.trajectory.pose(i - 1, foot_seg));
          const auto after = contact_points(body, out.trajectory.pose(i + 1, foot_seg));
          for (std::size_t q = 0; q < 2; ++q) {
            if (now[q].z < 0.005) {
              const double vx = (after[q].x - before[q].x) / (2.0 * dt);
              const double vy = (after[q].y - before[q].y) / (2.0 * dt);
              sum_sq += vx * vx + vy * vy;
              ++count;
            }
          }
        } else if (s >= 0.7 && s <= 0.9) {
          min_clear = std::min({min_clear, now[0].z, now[1].z});
        }
      }
    }
    d.contact_slip_speed_mps = count > 0 ? std::sqrt(sum_sq / static_cast<double>(count)) : 0.0;
    d.min_swing_clearance_m = min_clear < 1e8 ? min_clear : 0.0;
  }

  return out;
}

}  // namespace locomora
