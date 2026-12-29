find_package(Threads REQUIRED)
add_executable(X76CPalettePreflightTest PalettePreflightTest.cpp)
target_link_libraries(X76CPalettePreflightTest PRIVATE X76C::StyleWidgets Threads::Threads)
if(WIN32 AND X76C_STYLECORE_BUILD_SHARED)
    set_target_properties(X76CPalettePreflightTest X76CStyleWidgets PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY "$<TARGET_FILE_DIR:X76CStyleCore>")
endif()
add_test(NAME Widgets.PalettePreflight COMMAND X76CPalettePreflightTest)
