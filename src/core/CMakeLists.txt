# 宿主已选定 Qt 时，沿用同一主版本，不能因版本过低静默改用另一套 Qt。
if(DEFINED QT_DEFAULT_MAJOR_VERSION)
    set(QT_VERSION_MAJOR "${QT_DEFAULT_MAJOR_VERSION}")
elseif(TARGET Qt6::Core)
    set(QT_VERSION_MAJOR 6)
elseif(TARGET Qt5::Core)
    set(QT_VERSION_MAJOR 5)
elseif(Qt6_DIR)
    set(QT_VERSION_MAJOR 6)
elseif(Qt5_DIR)
    set(QT_VERSION_MAJOR 5)
else()
    find_package(QT NAMES Qt6 Qt5 REQUIRED COMPONENTS Core)
endif()

if(QT_VERSION_MAJOR EQUAL 6)
    set(minimumQtVersion 6.5)
elseif(QT_VERSION_MAJOR EQUAL 5)
    set(minimumQtVersion 5.15)
else()
    message(FATAL_ERROR "X76CStyleCore requires Qt 5.15 or Qt 6.5 and later")
endif()
find_package(Qt${QT_VERSION_MAJOR} ${minimumQtVersion} CONFIG REQUIRED COMPONENTS Core Gui)

if(X76C_STYLECORE_BUILD_SHARED)
    add_library(X76CStyleCore SHARED)
else()
    add_library(X76CStyleCore STATIC)
    target_compile_definitions(X76CStyleCore PUBLIC X76C_STYLECORE_STATIC)
endif()
add_library(X76C::StyleCore ALIAS X76CStyleCore)

set_target_properties(X76CStyleCore PROPERTIES
    EXPORT_NAME StyleCore
    DEFINE_SYMBOL X76C_STYLECORE_BUILD
    CXX_VISIBILITY_PRESET hidden
    VISIBILITY_INLINES_HIDDEN YES
)
target_sources(X76CStyleCore PRIVATE tokens/TokenId.cpp)
target_compile_features(X76CStyleCore PUBLIC cxx_std_17)
target_include_directories(X76CStyleCore PUBLIC "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>")
target_link_libraries(X76CStyleCore PUBLIC Qt${QT_VERSION_MAJOR}::Core Qt${QT_VERSION_MAJOR}::Gui)

include(GNUInstallDirs)
include(CMakePackageConfigHelpers)
set(packageDir "${CMAKE_INSTALL_LIBDIR}/cmake/X76CStyleCore")
install(TARGETS X76CStyleCore EXPORT X76CStyleCoreTargets
    RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}"
    LIBRARY DESTINATION "${CMAKE_INSTALL_LIBDIR}"
    ARCHIVE DESTINATION "${CMAKE_INSTALL_LIBDIR}"
    INCLUDES DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}"
)
install(DIRECTORY include/ DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}" FILES_MATCHING PATTERN "*.h")
install(EXPORT X76CStyleCoreTargets NAMESPACE X76C:: DESTINATION "${packageDir}")
configure_package_config_file(
    "${PROJECT_SOURCE_DIR}/cmake/X76CStyleCoreConfig.cmake.in"
    "${CMAKE_CURRENT_BINARY_DIR}/X76CStyleCoreConfig.cmake"
    INSTALL_DESTINATION "${packageDir}"
)
install(FILES "${CMAKE_CURRENT_BINARY_DIR}/X76CStyleCoreConfig.cmake" DESTINATION "${packageDir}")
