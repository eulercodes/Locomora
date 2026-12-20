# SPDX-License-Identifier: Apache-2.0
find_package(pybind11 CONFIG REQUIRED)

pybind11_add_module(_locomora src/module.cpp)
target_link_libraries(_locomora PRIVATE Locomora::core)
locomora_set_warnings(_locomora)

# Installed next to python/locomora/__init__.py when built through
# scikit-build-core (see pyproject.toml).
install(TARGETS _locomora LIBRARY DESTINATION locomora)
