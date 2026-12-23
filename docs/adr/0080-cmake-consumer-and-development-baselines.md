# 分离 CMake 消费兼容目标与开发环境基线

现有 EyQtBaseKit 以 CMake 3.16 为构建基线，不应仅因 StyleCore 使用较新的开发预设就要求业务项目升级。库的独立源码构建、`add_subdirectory()` 接入和安装包消费均以兼容 CMake 3.16 为目标；若所选 Qt 或目标平台要求更高版本，则按实际组合验证并注明。项目开发预设使用 CMake 3.25 及以上版本和 Ninja Multi-Config，不强制宿主工程使用预设、Ninja 或 vcpkg。
