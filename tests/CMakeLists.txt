# SPDX-License-Identifier: BSD-3-Clause

find_package(Qt6 REQUIRED COMPONENTS Test)

foreach(name IN ITEMS cubeworld environment model scene)
    qt_add_executable(tst_${name} tst_${name}.cpp)
    owl3d_program(tst_${name})
    target_link_libraries(tst_${name} PRIVATE Qt6::Test)
    add_test(NAME ${name} COMMAND tst_${name})
endforeach()
qt_add_executable(tst_str tst_str.cpp)
target_link_libraries(tst_str PRIVATE owl::owl owl::qt-core Qt6::Test)
add_test(NAME str COMMAND tst_str)
# What makes the models and the textures, owl-stl's: its tests are where it is
# used.
if(OWL3D_TOOLS)
    foreach(name IN ITEMS assets exr)
        qt_add_executable(tst_${name} tst_${name}.cpp)
        target_link_libraries(tst_${name} PRIVATE owl::bake Qt6::Test)
        add_test(NAME ${name} COMMAND tst_${name})
    endforeach()
endif()
target_compile_definitions(tst_environment PRIVATE
    DEMO_TEXTURES="${PROJECT_SOURCE_DIR}/textures")
# It draws: on a screen (xvfb-run) with its OpenGL.
set_tests_properties(scene PROPERTIES TIMEOUT 180)
