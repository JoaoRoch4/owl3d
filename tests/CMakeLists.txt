# SPDX-License-Identifier: BSD-3-Clause

find_package(Qt6 REQUIRED COMPONENTS Test)

foreach(name IN ITEMS cubeworld environment model scene)
    qt_add_executable(tst_${name} tst_${name}.cpp)
    owl3d_program(tst_${name})
    target_link_libraries(tst_${name} PRIVATE Qt6::Test)
    add_test(NAME ${name} COMMAND tst_${name})
endforeach()
# What tools/assets reads and bakes needs nothing of OWL3D_TOOLS'.
set(assets ${PROJECT_SOURCE_DIR}/tools/assets)
qt_add_executable(tst_assets tst_assets.cpp ${assets}/bake.cpp
    ${assets}/gltf.cpp)
target_include_directories(tst_assets PRIVATE ${assets})
target_link_libraries(tst_assets PRIVATE owl3d_scene Qt6::Test)
add_test(NAME assets COMMAND tst_assets)
# The pictures it reads and writes are owl::image's, which only it has.
if(OWL3D_TOOLS)
    qt_add_executable(tst_exr tst_exr.cpp)
    target_link_libraries(tst_exr PRIVATE owl::image owl::texture Qt6::Test)
    add_test(NAME exr COMMAND tst_exr)
endif()
target_compile_definitions(tst_environment PRIVATE
    DEMO_TEXTURES="${PROJECT_SOURCE_DIR}/textures")
# It draws: on a screen (xvfb-run) with its OpenGL.
set_tests_properties(scene PROPERTIES TIMEOUT 180)
