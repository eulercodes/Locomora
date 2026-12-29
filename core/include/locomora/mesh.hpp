// SPDX-License-Identifier: MIT
#pragma once

/// @file mesh.hpp
/// Triangle meshes for the viewer: binary STL parsing and a painter's-algorithm projection
/// (flat shading, far to near). No GUI code, so it is unit tested without Qt.

#include <array>
#include <cstddef>
#include <vector>

#include "locomora/scene.hpp"
#include "locomora/skeleton.hpp"
#include "locomora/trajectory.hpp"

namespace locomora {

struct Triangle {
  Vec3 a;
  Vec3 b;
  Vec3 c;
};

/// A mesh in a segment's own frame (metres).
struct Mesh {
  std::vector<Triangle> triangles;
};

/// One mesh per segment, indexed by Segment. A segment may have an empty mesh.
using SkeletonMeshes = std::array<Mesh, kNumSegments>;

/// Height of the subject the shipped meshes are fitted to; other heights scale uniformly.
inline constexpr double kMeshFitHeightM = 1.75;

/// Parses a binary STL held in memory. Throws std::runtime_error if it is malformed
/// (too short, or the triangle count does not match the size).
[[nodiscard]] Mesh parse_binary_stl(const void* data, std::size_t size);

/// A projected, shaded triangle in pixels.
struct ShadedTriangle {
  std::array<double, 3> x{};
  std::array<double, 3> y{};
  double depth = 0.0;  ///< mean depth along the view direction, metres
  double shade = 1.0;  ///< 0.3 (edge-on) to 1.0 (facing the camera)
  Segment segment = Segment::Pelvis;
};

/// Projects `mesh` placed with `pose` (and scaled by `scale` about the segment origin) and
/// appends the visible triangles to `out`. Shading is a headlight: brightest when the triangle
/// faces the camera; both sides are lit the same, so mesh winding does not matter.
void project_mesh(const Mesh& mesh, const SegmentPose& pose, double scale, Segment segment,
                  const Camera& cam, double width_px, double height_px,
                  std::vector<ShadedTriangle>& out);

/// Sorts far triangles first, so drawing in order lets near triangles cover far ones.
void sort_far_to_near(std::vector<ShadedTriangle>& triangles);

}  // namespace locomora
