cmake_minimum_required(VERSION 3.16)
project(TokenIdHost LANGUAGES CXX)

option(TOKEN_ID_HOST_USE_PACKAGE "Consume the installed StyleCore package" OFF)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/bin")
if(TOKEN_ID_HOST_USE_PACKAGE)
    find_package(X76CStyleCore CONFIG REQUIRED)
    set(testName TokenId.InstalledHost)
else()
    add_subdirectory("${CMAKE_CURRENT_SOURCE_DIR}/../../.." stylecore)
    set(testName TokenId.SourceHost)
endif()

add_executable(TokenIdHost main.cpp)
target_link_libraries(TokenIdHost PRIVATE X76C::StyleCore)
if(MSVC)
    target_compile_options(TokenIdHost PRIVATE /utf-8)
endif()

# 每个头文件独占一个翻译单元，避免前一个头文件补齐了遗漏的依赖。
foreach(header IN ITEMS StyleCoreExport TokenId)
    set(source "${CMAKE_CURRENT_BINARY_DIR}/Check${header}.cpp")
    file(GENERATE OUTPUT "${source}" CONTENT "#include <x76c/style/${header}.h>\n")
    target_sources(TokenIdHost PRIVATE "${source}")
endforeach()

enable_testing()
add_test(NAME ${testName} COMMAND TokenIdHost)
