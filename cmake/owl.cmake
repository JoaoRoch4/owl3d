# SPDX-License-Identifier: BSD-3-Clause

# The user's own library, owl-stl, compiled from its source: Owl.Style and
# Owl.Controls (the OwlView's windows and controls, src/external/qt/ui) and
# owl::gl (OpenGL ES, src/external/vkl, which takes the vkg from
# Upper-Level-Vulkan). To move the app to another commit, change OWL_COMMIT.
# Checkouts of your own instead:
#   -DFETCHCONTENT_SOURCE_DIR_OWLSTL=<owl-stl>
#   -DFETCHCONTENT_SOURCE_DIR_VKL=<Upper-Level-Vulkan>
set(OWL_COMMIT "d814f3e2f807f009da82d5d21956b3fb3cd4f9d5")

include(FetchContent)

# The textures are KTX2 files, in ASTC 8x8 (the user, 2026-12-26: "Usa 8x8"):
# owl::gl reads them with Khronos's libktx, compiled with the app. The part
# that only reads is enough for it; the tools write too.
set(KTX_COMMIT "4d6fc70eaf62ad0558e63e8d97eb9766118327a6") # v4.4.2
block()
    set(BUILD_SHARED_LIBS OFF)
    foreach(part IN ITEMS TESTS TOOLS VK_UPLOAD GL_UPLOAD ETC_UNPACK)
        set(KTX_FEATURE_${part} OFF)
    endforeach()
    set(KTX_FEATURE_LOADTEST_APPS OFF CACHE STRING "libktx: only the library" FORCE)
    FetchContent_Declare(Ktx
        GIT_REPOSITORY https://github.com/KhronosGroup/KTX-Software.git
        GIT_TAG ${KTX_COMMIT}
        GIT_SHALLOW TRUE
        GIT_SUBMODULES ""
        EXCLUDE_FROM_ALL
        SYSTEM
        OVERRIDE_FIND_PACKAGE)
    FetchContent_MakeAvailable(Ktx)
endblock()
# The name its package gives it: owl::gl and owl::texture link that one.
if(OWL3D_TOOLS)
    add_library(KTX::ktx ALIAS ktx)
else()
    add_library(KTX::ktx ALIAS ktx_read)
endif()

set(OWL_GLESK OFF CACHE BOOL "owl-stl: the GL context is Qt's" FORCE)
foreach(part IN ITEMS QT QT_UI VKL)
    set(OWL_${part} ON CACHE BOOL "owl-stl, for the app" FORCE)
endforeach()
set(VKL_KTX ON CACHE BOOL "owl::gl reads KTX2 files" FORCE)
# What only the tools need (tools/assets): pictures read by libjpeg and
# libpng, ASTC written, and Slang's shaders made OpenGL ES's.
foreach(part IN ITEMS IMAGE TEXTURE VK VKC)
    set(OWL_${part} ${OWL3D_TOOLS} CACHE BOOL "owl-stl, for the tools" FORCE)
endforeach()
foreach(format IN ITEMS GIF WEBP AVIF JXL RAW SVG)
    set(OWL_IMAGE_${format} OFF CACHE BOOL "owl-stl: no such picture here" FORCE)
endforeach()
# What the pictures come in, where there is one (the user, 2026-12-26: "é para
# usar EXR"): the machine's OpenEXR.
set(OWL_IMAGE_EXR ${OWL3D_TOOLS} CACHE BOOL "owl-stl, for the tools" FORCE)
# owl-stl keeps the commit of its vkl in the cache: without this, a build
# folder from before would go on with the old one.
unset(OWL_VKL_COMMIT CACHE)
FetchContent_Declare(owlstl
    GIT_REPOSITORY https://github.com/JoaoRoch4/owl-stl.git
    GIT_TAG ${OWL_COMMIT}
    EXCLUDE_FROM_ALL)
FetchContent_MakeAvailable(owlstl)
