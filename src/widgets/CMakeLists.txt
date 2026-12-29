if(X76C_STYLECORE_BUILD_SHARED)
    add_library(X76CStyleWidgets SHARED)
    if(WIN32 AND (X76C_STYLECORE_BUILD_EXAMPLES OR X76C_STYLECORE_BUILD_TESTS))
        set_target_properties(X76CStyleWidgets PROPERTIES RUNTIME_OUTPUT_DIRECTORY "$<TARGET_FILE_DIR:X76CStyleCore>")
    endif()
else()
    add_library(X76CStyleWidgets STATIC)
    target_compile_definitions(X76CStyleWidgets PUBLIC X76C_STYLEWIDGETS_STATIC)
endif()
add_library(X76C::StyleWidgets ALIAS X76CStyleWidgets)

set_target_properties(X76CStyleWidgets PROPERTIES
    EXPORT_NAME StyleWidgets
    DEFINE_SYMBOL X76C_STYLEWIDGETS_BUILD
    CXX_VISIBILITY_PRESET hidden
    VISIBILITY_INLINES_HIDDEN YES
)
target_sources(X76CStyleWidgets PRIVATE PalettePreflight.cpp)
target_compile_features(X76CStyleWidgets PUBLIC cxx_std_17)
target_include_directories(X76CStyleWidgets PUBLIC "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>")
target_link_libraries(X76CStyleWidgets
    PUBLIC X76C::StyleCore Qt${X76CStyleCore_QtMajor}::Widgets
    PRIVATE "$<BUILD_INTERFACE:X76CThemeTransaction>"
)

include(GNUInstallDirs)
install(TARGETS X76CStyleWidgets EXPORT X76CStyleWidgetsTargets
    RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}"
    LIBRARY DESTINATION "${CMAKE_INSTALL_LIBDIR}"
    ARCHIVE DESTINATION "${CMAKE_INSTALL_LIBDIR}"
    INCLUDES DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}"
)
install(DIRECTORY include/ DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}" FILES_MATCHING PATTERN "*.h")
install(EXPORT X76CStyleWidgetsTargets NAMESPACE X76C:: DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/X76CStyleCore")
