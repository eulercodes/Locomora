// SPDX-License-Identifier: Apache-2.0
#include <memory>
#include <string>

#include "doctest.h"
#include "locomora/backend.hpp"

namespace {

class DummyBackend final : public locomora::MotionBackend {
 public:
  [[nodiscard]] locomora::BackendInfo info() const override {
    return {"dummy", "Dummy backend", "Used only in tests", false};
  }
  [[nodiscard]] locomora::GeneratedWalk generate(const locomora::WalkRequest&,
                                                 const locomora::Rng&) const override {
    return {};
  }
};

std::unique_ptr<locomora::MotionBackend> make_dummy() { return std::make_unique<DummyBackend>(); }

}  // namespace

TEST_CASE("backend registry adds, lists and creates backends") {
  locomora::BackendRegistry registry;  // private instance, not the global one

  CHECK(registry.ids().empty());
  CHECK(registry.create("dummy") == nullptr);

  CHECK(registry.add("dummy", make_dummy));
  CHECK(registry.add("another", make_dummy));

  const auto ids = registry.ids();
  REQUIRE(ids.size() == 2U);
  CHECK(ids[0] == "another");  // sorted
  CHECK(ids[1] == "dummy");

  const auto backend = registry.create("dummy");
  REQUIRE(backend != nullptr);
  CHECK(backend->info().id == "dummy");
  CHECK_FALSE(backend->info().physics_based);
}

TEST_CASE("backend registry rejects invalid registrations") {
  locomora::BackendRegistry registry;
  CHECK(registry.add("dummy", make_dummy));
  CHECK_FALSE(registry.add("dummy", make_dummy));  // duplicate id
  CHECK_FALSE(registry.add("", make_dummy));       // empty id
  CHECK_FALSE(registry.add("null-factory", locomora::BackendRegistry::Factory{}));
  CHECK(registry.ids().size() == 1U);

  registry.clear();
  CHECK(registry.ids().empty());
}

TEST_CASE("the global registry is a single shared instance") {
  CHECK(&locomora::BackendRegistry::instance() == &locomora::BackendRegistry::instance());
}

TEST_CASE("the global registry contains the built-in kinematic backend") {
  const auto ids = locomora::BackendRegistry::instance().ids();
  REQUIRE(ids.size() == 1U);
  CHECK(ids[0] == "kinematic");
  const auto backend = locomora::BackendRegistry::instance().create("kinematic");
  REQUIRE(backend != nullptr);
  CHECK_FALSE(backend->info().physics_based);
}
