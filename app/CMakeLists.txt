# SPDX-License-Identifier: MIT
include(GNUInstallDirs)

find_package(Qt6 6.4 REQUIRED COMPONENTS Widgets)
qt_standard_project_setup()

qt_add_executable(locomora-gui WIN32 MACOSX_BUNDLE
  main.cpp
  main_window.cpp
  main_window.hpp
  playback.hpp
  signal_plot.cpp
  signal_plot.hpp
  viewer_widget.cpp
  viewer_widget.hpp)

target_link_libraries(locomora-gui PRIVATE Locomora::core Qt6::Widgets)
locomora_set_warnings(locomora-gui LENIENT)

# "Locomora" would collide with the CLI "locomora" on case-insensitive file
# systems, so only the macOS bundle (Locomora.app, a directory) gets the nice name.
if(APPLE)
  set_target_properties(locomora-gui PROPERTIES OUTPUT_NAME "Locomora")
endif()

set_target_properties(locomora-gui PROPERTIES
  MACOSX_BUNDLE_BUNDLE_NAME "Locomora"
  MACOSX_BUNDLE_GUI_IDENTIFIER "io.github.eulercodes.locomora"
  MACOSX_BUNDLE_SHORT_VERSION_STRING "${PROJECT_VERSION}"
  MACOSX_BUNDLE_BUNDLE_VERSION "${PROJECT_VERSION}")

install(TARGETS locomora-gui
        RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
        BUNDLE DESTINATION .)

if(LOCOMORA_BUILD_TESTS)
  # Starts the app, builds and shows the main window, then quits. Uses Qt's
  # offscreen platform so it runs on machines without a display.
  add_test(NAME gui_smoke COMMAND locomora-gui --smoke-test)
  set_tests_properties(gui_smoke PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
    TIMEOUT 60)
endif()
