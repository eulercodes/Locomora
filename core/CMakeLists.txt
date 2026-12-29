# SPDX-License-Identifier: MIT
include(GNUInstallDirs)

configure_file(include/locomora/version.hpp.in
               ${CMAKE_CURRENT_BINARY_DIR}/include/locomora/version.hpp @ONLY)

add_library(locomora_core STATIC
  src/rng.cpp
  src/spline.cpp
  src/skeleton.cpp
  src/kinematic.cpp
  src/imu.cpp
  src/config.cpp
  src/simulation.cpp
  src/scene.cpp
  src/mesh.cpp
  src/dataset.cpp
  src/backend.cpp)
add_library(Locomora::core ALIAS locomora_core)

target_include_directories(locomora_core PUBLIC
  $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
  $<BUILD_INTERFACE:${CMAKE_CURRENT_BINARY_DIR}/include>
  $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>)
target_compile_features(locomora_core PUBLIC cxx_std_20)
set_target_properties(locomora_core PROPERTIES POSITION_INDEPENDENT_CODE ON)
locomora_set_warnings(locomora_core)

install(DIRECTORY include/locomora DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
        FILES_MATCHING PATTERN "*.hpp")
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/include/locomora/version.hpp
        DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/locomora)

# Vendored single-header JSON parser (MIT); used only inside the core library sources.
target_include_directories(locomora_core SYSTEM PRIVATE ${PROJECT_SOURCE_DIR}/third_party)
