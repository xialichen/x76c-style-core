cmake_minimum_required(VERSION 3.16)
project(StylePreviewHost LANGUAGES CXX)

option(STYLE_PREVIEW_HOST_USE_PACKAGE "Consume the installed StyleCore package" OFF)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/bin")
set(hostStandard "${CMAKE_CXX_STANDARD}")
set(hostShared "${BUILD_SHARED_LIBS}")
# Qt Widgets 用于两个业务样式，不要求 StyleWidgets 或任何全局配色操作。
find_package(QT NAMES Qt6 Qt5 CONFIG REQUIRED COMPONENTS Widgets)
find_package(Qt${QT_VERSION_MAJOR} CONFIG REQUIRED COMPONENTS Widgets)
if(STYLE_PREVIEW_HOST_USE_PACKAGE)
    find_package(X76CStyleCore CONFIG REQUIRED)
    set(testName StylePreview.InstalledHost)
else()
    add_subdirectory("${CMAKE_CURRENT_SOURCE_DIR}/../../.." stylecore)
    set(testName StylePreview.SourceHost)
endif()
if(NOT "${hostStandard}" STREQUAL "${CMAKE_CXX_STANDARD}" OR NOT "${hostShared}" STREQUAL "${BUILD_SHARED_LIBS}")
    message(FATAL_ERROR "StyleCore changed host defaults")
endif()

set(exampleDir "${CMAKE_CURRENT_SOURCE_DIR}/../../../examples/${PROJECT_NAME}")
add_executable(StylePreviewHost
    "${exampleDir}/main.cpp"
    "${exampleDir}/PreviewAppearance.cpp"
    "${exampleDir}/PreviewSequence.cpp"
    "${exampleDir}/FillStyle.cpp"
    "${exampleDir}/OutlineStyle.cpp")
target_compile_features(StylePreviewHost PRIVATE cxx_std_17)
target_link_libraries(StylePreviewHost PRIVATE X76C::StyleCore Qt${QT_VERSION_MAJOR}::Widgets)
if(MSVC)
    target_compile_options(StylePreviewHost PRIVATE /utf-8)
endif()
enable_testing()
add_test(NAME ${testName} COMMAND StylePreviewHost)
set_tests_properties(${testName} PROPERTIES TIMEOUT 60)
