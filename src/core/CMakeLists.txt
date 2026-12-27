# 宿主已选定 Qt 时，沿用同一主版本，不能因版本过低静默改用另一套 Qt。
if(TARGET Qt6::Core)
    set(QT_VERSION_MAJOR 6)
elseif(TARGET Qt5::Core)
    set(QT_VERSION_MAJOR 5)
else()
    find_package(QT NAMES Qt6 Qt5 REQUIRED COMPONENTS Core)
endif()

if(QT_VERSION_MAJOR EQUAL 6)
    find_package(Qt6 6.5 REQUIRED COMPONENTS Core Gui)
else()
    find_package(Qt5 5.15 REQUIRED COMPONENTS Core Gui)
endif()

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
