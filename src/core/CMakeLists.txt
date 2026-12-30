if(X76C_STYLECORE_BUILD_SHARED)
    add_library(X76CStyleCore SHARED)
else()
    add_library(X76CStyleCore STATIC)
    target_compile_definitions(X76CStyleCore PUBLIC X76C_STYLECORE_STATIC)
endif()
add_library(X76C::StyleCore ALIAS X76CStyleCore)

set_target_properties(X76CStyleCore PROPERTIES
    AUTOMOC ON
    EXPORT_NAME StyleCore
    DEFINE_SYMBOL X76C_STYLECORE_BUILD
    CXX_VISIBILITY_PRESET hidden
    VISIBILITY_INLINES_HIDDEN YES
)
target_sources(X76CStyleCore PRIVATE
    include/x76c/style/ThemeContext.h
    diagnostics/Diagnostic.cpp
    diagnostics/DiagnosticArguments.cpp
    palette/PaletteMapping.cpp
    theme/ConsumerCheck.cpp
    theme/NativeEquality.cpp
    theme/ThemeChangeSet.cpp
    theme/ThemeContext.cpp
    theme/ThemeDefinition.cpp
    theme/ThemePreparation.cpp
    theme/ThemeStateReconciliation.cpp
    tokens/TokenId.cpp
    types/Color.cpp
    types/Dimension.cpp
    types/Duration.cpp
    types/TypeRegistry.cpp
)
target_compile_features(X76CStyleCore PUBLIC cxx_std_17)
target_include_directories(X76CStyleCore PUBLIC "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>")
target_link_libraries(X76CStyleCore PUBLIC Qt${X76CStyleCore_QtMajor}::Core Qt${X76CStyleCore_QtMajor}::Gui)

# 交接只用于同一次构建中的后端和发布测试。不开放整个 theme 目录，不安装或导出。
if(X76C_STYLECORE_BUILD_WIDGETS OR X76C_STYLECORE_BUILD_TESTS)
    configure_file(theme/ThemeTransaction.h handoff/ThemeTransaction.h COPYONLY)
    add_library(X76CThemeTransaction INTERFACE)
    target_include_directories(X76CThemeTransaction INTERFACE "${CMAKE_CURRENT_BINARY_DIR}/handoff")
endif()

include(GNUInstallDirs)
include("${PROJECT_SOURCE_DIR}/cmake/X76CStyleCoreVersion.cmake")
set(packageDir "${CMAKE_INSTALL_LIBDIR}/cmake/X76CStyleCore")
install(TARGETS X76CStyleCore EXPORT X76CStyleCoreTargets
    RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}"
    LIBRARY DESTINATION "${CMAKE_INSTALL_LIBDIR}"
    ARCHIVE DESTINATION "${CMAKE_INSTALL_LIBDIR}"
    INCLUDES DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}"
)
install(FILES "${PROJECT_SOURCE_DIR}/LICENSE" DESTINATION "${CMAKE_INSTALL_DATADIR}/licenses/X76CStyleCore")
install(DIRECTORY include/ DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}" FILES_MATCHING PATTERN "*.h")
install(EXPORT X76CStyleCoreTargets NAMESPACE X76C:: DESTINATION "${packageDir}")
configure_package_config_file(
    "${PROJECT_SOURCE_DIR}/cmake/X76CStyleCoreConfig.cmake.in"
    "${CMAKE_CURRENT_BINARY_DIR}/X76CStyleCoreConfig.cmake"
    INSTALL_DESTINATION "${packageDir}"
)
x76c_stylecore_write_version("${CMAKE_CURRENT_BINARY_DIR}" "${PROJECT_VERSION}")
install(FILES
    "${CMAKE_CURRENT_BINARY_DIR}/X76CStyleCoreConfigVersion.cmake"
    "${CMAKE_CURRENT_BINARY_DIR}/X76CStyleCoreConfig.cmake"
    "${PROJECT_SOURCE_DIR}/cmake/X76CStyleCoreQt.cmake"
    DESTINATION "${packageDir}"
)
