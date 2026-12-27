cmake_minimum_required(VERSION 3.16)
project(TokenIdHost LANGUAGES CXX)

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/bin")
add_subdirectory("${CMAKE_CURRENT_SOURCE_DIR}/../../.." stylecore)
add_executable(TokenIdHost main.cpp)
target_link_libraries(TokenIdHost PRIVATE X76C::StyleCore)
if(MSVC)
    target_compile_options(TokenIdHost PRIVATE /utf-8)
endif()

enable_testing()
add_test(NAME TokenId.SourceHost COMMAND TokenIdHost)
