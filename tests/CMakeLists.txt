#
# Copyright (c) 2015-2026 Alex Spataru <alex_spataru@outlook.com>
#
# SPDX-License-Identifier: MIT
#

find_package(Qt6 REQUIRED COMPONENTS Test)

add_executable(tst_qjoysticks tst_qjoysticks.cpp)
target_link_libraries(tst_qjoysticks PRIVATE QJoysticks Qt6::Test)

if(QJOYSTICKS_SDL)
    target_compile_definitions(tst_qjoysticks PRIVATE QJOYSTICKS_TEST_SDL)
endif()

add_test(NAME tst_qjoysticks COMMAND tst_qjoysticks)

# A shared QJoysticks has to be found next to the test on Windows.
if(WIN32 AND QJOYSTICKS_BUILD_SHARED)
    set_target_properties(tst_qjoysticks PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY $<TARGET_FILE_DIR:QJoysticks>)
endif()
