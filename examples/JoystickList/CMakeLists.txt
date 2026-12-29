#
# Copyright (c) 2015-2026 Alex Spataru <alex_spataru@outlook.com>
#
# SPDX-License-Identifier: MIT
#

#---------------------------------------------------------------------------------------------------
# JoystickList example
#---------------------------------------------------------------------------------------------------
#
# A QML window that shows the selected joystick the way the library sees it. It is a QApplication
# (Qt Widgets) for the Fusion style and its dark palette. AUTORCC compiles qml.qrc, which embeds
# main.qml in the executable.
#
#---------------------------------------------------------------------------------------------------

set(CMAKE_AUTORCC ON)

find_package(Qt6 REQUIRED COMPONENTS Gui Qml Quick Widgets)

add_executable(JoystickList
  main.cpp
  qml.qrc
)

target_link_libraries(JoystickList PRIVATE
  QJoysticks
  Qt6::Gui
  Qt6::Qml
  Qt6::Quick
  Qt6::Widgets
)
