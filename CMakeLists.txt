cmake_minimum_required(VERSION 3.16)
project(X76CStyleCore LANGUAGES CXX)

option(X76C_STYLECORE_BUILD_SHARED "Build StyleCore as a shared library" ON)
option(X76C_STYLECORE_BUILD_TESTS "Build the StyleCore tests" OFF)

# 只为本目录的目标启用 UTF-8，不向使用方传递编译选项。
if(MSVC)
    add_compile_options(/utf-8)
endif()

add_subdirectory(src/core)

if(X76C_STYLECORE_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests/core)
endif()
