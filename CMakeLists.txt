cmake_minimum_required(VERSION 3.16)
project(X76CStyleCore VERSION 0.1.0 LANGUAGES CXX)

option(X76C_STYLECORE_BUILD_SHARED "Build StyleCore as a shared library" ON)
option(X76C_STYLECORE_BUILD_WIDGETS "Build the Widgets adapter" OFF)
option(X76C_STYLECORE_BUILD_EXAMPLES "Build the StyleCore examples" OFF)
option(X76C_STYLECORE_BUILD_TESTS "Build the StyleCore tests" OFF)

# 只为本目录的目标启用 UTF-8，不向使用方传递编译选项。
if(MSVC)
    add_compile_options(/utf-8)
endif()

include("${PROJECT_SOURCE_DIR}/cmake/X76CStyleCoreQt.cmake")
x76c_stylecore_qt_arguments("")
if(X76CStyleCore_QtError)
    message(FATAL_ERROR "${X76CStyleCore_QtError}")
endif()
find_package(${X76CStyleCore_QtArguments} REQUIRED)

add_subdirectory(src/core)
if(X76C_STYLECORE_BUILD_WIDGETS)
    find_package(Qt${X76CStyleCore_QtMajor} CONFIG REQUIRED COMPONENTS Widgets)
    add_subdirectory(src/widgets)
endif()

if(X76C_STYLECORE_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests/core)
    if(X76C_STYLECORE_BUILD_WIDGETS)
        add_subdirectory(tests/widgets)
    endif()
endif()

if(X76C_STYLECORE_BUILD_EXAMPLES)
    add_subdirectory(examples)
endif()
