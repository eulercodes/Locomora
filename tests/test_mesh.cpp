// SPDX-License-Identifier: MIT
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <iterator>
#include <stdexcept>
#include <string>
#include <vector>

#include "doctest.h"
#include "locomora/config.hpp"
#include "locomora/mesh.hpp"
#include "locomora/simulation.hpp"

using namespace locomora;

namespace {

std::vector<unsigned char> make_stl(const std::vector<Triangle>& tris) {
  std::vector<unsigned char> b(80, 'x');
  const auto n = static_cast<std::uint32_t>(tris.size());
  for (int i = 0; i < 4; ++i) {
    b.push_back(static_cast<unsigned char>((n >> (8 * i)) & 0xFF));
  }
  for (const Triangle& t : tris) {
    b.insert(b.end(), 12, 0);  // normal
    for (const Vec3& v : {t.a, t.b, t.c}) {
      for (const double d : {v.x, v.y, v.z}) {
        const auto f = static_cast<float>(d);
        std::uint32_t u = 0;
        std::memcpy(&u, &f, sizeof u);
        for (int i = 0; i < 4; ++i) {
          b.push_back(static_cast<unsigned char>((u >> (8 * i)) & 0xFF));
        }
      }
    }
    b.insert(b.end(), 2, 0);  // attribute bytes
  }
  return b;
}

}  // namespace

TEST_CASE("parse_binary_stl reads triangles") {
  const std::vector<Triangle> tris{{{0, 0, 0}, {1, 0, 0}, {0, 1, 0}},
                                   {{0, 0, 1}, {2, 0, 1}, {0, 3, 1}}};
  const auto bytes = make_stl(tris);
  const Mesh m = parse_binary_stl(bytes.data(), bytes.size());
  REQUIRE(m.triangles.size() == 2);
  CHECK(m.triangles[1].b.x == doctest::Approx(2.0));
  CHECK(m.triangles[1].c.y == doctest::Approx(3.0));
  CHECK(m.triangles[1].a.z == doctest::Approx(1.0));
}

TEST_CASE("parse_binary_stl rejects malformed input") {
  const auto bytes = make_stl({{{0, 0, 0}, {1, 0, 0}, {0, 1, 0}}});
  CHECK_THROWS_AS((void)parse_binary_stl(bytes.data(), 40), std::runtime_error);
  CHECK_THROWS_AS((void)parse_binary_stl(bytes.data(), bytes.size() - 1), std::runtime_error);
  CHECK_THROWS_AS((void)parse_binary_stl(nullptr, 100), std::runtime_error);
  const std::string ascii = "solid x\nendsolid x\n";
  CHECK_THROWS_AS((void)parse_binary_stl(ascii.data(), ascii.size()), std::runtime_error);
}

TEST_CASE("shipped low-poly skeleton meshes load and fit the body") {
  const std::string dir = std::string(LOCOMORA_SOURCE_DIR) + "/assets/models/skeleton/lowpoly/";
  const char* names[kNumSegments] = {"pelvis",      "trunk",       "head",
                                     "thigh_left",  "shank_left",  "foot_left",
                                     "thigh_right", "shank_right", "foot_right"};
  std::size_t total = 0;
  for (std::size_t i = 0; i < kNumSegments; ++i) {
    CHECK(std::string(names[i]) == segment_name(static_cast<Segment>(i)));
    std::ifstream f(dir + names[i] + ".stl", std::ios::binary);
    REQUIRE_MESSAGE(f.good(), names[i]);
    const std::vector<char> bytes((std::istreambuf_iterator<char>(f)),
                                  std::istreambuf_iterator<char>());
    const Mesh m = parse_binary_stl(bytes.data(), bytes.size());
    CHECK(m.triangles.size() > 100);
    total += m.triangles.size();
  }
  CHECK(total < 15000);
}

