# 持续集成与本地复跑

[GitHub Actions](https://github.com/xialichen/x76c-style-core/actions/workflows/ci.yml) · [工作流定义](../../.github/workflows/ci.yml) · [按规格选测试](../../docs/validation/first-regression.md)

推送到 `main` 或向它提交 PR 时运行以下抽样矩阵。每周一 03:23 UTC 和手动运行时，每组再以另一种配置运行完整 Widgets 回归。发行工具测试独立执行，不要求 Qt。工作流只读仓库，不打标签、不发布。

| 托管环境 | Qt | 日常配置 | 库与示例 |
| --- | --- | --- | --- |
| Ubuntu 24.04 | 5.15.2 | Debug | 静态核心、路径 A，不启用 Widgets |
| Windows Server 2022 | 5.15.2 | Release | 动态核心与 Widgets、路径 A/B/C |
| Windows Server 2022 | 6.5.3 | Debug | 动态核心与 Widgets、路径 A/B/C |
| Ubuntu 24.04 | 6.11.0 | Release | 动态核心与 Widgets、路径 A/B/C |

每组在临时目录独立建库并运行 CTest，再安装、移动前缀、检查许可。`TokenIdHost` 精确请求本次建库版本，完整包还运行 [FirstJoint](../../tests/integration/FirstJoint/)。安装宿主只在迁移后构建，测试失败或没有测试均报错。

## 本地执行

在源码根目录运行，准备 Python 3.10+、CMake 3.25+、Ninja、C++17 工具链与一套匹配的动态 Qt。让 CMake 和运行环境都指向它，例如设置 `CMAKE_PREFIX_PATH`，Windows 将 Qt `bin` 加入 `PATH`，Linux 非系统安装按需设置 `LD_LIBRARY_PATH` 和 `QT_PLUGIN_PATH`。Windows 使用已初始化的 x64 MSVC 终端，命令中的 `python3` 可换为 `python`。可用 `CMAKE_BUILD_PARALLEL_LEVEL` 限制并行编译数。

```sh
# 不需要显示服务
python3 tools/ci/check.py Debug --core-static

# 完整包：需要图形会话，可将 Release 换成 Debug
python3 tools/ci/check.py Release

# 只测试发行工具：另需 Git，不依赖上述编译环境
python3 tools/release/test_release.py -v
```

Linux 托管图形测试使用 `xvfb-run -a`，可作窗口回归，不代替真实桌面和平台插件核验。关闭 Widgets 构建不证明机器上未安装 Widgets；Windows Server 也不等于 Windows 11。发行时仍要按[候选清单](../../docs/validation/release-candidate.md)在所需环境独立取证。CI 的 Python、Ninja 和 CMake 版本不是[普通消费者的要求](../../docs/engineering/build-and-platforms.md#cmake-版本与接入方式)。
