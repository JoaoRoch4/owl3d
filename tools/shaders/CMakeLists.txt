# SPDX-License-Identifier: BSD-3-Clause

# With OWL3D_SHADERS: shaders/slang made shaders/skins.*.gles, which are
# committed. How: README.md.
add_executable(owl3d-shaders main.cpp)
target_link_libraries(owl3d-shaders PRIVATE vkl::vkc)
target_compile_options(owl3d-shaders PRIVATE -Wall -Wextra)
# What shaders/slang imports: Upper-Level-Vulkan's own.
get_target_property(vkl_source vkg SOURCE_DIR)
target_compile_definitions(owl3d-shaders PRIVATE
    PBR_SHADERS="${vkl_source}/shaders/pbr")
