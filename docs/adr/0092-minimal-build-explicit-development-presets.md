# 默认只构建核心库，完整开发预设显式启用可选能力

为避免构建产物随宿主工程或本机已安装的 Qt 模块而变化，独立构建和 `add_subdirectory()` 接入均默认只构建核心动态库。`X76C_STYLECORE_BUILD_WIDGETS`、`X76C_STYLECORE_BUILD_EXAMPLES` 和 `X76C_STYLECORE_BUILD_TESTS` 分别控制 Widgets 库、示例和测试，默认均为 `OFF`；示例和测试只覆盖已开启的库，不能反向启用 Widgets。完整开发预设显式将上述三项及 `X76C_STYLECORE_BUILD_SHARED` 设为 `ON`，不改变库的默认值。
