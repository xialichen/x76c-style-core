find_package(Threads REQUIRED)
add_executable(X76CPalettePreflightTest PalettePreflightTest.cpp)
target_link_libraries(X76CPalettePreflightTest PRIVATE X76C::StyleWidgets Threads::Threads)
if(WIN32 AND X76C_STYLECORE_BUILD_SHARED)
    set_target_properties(X76CPalettePreflightTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY "$<TARGET_FILE_DIR:X76CStyleCore>")
endif()
add_test(NAME Widgets.PalettePreflight COMMAND X76CPalettePreflightTest)

set(previewDir "${PROJECT_SOURCE_DIR}/examples/StylePreviewHost")
function(x76c_add_preview_test name)
    set(target "X76C${name}Test")
    add_executable(${target} "${name}Test.cpp" ${ARGN})
    target_include_directories(${target} PRIVATE "${previewDir}")
    target_link_libraries(${target} PRIVATE X76C::StyleCore Qt${X76CStyleCore_QtMajor}::Widgets)
    if(WIN32 AND X76C_STYLECORE_BUILD_SHARED)
        set_target_properties(${target} PROPERTIES RUNTIME_OUTPUT_DIRECTORY "$<TARGET_FILE_DIR:X76CStyleCore>")
    endif()
    add_test(NAME Widgets.${name} COMMAND ${target})
    set_tests_properties(Widgets.${name} PROPERTIES TIMEOUT 30)
endfunction()

x76c_add_preview_test(FillStyle "${previewDir}/FillStyle.cpp")
x76c_add_preview_test(OutlineStyle "${previewDir}/OutlineStyle.cpp")
# 用实际参加联合预览链接的对象文件检查调用边界，排除带有正对照的宿主。
add_library(X76CPreviewObjects OBJECT "${previewDir}/FillStyle.cpp" "${previewDir}/OutlineStyle.cpp")
target_link_libraries(X76CPreviewObjects PRIVATE X76C::StyleCore Qt${X76CStyleCore_QtMajor}::Widgets)
x76c_add_preview_test(SharedPreview "$<TARGET_OBJECTS:X76CPreviewObjects>")
if(MSVC OR CMAKE_NM)
    add_test(NAME Widgets.PreviewCalls COMMAND "${CMAKE_COMMAND}"
        "-DOBJECTS=$<TARGET_OBJECTS:X76CPreviewObjects>"
        "-DMSVC_MODE=${MSVC}" "-DLINKER=${CMAKE_LINKER}" "-DNM=${CMAKE_NM}"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/CheckPreviewCalls.cmake")
endif()
# 仅联合宿主读取自定义材质；两个独立样式均不需要认识该类型。
target_include_directories(X76CSharedPreviewTest PRIVATE "${PROJECT_SOURCE_DIR}/tests/core")
