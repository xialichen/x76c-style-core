cmake_minimum_required(VERSION 3.16)
project(FirstJoint LANGUAGES CXX)

# 只消费已安装的完整包。复用路径 C 的业务代码，不编译其入口，也不从源码构建库。
find_package(X76CStyleCore CONFIG REQUIRED COMPONENTS Widgets)
set(exampleDir "${CMAKE_CURRENT_SOURCE_DIR}/../../../examples/StylePreviewHost")
add_executable(FirstJoint
    main.cpp
    "${exampleDir}/FillStyle.cpp"
    "${exampleDir}/OutlineStyle.cpp"
    "${exampleDir}/PreviewAppearance.cpp"
    "${exampleDir}/PreviewSequence.cpp")
target_include_directories(FirstJoint PRIVATE
    "${exampleDir}"
    "${CMAKE_CURRENT_SOURCE_DIR}/../../../examples/BusinessStyleHost")
target_compile_features(FirstJoint PRIVATE cxx_std_17)
target_link_libraries(FirstJoint PRIVATE X76C::StyleWidgets)
if(MSVC)
    target_compile_options(FirstJoint PRIVATE /utf-8)
endif()

enable_testing()
add_test(NAME FirstJoint.AllEight COMMAND FirstJoint)
set_tests_properties(FirstJoint.AllEight PROPERTIES TIMEOUT 60)
