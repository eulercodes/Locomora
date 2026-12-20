# SPDX-License-Identifier: Apache-2.0
include(GNUInstallDirs)

add_executable(locomora main.cpp)
target_link_libraries(locomora PRIVATE Locomora::core)
locomora_set_warnings(locomora)

install(TARGETS locomora RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
