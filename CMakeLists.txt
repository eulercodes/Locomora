# SPDX-License-Identifier: Apache-2.0
cmake_minimum_required(VERSION 3.21)

# NOTE: keep the version on this exact line; pyproject.toml reads it with a regex.
project(Locomora VERSION 0.2.0
        DESCRIPTION "Synthetic gait and wearable-sensor simulation for research"
        HOMEPAGE_URL "https://github.com/eulercodes/Locomora"
        LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(LOCOMORA_BUILD_CLI "Build the headless command-line tool" ON)
option(LOCOMORA_BUILD_APP "Build the Qt desktop application (needs Qt 6.4+)" ON)
option(LOCOMORA_BUILD_PYTHON "Build the Python bindings (needs pybind11)" OFF)
option(LOCOMORA_BUILD_TESTS "Build the unit tests" ON)
option(LOCOMORA_WARNINGS_AS_ERRORS "Treat compiler warnings as errors (core, CLI, tests, bindings)" OFF)

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")
include(GNUInstallDirs)
include(LocomoraWarnings)

if(LOCOMORA_BUILD_TESTS)
  enable_testing()
endif()

add_subdirectory(core)

if(LOCOMORA_BUILD_CLI)
  add_subdirectory(cli)
endif()

if(LOCOMORA_BUILD_APP)
  add_subdirectory(app)
endif()

if(LOCOMORA_BUILD_PYTHON)
  add_subdirectory(python)
endif()

if(LOCOMORA_BUILD_TESTS)
  add_subdirectory(tests)
endif()

install(FILES LICENSE NOTICE README.md DESTINATION ${CMAKE_INSTALL_DOCDIR}
        OPTIONAL)
