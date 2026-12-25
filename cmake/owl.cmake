# SPDX-License-Identifier: BSD-3-Clause

# The user's own library, owl-stl, compiled from its source: Owl.Style and
# Owl.Controls (the OwlView's windows and controls, src/external/qt/ui) and
# owl::gl (OpenGL ES, src/external/vkl, which takes the vkg from
# Upper-Level-Vulkan). To move the app to another commit, change OWL_COMMIT.
# Checkouts of your own instead:
#   -DFETCHCONTENT_SOURCE_DIR_OWLSTL=<owl-stl>
#   -DFETCHCONTENT_SOURCE_DIR_VKL=<Upper-Level-Vulkan>
set(OWL_COMMIT "fe0c1a8799b87f1458866705b536ace6db980c00")

set(OWL_VK OFF CACHE BOOL "owl-stl: no Vulkan here" FORCE)
set(OWL_GLESK OFF CACHE BOOL "owl-stl: the GL context is Qt's" FORCE)
foreach(part IN ITEMS QT QT_UI VKL)
    set(OWL_${part} ON CACHE BOOL "owl-stl, for the app" FORCE)
endforeach()
include(FetchContent)
FetchContent_Declare(owlstl
    GIT_REPOSITORY https://github.com/JoaoRoch4/owl-stl.git
    GIT_TAG ${OWL_COMMIT}
    EXCLUDE_FROM_ALL)
FetchContent_MakeAvailable(owlstl)
