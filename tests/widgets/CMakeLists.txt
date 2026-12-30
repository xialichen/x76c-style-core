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
    add_executable(${target} ${ARGN})
    target_include_directories(${target} PRIVATE "${previewDir}")
    target_link_libraries(${target} PRIVATE X76C::StyleCore Qt${X76CStyleCore_QtMajor}::Widgets)
    if(WIN32 AND X76C_STYLECORE_BUILD_SHARED)
        set_target_properties(${target} PROPERTIES RUNTIME_OUTPUT_DIRECTORY "$<TARGET_FILE_DIR:X76CStyleCore>")
    endif()
    add_test(NAME Widgets.${name} COMMAND ${target})
    set_tests_properties(Widgets.${name} PROPERTIES TIMEOUT 30)
endfunction()

x76c_add_preview_test(FillStyle FillStyleTest.cpp "${previewDir}/FillStyle.cpp")
x76c_add_preview_test(OutlineStyle OutlineStyleTest.cpp "${previewDir}/OutlineStyle.cpp")
# 联合宿主也实例化了样式的内联和模板入口，只排除独立的主动写入对照。
add_library(X76CPreviewObjects OBJECT SharedPreviewTest.cpp BaseDeliveryTest.cpp "${previewDir}/PreviewSequence.cpp" "${previewDir}/FillStyle.cpp" "${previewDir}/OutlineStyle.cpp")
target_link_libraries(X76CPreviewObjects PRIVATE X76C::StyleCore Qt${X76CStyleCore_QtMajor}::Widgets)
target_include_directories(X76CPreviewObjects PRIVATE "${previewDir}" "${PROJECT_SOURCE_DIR}/tests/core")
x76c_add_preview_test(SharedPreview "${previewDir}/PreviewAppearance.cpp" "$<TARGET_OBJECTS:X76CPreviewObjects>")
if(MSVC OR CMAKE_NM)
    add_test(NAME Widgets.PreviewCalls COMMAND "${CMAKE_COMMAND}"
        "-DOBJECTS=$<TARGET_OBJECTS:X76CPreviewObjects>"
        "-DMSVC_MODE=${MSVC}" "-DLINKER=${CMAKE_LINKER}" "-DNM=${CMAKE_NM}"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/CheckPreviewCalls.cmake")
endif()