TEST_CASE("project_mesh places a triangle and shades it by facing") {
  Camera cam;
  cam.azimuth_deg = 0.0;
  cam.elevation_deg = 0.0;  // camera on +x looking toward -x
  const SegmentPose pose{cam.target, {}};
  Mesh facing;  // in the y-z plane, normal along +x, towards the camera
  facing.triangles.push_back({{0, 0, 0}, {0, 0.2, 0}, {0, 0, 0.2}});
  Mesh edge_on;  // in the x-z plane, normal along y
  edge_on.triangles.push_back({{0, 0, 0}, {0.2, 0, 0}, {0, 0, 0.2}});
  std::vector<ShadedTriangle> a, b;
  project_mesh(facing, pose, 1.0, Segment::Trunk, cam, 800, 600, a);
  project_mesh(edge_on, pose, 1.0, Segment::Trunk, cam, 800, 600, b);
  REQUIRE(a.size() == 1);
  REQUIRE(b.size() == 1);
  CHECK(a[0].shade == doctest::Approx(1.0).epsilon(1e-3));  // centroid is slightly off-axis
  CHECK(b[0].shade < 0.35);
  CHECK(a[0].x[0] == doctest::Approx(400.0).epsilon(1e-6));
  CHECK(a[0].depth == doctest::Approx(cam.distance_m).epsilon(1e-6));
}

TEST_CASE("project_mesh scales about the segment origin and drops triangles behind the camera") {
  Camera cam;
  const SegmentPose pose{cam.target, {}};
  Mesh m;
  m.triangles.push_back({{0, 0, 0}, {0, 0.1, 0}, {0, 0, 0.1}});
  std::vector<ShadedTriangle> small, big;
  project_mesh(m, pose, 1.0, Segment::Head, cam, 800, 600, small);
  project_mesh(m, pose, 2.0, Segment::Head, cam, 800, 600, big);
  REQUIRE(small.size() == 1);
  REQUIRE(big.size() == 1);
  const double w1 =
      std::abs(small[0].x[1] - small[0].x[0]) + std::abs(small[0].y[2] - small[0].y[0]);
  const double w2 = std::abs(big[0].x[1] - big[0].x[0]) + std::abs(big[0].y[2] - big[0].y[0]);
  CHECK(w2 == doctest::Approx(2.0 * w1).epsilon(0.02));

  const SegmentPose behind{cam.position() + (cam.position() - cam.target), {}};
  std::vector<ShadedTriangle> none;
  project_mesh(m, behind, 1.0, Segment::Head, cam, 800, 600, none);
  CHECK(none.empty());
}

TEST_CASE("sort_far_to_near orders by depth") {
  std::vector<ShadedTriangle> t(3);
  t[0].depth = 2.0;
  t[1].depth = 5.0;
  t[2].depth = 3.0;
  sort_far_to_near(t);
  CHECK(t[0].depth == 5.0);
  CHECK(t[1].depth == 3.0);
  CHECK(t[2].depth == 2.0);
}

TEST_CASE("meshes placed by the walk keep the feet on the ground") {
  const std::string dir = std::string(LOCOMORA_SOURCE_DIR) + "/assets/models/skeleton/lowpoly/";
  SimulationConfig cfg = default_config();
  cfg.request.duration_s = 8.0;
  const WalkReplay r = simulate_walk_with_motion(cfg, 0);
  double lowest = 1e9;
  for (const char* name : {"foot_left", "foot_right"}) {
    std::ifstream f(dir + name + ".stl", std::ios::binary);
    const std::vector<char> bytes((std::istreambuf_iterator<char>(f)),
                                  std::istreambuf_iterator<char>());
    const Mesh m = parse_binary_stl(bytes.data(), bytes.size());
    const Segment seg = std::string(name) == "foot_left" ? Segment::FootLeft : Segment::FootRight;
    for (std::size_t i = 0; i < r.trajectory.size(); i += 50) {
      const SegmentPose& p = r.trajectory.pose(i, seg);
      for (const Triangle& t : m.triangles) {
        lowest = std::min(lowest, (p.position + rotate(p.orientation, t.a)).z);
      }
    }
  }
  CHECK(lowest > -0.02);
  CHECK(lowest < 0.02);
}
