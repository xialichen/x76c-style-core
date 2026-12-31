# X76C StyleCore

**让 Qt 应用和独立样式库共享主题数据，保留各自的绘制方式。** StyleCore 解析设计 Token、检查契约、比较主题快照并通知变化。应用自己选择 `QStyle`，不必安装 Fusion，也不必采用指定的设计系统。

[**0.1.0 · Developer Preview**](https://github.com/xialichen/x76c-style-core/releases/tag/v0.1.0) · [快速接入](docs/engineering/source-quickstart.md) · [开发者手册](docs/guide/README.md) · [变更记录](CHANGELOG.md) · [反馈](https://github.com/xialichen/x76c-style-core/issues/new/choose)

## 同一份主题，两种样式

[路径 C](examples/StylePreviewHost/) 中的两个按钮共享主题上下文。上面的填充样式只需要颜色，下面的描边样式还需要 `border.width`。

| C3 · 两者采用绿色 | C4 · 改为紫色，移除宽度 | C5 · 只补回宽度 |
| :---: | :---: | :---: |
| ![绿色填充和绿色细边](docs/guide/images/path-c3.png) | ![填充已变紫，描边保留绿色](docs/guide/images/path-c4.png) | ![填充和加粗的描边都变紫](docs/guide/images/path-c5.png) |

这是 Qt 6.5.3 下的实际按钮截图。C4 时主题提交成功，描边因缺值保留上一次有效状态。C5 没有再次改色，描边也能采用当前的紫色。**收到主题变化，不等于必须立即采用它。** [查看采用记录](docs/validation/spec-07-runs.md#路径-c-交付)

## 选择接入方式

| 你要做什么 | 需要什么 | 如何开始 |
| --- | --- | --- |
| A · 在工具中检查主题或比较快照 | `X76C::StyleCore`，无需窗口、Widgets 或运行时 | [准备和查询](docs/guide/snapshots.md) · [完整程序](docs/guide/README.md#用一个引用读取主题值) |
| B · 给已有应用换色，保留原样式和字体 | 核心可生成候选 `QPalette`；实际应用需 `X76C::StyleWidgets` 和单次授权 | [预览、应用和重试](docs/guide/palette.md) · [示例](examples/BusinessStyleHost/) |
| C · 让独立样式共用主题 | 样式约定共享的 Token，各自链接核心和 Qt Widgets，不必使用换色后端 | [订阅及局部要求](docs/guide/runtime.md) · [示例](examples/StylePreviewHost/) |

`QStyle` 决定如何绘制，`QPalette` 提供画刷。StyleCore 不会因加载主题就接管 `QApplication`。单次换色不保证所有控件都使用新颜色，Qt 的调色板传播也可能影响分类调色板。首版不提供完整主题管理器、主题文件仓库、成品样式或插件发现。

## 运行示例

准备 **C++17、CMake、动态 Qt 5.15 或 Qt 6.5 起的 Qt 6**。核心只用 Qt Core 和 Gui。使用 [v0.1.0 源码](https://github.com/xialichen/x76c-style-core/tree/v0.1.0)，或[下载并校验 ZIP / tar.gz](docs/engineering/versioning.md#正式源码包与校验)。不含 Qt 或预编译 SDK。

在源码根目录、已配置好 Qt 和编译器的终端中运行路径 A。非默认 Qt 位置可在配置时加 `-DCMAKE_PREFIX_PATH=<Qt 安装前缀>`。切换 Qt 主版本请换构建目录。

```sh
cmake -S tests/integration/ThemeSnapshotHost -B build/snapshot -DCMAKE_BUILD_TYPE=Release
cmake --build build/snapshot --config Release
cmake -E chdir build/snapshot ctest -C Release -V
```

看到 `ThemeSnapshot.SourceHost` 通过，表示已用 `add_subdirectory()` 接入核心，并验证了 `accent` 改色时引用它的 `button.background` 也会变化。[检查源码](examples/ThemeSnapshotHost/)

要看路径 B、C，另需 Qt Widgets 和图形会话。以下用单配置 Ninja；窗口短暂显示，示例检查绘制结果后自动退出。

```sh
cmake -S . -B build/demo -G Ninja -DCMAKE_BUILD_TYPE=Release -DX76C_STYLECORE_BUILD_EXAMPLES=ON -DX76C_STYLECORE_BUILD_WIDGETS=ON
cmake --build build/demo --target X76CPathB X76CPathC
```

Linux 运行 `build/demo/examples/X76CPathB` 和 `build/demo/examples/X76CPathC`。Windows 默认动态构建在 `build\demo\src\core\` 下运行同名 `.exe`，把 Qt 的 `bin` 加入 `PATH`。路径 B 展示换色重试；路径 C 的 `outline=2/1` 表示收到版本 2，实际使用版本 1。

## 接入自己的工程

已有 `MyApp` 目标时，将源码放在 `third_party/x76c-style-core` 下：

```cmake
add_subdirectory(third_party/x76c-style-core)
target_link_libraries(MyApp PRIVATE X76C::StyleCore)
```

若已自行安装，用 `find_package(X76CStyleCore 0.1.0 EXACT CONFIG REQUIRED)` 替换 `add_subdirectory()`，链接语句不变。需要单次换色时改为[构建并请求 Widgets 组件](docs/engineering/source-quickstart.md#自行安装移动前缀再给已有应用换色)。

[按任务查阅接口](docs/guide/README.md#按需接入) · [平台支持与首发实测](docs/engineering/platform-support.md) · [公共契约](docs/engineering/public-contract.md)

预览版支持在 `0.1` 系列内[重建后升级](docs/engineering/preview-compatibility.md)，不承诺跨版本直接替换动态库。CMake 3.16 是接入兼容目标，实际要求还取决于 Qt 与工具链。

## 开发与反馈

- [报告问题](https://github.com/xialichen/x76c-style-core/issues/new?template=bug.yml) · [分享接入经验或需求](https://github.com/xialichen/x76c-style-core/issues/new?template=feedback.yml) · [反馈指引](CONTRIBUTING.md)
- [构建与组件](docs/engineering/build-and-platforms.md) · [持续集成](tools/ci/README.md) · [规格与回归](docs/validation/first-regression.md) · [安装包组合验证](tests/integration/FirstJoint/)
- [架构定位](docs/X76C-StyleCore.md) · [领域术语](GLOSSARY.md) · [架构决策](docs/adr/README.md) · [工程与发布待办](docs/roadmap/open-questions.md)

## 许可证

除另有声明外，本仓库的代码、示例和文档采用 [MIT 许可证](LICENSE)。第三方材料保留各自的版权与许可，见[第三方声明](THIRD_PARTY_NOTICES.md)。

X76C · Identity in Code.
