#
# Copyright (c) 2015-2026 Alex Spataru <alex_spataru@outlook.com>
#
# SPDX-License-Identifier: MIT
#

#---------------------------------------------------------------------------------------------------
# Unit tests
#---------------------------------------------------------------------------------------------------
#
# One Qt Test executable, run by ctest. It drives QJoysticks through the scripted backend and needs
# no joystick and no display. The one case that uses QSettings points it at a temporary directory.
#
# QJOYSTICKS_TEST_SDL:
#   Tells the suite that the SDL backend was built, so the cases that start it or read its names
#   run instead of skipping themselves.
#
# QJOYSTICKS_TEST_VIRTUAL_JOYSTICK:
#   The same for the keyboard joystick. Its case sends key events, which is why Qt Gui is linked.
#
# RUNTIME_OUTPUT_DIRECTORY (Windows, shared library):
#   Windows has no rpath: the test only finds QJoysticks.dll when both sit in the same directory.
#
#---------------------------------------------------------------------------------------------------

find_package(Qt6 REQUIRED COMPONENTS Test)

add_executable(tst_qjoysticks tst_qjoysticks.cpp)
target_link_libraries(tst_qjoysticks PRIVATE QJoysticks Qt6::Test)

if(QJOYSTICKS_SDL)
  target_compile_definitions(tst_qjoysticks PRIVATE QJOYSTICKS_TEST_SDL)
endif()

if(QJOYSTICKS_VIRTUAL_JOYSTICK)
  find_package(Qt6 REQUIRED COMPONENTS Gui)
  target_compile_definitions(tst_qjoysticks PRIVATE QJOYSTICKS_TEST_VIRTUAL_JOYSTICK)
  target_link_libraries(tst_qjoysticks PRIVATE Qt6::Gui)
endif()

if(WIN32 AND QJOYSTICKS_BUILD_SHARED)
  set_target_properties(tst_qjoysticks PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY $<TARGET_FILE_DIR:QJoysticks>
  )
endif()

add_test(NAME tst_qjoysticks COMMAND tst_qjoysticks)
