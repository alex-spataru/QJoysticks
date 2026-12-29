#
# Copyright (c) 2015-2026 Alex Spataru <alex_spataru@outlook.com>
#
# SPDX-License-Identifier: MIT
#

#---------------------------------------------------------------------------------------------------
# Unit tests
#---------------------------------------------------------------------------------------------------
#
# tst_qjoysticks is the Qt Test executable that every build has. It drives QJoysticks through the
# scripted backend and needs no joystick and no display. The cases that use QSettings point it at
# a temporary directory first.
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

#---------------------------------------------------------------------------------------------------
# SDL backend tests
#---------------------------------------------------------------------------------------------------
#
# tst_sdl_joysticks is built only with the SDL backend. It plugs devices into SDL's virtual
# joystick driver and reads them back from QJoysticks, so hot-plug and the two layouts are tested
# with no hardware. It skips itself where SDL cannot start or has no virtual joystick driver.
#
# Sources instead of the library:
#   The test and the backend have to share one SDL3. A shared QJoysticks keeps its SDL3 to itself
#   (hidden on Linux, not exported on Windows), so a test linked to it would bring a second SDL3
#   and attach devices the library never sees. Compiling the public class and the SDL backend
#   into the test, next to SDL3::SDL3, gives one SDL3 in every kind of build.
#
# QJOYSTICKS_STATIC and QJOYSTICKS_SDL:
#   The defines those sources get in a static build of the library: no dllimport on the classes,
#   and the SDL backend behind the default constructor. The keyboard joystick is left out.
#
#---------------------------------------------------------------------------------------------------

if(QJOYSTICKS_SDL)
  add_executable(tst_sdl_joysticks
    tst_sdl_joysticks.cpp
    ${PROJECT_SOURCE_DIR}/src/QJoysticks.h
    ${PROJECT_SOURCE_DIR}/src/QJoysticks.cpp
    ${PROJECT_SOURCE_DIR}/src/QJoysticks/JoysticksCommon.h
    ${PROJECT_SOURCE_DIR}/src/QJoysticks/JoystickBackend.h
    ${PROJECT_SOURCE_DIR}/src/QJoysticks/JoystickBackend.cpp
    ${PROJECT_SOURCE_DIR}/src/QJoysticks/SDL_Joysticks.h
    ${PROJECT_SOURCE_DIR}/src/QJoysticks/SDL_Joysticks.cpp
  )

  target_include_directories(tst_sdl_joysticks PRIVATE ${PROJECT_SOURCE_DIR}/src)
  target_compile_definitions(tst_sdl_joysticks PRIVATE QJOYSTICKS_STATIC QJOYSTICKS_SDL)
  target_link_libraries(tst_sdl_joysticks PRIVATE Qt6::Core Qt6::Test SDL3::SDL3)

  add_test(NAME tst_sdl_joysticks COMMAND tst_sdl_joysticks)
endif()
