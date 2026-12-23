// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <array>
#include <cmath>

namespace locomora {

inline constexpr double kPi = 3.14159265358979323846264338327950288;
inline constexpr double kGravity = 9.80665;  ///< standard gravity, m/s^2

constexpr double deg2rad(double deg) noexcept { return deg * (kPi / 180.0); }
constexpr double rad2deg(double rad) noexcept { return rad * (180.0 / kPi); }

/// 3-vector of doubles. Plain aggregate on purpose.
struct Vec3 {
  double x = 0.0;
  double y = 0.0;
  double z = 0.0;
};

constexpr Vec3 operator+(Vec3 a, Vec3 b) noexcept { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
constexpr Vec3 operator-(Vec3 a, Vec3 b) noexcept { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
constexpr Vec3 operator-(Vec3 a) noexcept { return {-a.x, -a.y, -a.z}; }
constexpr Vec3 operator*(double s, Vec3 a) noexcept { return {s * a.x, s * a.y, s * a.z}; }
constexpr Vec3 operator*(Vec3 a, double s) noexcept { return s * a; }
constexpr Vec3 operator/(Vec3 a, double s) noexcept { return {a.x / s, a.y / s, a.z / s}; }
constexpr Vec3& operator+=(Vec3& a, Vec3 b) noexcept { return a = a + b; }
constexpr double dot(Vec3 a, Vec3 b) noexcept { return a.x * b.x + a.y * b.y + a.z * b.z; }
constexpr Vec3 cross(Vec3 a, Vec3 b) noexcept {
  return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}
inline double norm(Vec3 a) noexcept { return std::sqrt(dot(a, a)); }

/// Unit quaternion (w, x, y, z) representing a rotation. The Hamilton convention is
/// used: rotate(v) = q v q*, and (a * b) applies b first, then a.
struct Quat {
  double w = 1.0;
  double x = 0.0;
  double y = 0.0;
  double z = 0.0;
};

constexpr Quat operator*(Quat a, Quat b) noexcept {
  return {
      a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z, a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y,
      a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x, a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w};
}
constexpr Quat conjugate(Quat q) noexcept { return {q.w, -q.x, -q.y, -q.z}; }
constexpr Quat operator*(double s, Quat q) noexcept { return {s * q.w, s * q.x, s * q.y, s * q.z}; }
constexpr Quat operator+(Quat a, Quat b) noexcept {
  return {a.w + b.w, a.x + b.x, a.y + b.y, a.z + b.z};
}
constexpr Quat operator-(Quat a, Quat b) noexcept {
  return {a.w - b.w, a.x - b.x, a.y - b.y, a.z - b.z};
}

inline Quat normalized(Quat q) noexcept {
  const double n = std::sqrt(q.w * q.w + q.x * q.x + q.y * q.y + q.z * q.z);
  return {q.w / n, q.x / n, q.y / n, q.z / n};
}

/// Rotation of `angle` radians about the (not necessarily unit) `axis`.
inline Quat from_axis_angle(Vec3 axis, double angle) noexcept {
  const double n = norm(axis);
  if (n == 0.0) {
    return {};
  }
  const double s = std::sin(0.5 * angle) / n;
  return {std::cos(0.5 * angle), axis.x * s, axis.y * s, axis.z * s};
}

inline Quat rot_x(double angle) noexcept { return from_axis_angle({1, 0, 0}, angle); }
inline Quat rot_y(double angle) noexcept { return from_axis_angle({0, 1, 0}, angle); }
inline Quat rot_z(double angle) noexcept { return from_axis_angle({0, 0, 1}, angle); }

/// Intrinsic yaw (z), pitch (y), roll (x) composition: R = Rz(yaw) * Ry(pitch) * Rx(roll).
inline Quat from_ypr(double yaw, double pitch, double roll) noexcept {
  return rot_z(yaw) * rot_y(pitch) * rot_x(roll);
}

/// Rotation whose columns are the given orthonormal, right-handed axes: it maps the local
/// x, y, z unit vectors to `x`, `y`, `z`.
inline Quat from_axes(Vec3 x, Vec3 y, Vec3 z) noexcept {
  const double m00 = x.x, m10 = x.y, m20 = x.z;
  const double m01 = y.x, m11 = y.y, m21 = y.z;
  const double m02 = z.x, m12 = z.y, m22 = z.z;
  const double tr = m00 + m11 + m22;
  Quat q;
  if (tr > 0.0) {
    const double s = std::sqrt(tr + 1.0) * 2.0;
    q = {0.25 * s, (m21 - m12) / s, (m02 - m20) / s, (m10 - m01) / s};
  } else if (m00 > m11 && m00 > m22) {
    const double s = std::sqrt(1.0 + m00 - m11 - m22) * 2.0;
    q = {(m21 - m12) / s, 0.25 * s, (m01 + m10) / s, (m02 + m20) / s};
  } else if (m11 > m22) {
    const double s = std::sqrt(1.0 + m11 - m00 - m22) * 2.0;
    q = {(m02 - m20) / s, (m01 + m10) / s, 0.25 * s, (m12 + m21) / s};
  } else {
    const double s = std::sqrt(1.0 + m22 - m00 - m11) * 2.0;
    q = {(m10 - m01) / s, (m02 + m20) / s, (m12 + m21) / s, 0.25 * s};
  }
  return normalized(q);
}

/// Rotates `v` by `q`.
inline Vec3 rotate(Quat q, Vec3 v) noexcept {
  // v' = v + 2 w (u x v) + 2 u x (u x v), with u the vector part.
  const Vec3 u{q.x, q.y, q.z};
  const Vec3 t = 2.0 * cross(u, v);
  return v + q.w * t + cross(u, t);
}

/// Rotates `v` by the inverse of `q` (world -> body when q is body -> world).
inline Vec3 rotate_inverse(Quat q, Vec3 v) noexcept { return rotate(conjugate(q), v); }

}  // namespace locomora
