// SPDX-License-Identifier: Apache-2.0
#include <pybind11/pybind11.h>
#include <pybind11/stl.h>

#include <cstdint>
#include <string>

#include "locomora/backend.hpp"
#include "locomora/rng.hpp"
#include "locomora/version.hpp"

namespace py = pybind11;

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

  m.def(
      "list_backends", [] { return locomora::BackendRegistry::instance().ids(); },
      "Ids of the registered motion backends.");
}
