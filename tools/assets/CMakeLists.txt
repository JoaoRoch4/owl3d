# SPDX-License-Identifier: BSD-3-Clause

# With OWL3D_TOOLS: what makes the files the app carries, which are committed.
# How: README.md.

# Only the textures, with neither Qt nor the shaders' compilers.
add_executable(owl3d-textures textures.cpp pictures.cpp)
target_link_libraries(owl3d-textures PRIVATE owl::image owl::texture)

# The models, with their textures, and the shaders.
qt_add_executable(owl3d-assets main.cpp bake.cpp gltf.cpp pictures.cpp
    ${PROJECT_SOURCE_DIR}/src/model.cpp ${PROJECT_SOURCE_DIR}/src/solid.cpp)
target_include_directories(owl3d-assets PRIVATE ${PROJECT_SOURCE_DIR}/src)
target_link_libraries(owl3d-assets PRIVATE Qt6::Core Qt6::Gui owl::image
    owl::texture owl::pbr-gl vkl::vkc)
# What shaders/slang imports: Upper-Level-Vulkan's own.
get_target_property(vkl_source vkg SOURCE_DIR)
target_compile_definitions(owl3d-assets PRIVATE
    PBR_SHADERS="${vkl_source}/shaders/pbr")

foreach(tool IN ITEMS owl3d-textures owl3d-assets)
    target_compile_options(${tool} PRIVATE -Wall -Wextra)
endforeach()
