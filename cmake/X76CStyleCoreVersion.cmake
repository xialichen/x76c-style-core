include(CMakePackageConfigHelpers)

# 同一条规则用于安装包与尚未发行的版本对照。
function(x76c_stylecore_write_version directory version)
    write_basic_package_version_file(
        "${directory}/X76CStyleCoreConfigVersion.cmake"
        VERSION "${version}"
        COMPATIBILITY SameMinorVersion
    )
endfunction()
