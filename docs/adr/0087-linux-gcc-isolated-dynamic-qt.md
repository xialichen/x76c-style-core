# Linux 开发使用 GCC、Ninja Multi-Config 和相互隔离的 vcpkg 动态 Qt

WSL2 已有可用的 Qt 5.15 动态库，而当前 vcpkg 默认的 Qt 6 端口高于 6.5 验收基线。Linux x64 开发与基线验证采用 GCC、Ninja Multi-Config 和 `x64-linux-dynamic`，复用已有 Qt 5 环境，为 Qt 6.5 使用独立清单和安装目录，并按 Qt 版本隔离构建目录。该选择仅约束维护者的验证环境，公共构建与安装包仍通过标准 CMake 接口查找 Qt，不限定消费方的编译器、生成器或 Qt 来源。
