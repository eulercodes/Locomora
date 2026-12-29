# SPDX-License-Identifier: MIT
add_executable(locomora_tests
  test_main.cpp
  test_rng.cpp
  test_math.cpp
  test_spline.cpp
  test_skeleton.cpp
  test_kinematic.cpp
  test_imu.cpp
  test_config.cpp
  test_simulation.cpp
  test_scene.cpp
  test_mesh.cpp
  test_backend.cpp
  test_version.cpp)
target_include_directories(locomora_tests SYSTEM PRIVATE ${PROJECT_SOURCE_DIR}/third_party/doctest)
target_link_libraries(locomora_tests PRIVATE Locomora::core)
target_compile_definitions(locomora_tests PRIVATE LOCOMORA_SOURCE_DIR="${PROJECT_SOURCE_DIR}")
locomora_set_warnings(locomora_tests)

add_test(NAME locomora_unit_tests COMMAND locomora_tests)

if(TARGET locomora)
  # The CLI prints the reference PCG32 sequence; compare against known values.
  add_test(NAME cli_rng_reference COMMAND locomora rng --seed 42 --stream 54 --count 6)
  set_tests_properties(cli_rng_reference PROPERTIES
    PASS_REGULAR_EXPRESSION "0xa15c02b7.*0x7b47f409.*0xba1d3330.*0x83d2f293.*0xbfa4784b.*0xcbed606e")
  add_test(NAME cli_version COMMAND locomora --version)
  set_tests_properties(cli_version PROPERTIES
    PASS_REGULAR_EXPRESSION "^${PROJECT_VERSION}")
  add_test(NAME cli_unknown_command COMMAND locomora definitely-not-a-command)
  set_tests_properties(cli_unknown_command PROPERTIES WILL_FAIL TRUE)
  add_test(NAME cli_example_config COMMAND locomora example-config)
  set_tests_properties(cli_example_config PROPERTIES
    PASS_REGULAR_EXPRESSION "\"backend\": \"kinematic\".*\"sternum\"")
  add_test(NAME cli_run_bad_config COMMAND locomora run does-not-exist.json --out locomora_unused)
  set_tests_properties(cli_run_bad_config PROPERTIES WILL_FAIL TRUE)
endif()
