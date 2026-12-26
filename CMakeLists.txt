# SPDX-License-Identifier: BSD-3-Clause

# Owl 3D: the OwlView's OpenGL ES demo as an app of its own (the user,
# 2026-12-25: "cria um novo repo owl3d para criar um apk só pra isso").
cmake_minimum_required(VERSION 3.28)

# major.minor.patch: the APK's versionName, and its versionCode, which only
# grows (each APK installs over the last).
file(STRINGS VERSION owl3d_version LIMIT_COUNT 1)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS VERSION)
project(owl3d VERSION ${owl3d_version} LANGUAGES C CXX)
math(EXPR owl3d_code
    "${PROJECT_VERSION_MAJOR} * 1000000 + ${PROJECT_VERSION_MINOR} * 1000 + ${PROJECT_VERSION_PATCH}")

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Every one owl-stl's modules link too: found here, all of the build sees them.
find_package(Qt6 6.12 REQUIRED COMPONENTS Core Gui Qml Quick QuickControls2
    Svg ShaderTools LinguistTools)
if(ANDROID)
    find_package(Qt6 REQUIRED COMPONENTS CorePrivate)  # filepicker.cpp
endif()
find_package(ZLIB REQUIRED)  # The system's: Android has one too.
qt_standard_project_setup(REQUIRES 6.12)

option(OWL3D_TOOLS "owl-stl's owl-assets and owl-textures, which make the models and the textures, and their tests" OFF)
option(OWL3D_SHADERS "owl3d-shaders, which makes shaders/slang OpenGL ES's (tools/shaders); needs slangc" OFF)
include(cmake/owl.cmake)
set(QT_QML_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/qml")

# Everything but main(): the app and the tests link it.
qt_add_library(owl3d_scene STATIC)
qt_add_qml_module(owl3d_scene
    URI Owl3d
    VERSION 1.0
    OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/qml/Owl3d"
    QML_FILES qml/Main.qml qml/Scene.qml qml/SettingsWindow.qml
        qml/CreditsPage.qml
    RESOURCES qml/icons/sun.svg qml/icons/moon.svg qml/icons/cube.svg
        qml/icons/shapes.svg qml/icons/open.svg qml/icons/settings.svg
    SOURCES src/cubeview.cpp src/cubeview.h src/cubeworld.cpp src/cubeworld.h
        src/environment.cpp src/environment.h src/shape.cpp src/shape.h
        src/model.h src/drawparts.cpp src/drawparts.h
        src/modelpainter.cpp src/modelpainter.h
        src/scenefile.cpp src/scenefile.h src/ziparchive.cpp src/ziparchive.h
        src/filepicker.cpp src/filepicker.h
        src/apptabs.cpp src/apptabs.h src/appinfo.cpp src/appinfo.h
        src/keptlooks.cpp src/keptlooks.h src/quality.cpp src/quality.h
    DEPENDENCIES TARGET owl-qt-controls TARGET owl-qt-style)
target_include_directories(owl3d_scene PUBLIC src)
target_link_libraries(owl3d_scene
    PUBLIC Qt6::Core Qt6::Gui Qt6::Qml Qt6::Quick owl::gl owl::pbr-gl owl::model owl::owl
        owl::qt-controls owl::qt-style
    # The .zip a .blend comes in.
    PRIVATE ZLIB::ZLIB $<$<PLATFORM_ID:Android>:Qt6::CorePrivate>)
target_compile_options(owl3d_scene PRIVATE -Wall -Wextra)

file(GLOB shaders CONFIGURE_DEPENDS shaders/*.gles shaders/*.glsl)
qt_add_resources(owl3d_scene "shaders" PREFIX "/shaders" BASE shaders
    FILES ${shaders})
# What owl-assets makes (textures/README.md, models/README.md): the materials'
# textures, and the models with their own.
file(GLOB textures CONFIGURE_DEPENDS textures/*.ktx2)
qt_add_resources(owl3d_scene "demo" PREFIX "/demo" BASE textures
    FILES ${textures} textures/simons_town_rocks.hdr textures/golden_bay.hdr)
file(GLOB models CONFIGURE_DEPENDS models/*.owl3)
qt_add_resources(owl3d_scene "models" PREFIX "/demo" BASE models FILES ${models})

# owl3d_program(<target>): what a program with the scene links.
function(owl3d_program target)
    target_link_libraries(${target} PRIVATE owl3d_scene owl3d_sceneplugin)
    owl_link_ui(${target})
endfunction()

qt_add_executable(owl3d src/main.cpp)
owl3d_program(owl3d)
target_compile_definitions(owl3d PRIVATE OWL3D_VERSION="${PROJECT_VERSION}")
qt_add_translations(owl3d
    SOURCE_TARGETS owl3d_scene
    TS_FILES i18n/owl3d_pt_BR.ts
    LUPDATE_OPTIONS -locations none -no-obsolete
    RESOURCE_PREFIX /i18n)

if(ANDROID)
    # OWL3D_TEST_KEY: an APK that installs as it is, signed with this
    # machine's debug key. A package of its own, or it couldn't be updated by
    # the one signed with the release key, nor the other way around.
    option(OWL3D_TEST_KEY "An APK for tests, signed with the debug key" OFF)
    set(owl3d_package "com.rocha.owl3d")
    set(owl3d_name "Owl 3D")
    if(OWL3D_TEST_KEY)
        string(APPEND owl3d_package ".debug")
        string(APPEND owl3d_name " (debug)")
        # Gradle's debug kind, which signs. A variable: Qt reads no property.
        set(QT_ANDROID_DEPLOYMENT_TYPE DEBUG)
    endif()
    string(REGEX REPLACE "^android-" "" owl3d_min_sdk "${ANDROID_PLATFORM}")
    set_target_properties(owl3d PROPERTIES
        QT_ANDROID_PACKAGE_NAME "${owl3d_package}"
        QT_ANDROID_APP_NAME "${owl3d_name}"
        QT_ANDROID_APP_ICON "@mipmap/ic_launcher"
        QT_ANDROID_VERSION_NAME "${PROJECT_VERSION}"
        QT_ANDROID_VERSION_CODE "${owl3d_code}"
        QT_ANDROID_MIN_SDK_VERSION "${owl3d_min_sdk}"
        # The ones OwlView is built with; the cloud installs the same
        # (.github/workflows/build.yml).
        QT_ANDROID_COMPILE_SDK_VERSION "android-37.2"
        QT_ANDROID_SDK_BUILD_TOOLS_REVISION "37.0.0"
        QT_ANDROID_TARGET_SDK_VERSION 37
        QT_ANDROID_PACKAGE_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/android")
else()
    include(CTest)
    if(BUILD_TESTING)
        add_subdirectory(tests)
    endif()
    if(OWL3D_SHADERS)
        add_subdirectory(tools/shaders)
    endif()
endif()
