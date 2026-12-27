#
# Copyright (c) 2015-2026 Alex Spataru <alex_spataru@outlook.com>
#
# SPDX-License-Identifier: MIT
#

set(CMAKE_AUTORCC ON)

find_package(Qt6 REQUIRED COMPONENTS Gui Qml Quick Widgets)

add_executable(JoystickList main.cpp qml.qrc)
target_link_libraries(JoystickList PRIVATE QJoysticks Qt6::Gui Qt6::Qml Qt6::Quick Qt6::Widgets)
