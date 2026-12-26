// SPDX-License-Identifier: Apache-2.0
#include <pybind11/numpy.h>
#include <pybind11/pybind11.h>
#include <pybind11/stl.h>

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "locomora/backend.hpp"
#include "locomora/config.hpp"
#include "locomora/dataset.hpp"
#include "locomora/rng.hpp"
#include "locomora/simulation.hpp"
#include "locomora/version.hpp"

namespace py = pybind11;

namespace {

py::array_t<double> to_array(const std::vector<locomora::Vec3>& v) {
  py::array_t<double> a({static_cast<py::ssize_t>(v.size()), static_cast<py::ssize_t>(3)});
  auto r = a.mutable_unchecked<2>();
  for (py::ssize_t i = 0; i < r.shape(0); ++i) {
    const auto& p = v[static_cast<std::size_t>(i)];
    r(i, 0) = p.x;
    r(i, 1) = p.y;
    r(i, 2) = p.z;
  }
  return a;
}

py::dict simulate_walk_dict(const std::string& config_json, int walk_index) {
  const locomora::SimulationConfig cfg = locomora::parse_config(config_json);
  locomora::WalkRecording rec;
  {
    py::gil_scoped_release release;
    rec = locomora::simulate_walk(cfg, walk_index);
  }
  py::dict out;
  out["walk"] = rec.index;
  const auto& d = rec.diagnostics;
  py::dict diag;
  diag["stride_time_mean_s"] = d.stride_time_mean_s;
  diag["stride_time_cv"] = d.stride_time_cv;
  diag["stride_count"] = d.stride_count;
  diag["mean_speed_mps"] = d.mean_speed_mps;
  diag["contact_slip_speed_mps"] = d.contact_slip_speed_mps;
  diag["pelvis_vertical_range_m"] = d.pelvis_vertical_range_m;
  diag["min_swing_clearance_m"] = d.min_swing_clearance_m;
  diag["ik_clamped_fraction"] = d.ik_clamped_fraction;
  out["diagnostics"] = diag;
  py::dict sensors;
  for (const auto& s : rec.sensors) {
    py::dict e;
    e["segment"] = std::string(locomora::segment_name(s.mount.segment));
    e["rate_hz"] = s.imu.rate_hz;
    py::array_t<double> t(static_cast<py::ssize_t>(s.imu.size()));
    auto tr = t.mutable_unchecked<1>();
    for (py::ssize_t i = 0; i < tr.shape(0); ++i) {
      tr(i) = static_cast<double>(i) / s.imu.rate_hz;
    }
    e["t"] = t;
    e["accel"] = to_array(s.imu.accel);
    e["gyro"] = to_array(s.imu.gyro);
    sensors[py::str(s.mount.name)] = e;
  }
  out["sensors"] = sensors;
  return out;
}

}  // namespace

PYBIND11_MODULE(_locomora, m) {
  m.doc() = "Locomora: synthetic gait and wearable-sensor simulation (native core)";

  m.attr("__version__") = std::string(locomora::kVersion);

  py::class_<locomora::Rng>(m, "Rng",
                            "Deterministic PCG32 generator, identical to the C++ core and CLI.")
      .def(py::init<std::uint64_t, std::uint64_t>(), py::arg("seed"), py::arg("stream") = 0)
      .def("next_u32", &locomora::Rng::next_u32)
      .def("below", &locomora::Rng::below, py::arg("bound"))
      .def("uniform", py::overload_cast<>(&locomora::Rng::uniform))
      .def("uniform", py::overload_cast<double, double>(&locomora::Rng::uniform), py::arg("lo"),
           py::arg("hi"))
      .def("normal", &locomora::Rng::normal, py::arg("mean") = 0.0, py::arg("stddev") = 1.0)
      .def("split", &locomora::Rng::split, py::arg("id"))
      .def_property_readonly("seed", &locomora::Rng::seed)
      .def_property_readonly("stream", &locomora::Rng::stream);

  py::register_exception_translator([](std::exception_ptr p) {
    try {
      if (p) std::rethrow_exception(p);
    } catch (const locomora::ConfigError& e) {
      PyErr_SetString(PyExc_ValueError, e.what());
    }
  });

  m.def(
      "default_config_json", [] { return locomora::config_to_json(locomora::default_config()); },
      "A complete example configuration as a JSON string.");
  m.def("simulate_walk", &simulate_walk_dict, py::arg("config_json"), py::arg("walk_index") = 0,
        "Simulate one walk of a JSON configuration. Returns a dict with per-sensor numpy arrays\n"
        "('t', 'accel' and 'gyro' of shape (N, 3)) and the walk diagnostics. Raises ValueError\n"
        "for an invalid configuration.");
  m.def(
      "run",
      [](const std::string& config_json, const std::string& out_dir, bool overwrite) {
        const locomora::SimulationConfig cfg = locomora::parse_config(config_json);
        py::gil_scoped_release release;
        locomora::run_to_directory(cfg, out_dir, overwrite);
      },
      py::arg("config_json"), py::arg("out_dir"), py::arg("overwrite") = false,
      "Simulate every walk of a JSON configuration and write the dataset to a directory.");

  m.def(
      "list_backends", [] { return locomora::BackendRegistry::instance().ids(); },
      "Ids of the registered motion backends.");
}
