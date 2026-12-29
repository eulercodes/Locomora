// SPDX-License-Identifier: MIT
#include "locomora/mesh.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <stdexcept>

namespace locomora {

namespace {

float read_f32(const unsigned char* p) {
  // STL is little endian; copy through uint32 to stay independent of host byte order.
  const std::uint32_t u =
      static_cast<std::uint32_t>(p[0]) | (static_cast<std::uint32_t>(p[1]) << 8) |
      (static_cast<std::uint32_t>(p[2]) << 16) | (static_cast<std::uint32_t>(p[3]) << 24);
  float f = 0.0F;
  std::memcpy(&f, &u, sizeof f);
  return f;
}

}  // namespace

Mesh parse_binary_stl(const void* data, std::size_t size) {
  constexpr std::size_t kHeader = 80;
  constexpr std::size_t kRecord = 50;
  if (data == nullptr || size < kHeader + 4) {
    throw std::runtime_error("STL: file too short");
  }
  const auto* p = static_cast<const unsigned char*>(data);
  const std::size_t n = static_cast<std::size_t>(p[kHeader]) |
                        (static_cast<std::size_t>(p[kHeader + 1]) << 8) |
                        (static_cast<std::size_t>(p[kHeader + 2]) << 16) |
                        (static_cast<std::size_t>(p[kHeader + 3]) << 24);
  if (size != kHeader + 4 + n * kRecord) {
    throw std::runtime_error("STL: size does not match the triangle count (is it a binary STL?)");
  }
  Mesh mesh;
  mesh.triangles.reserve(n);
  const unsigned char* rec = p + kHeader + 4;
  for (std::size_t i = 0; i < n; ++i, rec += kRecord) {
    const unsigned char* v = rec + 12;  // skip the stored normal
    const auto vec = [&](int k) {
      return Vec3{read_f32(v + 12 * k), read_f32(v + 12 * k + 4), read_f32(v + 12 * k + 8)};
    };
    mesh.triangles.push_back({vec(0), vec(1), vec(2)});
  }
  return mesh;
}

void project_mesh(const Mesh& mesh, const SegmentPose& pose, double scale, Segment segment,
                  const Camera& cam, double width_px, double height_px,
                  std::vector<ShadedTriangle>& out) {
  const Vec3 eye = cam.position();
  out.reserve(out.size() + mesh.triangles.size());
  for (const Triangle& t : mesh.triangles) {
    const Vec3 a = pose.position + rotate(pose.orientation, scale * t.a);
    const Vec3 b = pose.position + rotate(pose.orientation, scale * t.b);
    const Vec3 c = pose.position + rotate(pose.orientation, scale * t.c);
    const ScreenPoint pa = project(cam, a, width_px, height_px);
    const ScreenPoint pb = project(cam, b, width_px, height_px);
    const ScreenPoint pc = project(cam, c, width_px, height_px);
    if (!pa.visible || !pb.visible || !pc.visible) {
      continue;
    }
    Vec3 n = cross(b - a, c - a);
    const double len = norm(n);
    if (len <= 0.0) {
      continue;
    }
    n = n / len;
    Vec3 to_eye = eye - (a + b + c) / 3.0;
    to_eye = to_eye / norm(to_eye);
    ShadedTriangle s;
    s.x = {pa.x, pb.x, pc.x};
    s.y = {pa.y, pb.y, pc.y};
    s.depth = (pa.depth + pb.depth + pc.depth) / 3.0;
    s.shade = 0.3 + 0.7 * std::abs(dot(n, to_eye));
    s.segment = segment;
    out.push_back(s);
  }
}

void sort_far_to_near(std::vector<ShadedTriangle>& triangles) {
  std::sort(triangles.begin(), triangles.end(),
            [](const ShadedTriangle& l, const ShadedTriangle& r) { return l.depth > r.depth; });
}

}  // namespace locomora
