# SPEC-06 逐票验证

以下各项均使用 C++17、Debug 和 Release；每个配置另跑 1 项源码宿主测试。表内核心测试数是各平台每个配置的 CTest 执行数，不是功能场景数量。只列实际通过的结果，各行反映该工单交付时的测试集。

- Windows x64：MSVC 19.44、Qt 5.15.2 和 6.5.3。
- Linux x64（Ubuntu WSL2）：GCC 13.3、Qt 5.15.16 和 6.5.3。
- 逐个编译公开头文件使用 Linux 两套独立迁移的 Release 安装包，不依赖源码树或 Widgets。

见[环境与构建验收](build.md)和[分阶段行为场景](scenarios.md)。核心回归与 Widgets 宿主分开验证。下表仅统计不依赖 Widgets 的核心用例，额外的专项验证见对应的工单记录。

- **#88 · PAL-03**：[独立预览宿主](build.md#独立调色板预览宿主)在上述四套不含 Widgets 头文件、库和 CMake 模块的 Qt 环境中，分别通过源码和迁移后的仅核心安装包运行。动态、静态各测 Debug 和 Release，共 32 次，合法候选与缺值诊断均通过。检查安装头、导出目标、编译与链接命令，以及 Windows `dumpbin /dependents`、Linux `ldd` 的依赖，均未引入 Widgets。完整包默认消费另在 #91 复验。

- **#89 · 路径 B1～B2**：`BusinessStyleHost` 从源码接入核心，Widgets 由业务宿主自行引入。四套完整 Qt 环境的 Debug、Release 均通过；Windows 使用原生平台插件，Linux 使用 WSLg 的 X11 会话。此处验收未请求换色时的外观隔离，不替代后续控件绘制检查。

- **#90 · Widgets 预检**：四套完整 Qt 套件的 Debug、Release 运行独立源码宿主及启用 Widgets 的测试，复跑 #89 的无请求分支。另验匹配主版本且关闭测试时仍可启用后端；不含 Widgets 的套件显式请求后端时，配置失败。

- **#91 · 按需消费组件**：四套环境用 Ninja Multi-Config 的 Debug、Release 和 CMake 3.16.8 的 Release（Windows NMake、Linux Unix Makefiles，不用预设或 vcpkg 工具链文件）。各自迁移动态、静态两种仅核心包和完整包；无 Widgets 的消费端分别运行预览、路径 A 和运行时宿主，业务宿主从源码与完整包只链接 `X76C::StyleWidgets` 执行预检。复核头清单、独立公开头编译、实际依赖、重复请求组件、反向选择 `BUILD_SHARED_LIBS` 和 C++20 宿主（旧 CMake 的 MSVC 使用 `-std:c++latest`）；必需组件缺失、缺 Qt Widgets 或主版本冲突均在配置阶段拒绝。套件来源及适用范围沿用[构建验收](build.md)。

- **#92 · 单次应用**：四环境 Debug、Release 分别运行 Widgets 公开行为测试和业务源码宿主，核对单次写入、无目标、目标已满足及授权不延续。使用 Windows 原生平台和 WSLg 的 xcb 插件；核心回归仍在无 Widgets 的独立套件执行。

- **#93 · 多目标映射**：四环境 Debug、Release 均运行 Widgets 测试和业务源码宿主。沿用单次真实应用入口，分别运行整组映射通过、整组拒绝及无需写入对照。

- **#94 · 实际画刷精度**：四环境 Debug、Release 均运行 Widgets 测试和业务源码宿主。以相同颜色及画刷样本对照候选、写入内容与实际回读，复验精确满足时不再写入。

- **#95 · 预览与最新输入**：四环境 Debug、Release 均运行 Widgets 测试和业务源码宿主。核对预览无写权、A/B 两份输入及按钮纹理替换后保留宿主选择。

- **#96 · 写前有效性**：四环境 Debug、Release 均运行 Widgets 测试和业务源码宿主。复验过期请求、授权变化及不同上下文请求竞争时的宿主选择。

- **#97 · 宿主重新选定外观**：四环境 Debug、Release 均运行 Widgets 测试和业务源码宿主。验证业务更换样式、字体及重新选择更小映射时保留当前外观。

- **#98 · 后端完成范围**：四环境 Debug、Release 均运行 Widgets 测试和业务源码宿主。核对完整主动操作、写后全未满足、部分完成和无法确认，以及结果和诊断不被后续操作改写。

- **#99 · 影响与观测限制**：四环境 Debug、Release 均运行 Widgets 测试和业务源码宿主。对照预期连带影响、已确认来源、来源不明、不可观测与明确隔离要求。

- **#100 · 单次授权恢复**：四环境 Debug、Release 均运行 Widgets 测试和业务源码宿主。逐项目核对独立授权、目标失效、部分恢复、未知范围和原写入事实。

- **#101 · 业务绘制**：四环境 Debug、Release 均运行 Widgets 测试和业务源码宿主。验证真实窗口使用业务样式绘制的颜色独立于调色板的候选和实际回读。

  以下是源码宿主的 `BusinessStyle.SourceHost` 实测记录。Linux 使用 WSLg 会话的 X11 套接字（已核对与 WSLg 的 `X0` 为同一套接字），没有使用无头平台。真实窗口暴露并完成绘制后先读取业务样式收到的选区画刷和实际采用的颜色，再用控件选区中心像素交叉核对；未用截图代替写入或样式调用证据。

| 图形环境 | 配置 | 宿主输出 |
| --- | --- | --- |
| Windows | Debug | `PAL-56 Qt=5.15.2 platform=windows exposed=1 candidate=solid:#800080 readback=solid:#800080 style=#00ff00 pixel=#00ff00` |
| Windows | Release | `PAL-56 Qt=5.15.2 platform=windows exposed=1 candidate=solid:#800080 readback=solid:#800080 style=#00ff00 pixel=#00ff00` |
| Windows | Debug | `PAL-56 Qt=6.5.3 platform=windows exposed=1 candidate=solid:#800080 readback=solid:#800080 style=#00ff00 pixel=#00ff00` |
| Windows | Release | `PAL-56 Qt=6.5.3 platform=windows exposed=1 candidate=solid:#800080 readback=solid:#800080 style=#00ff00 pixel=#00ff00` |
| WSL2 / WSLg | Debug | `PAL-56 Qt=5.15.16 platform=xcb exposed=1 candidate=solid:#800080 readback=solid:#800080 style=#00ff00 pixel=#00ff00` |
| WSL2 / WSLg | Release | `PAL-56 Qt=5.15.16 platform=xcb exposed=1 candidate=solid:#800080 readback=solid:#800080 style=#00ff00 pixel=#00ff00` |
| WSL2 / WSLg | Debug | `PAL-56 Qt=6.5.3 platform=xcb exposed=1 candidate=solid:#800080 readback=solid:#800080 style=#00ff00 pixel=#00ff00` |
| WSL2 / WSLg | Release | `PAL-56 Qt=6.5.3 platform=xcb exposed=1 candidate=solid:#800080 readback=solid:#800080 style=#00ff00 pixel=#00ff00` |

- **#102 · 协调切换**：四环境 Debug、Release 均运行 Widgets 测试和业务源码宿主。复验映射拒绝、内部提交拒绝及成功时实际调色板操作与通知的先后关系。

- **#103 · 正交提交**：四环境 Debug、Release 均运行 Widgets 测试和业务源码宿主。复验空映射、已满足及等值提交后的真实换色与版本、通知分别判定。

- **#104 · 协调失败隔离**：四环境 Debug、Release 均运行 Widgets 测试和业务源码宿主。复验提交后失败、部分完成和无法确认均不阻止真实通知，也不倒退版本。

- **#105 · 独立后端重试**：四环境 Debug、Release 均运行 Widgets 测试和业务源码宿主。复核真实失败后的独立换色、新授权和旧目标失效时的拦截。

- **#106 · 完整业务宿主**：用[完整开发预设](build.md#示例-a-和-b)在下列四套环境各复跑 Debug、Release。路径 A 不需要 Widgets 或显示服务。路径 B 的编译与运行 Qt 版本一致；平台插件按 `QT_DEBUG_PLUGINS=1` 的实际加载记录核对。Linux 另核对 `moc` 和加载器的库路径，按 Qt 5 → 6 → 5 复跑，均来自相应套件。

  | 环境 | CMake（Ninja Multi-Config） | 编译和运行 Qt | 平台插件（Debug / Release） |
  | --- | --- | --- | --- |
  | Windows x64 | 3.30.0-rc4 | 5.15.2 | `qwindowsd.dll` / `qwindows.dll` |
  | Windows x64 | 3.30.0-rc4 | 6.5.3 | `qwindowsd.dll` / `qwindows.dll` |
  | Ubuntu 24.04.2 x64 · WSLg | 3.28.3 | 5.15.16 | `libqxcb.so` / `libqxcb.so` |
  | Ubuntu 24.04.2 x64 · WSLg | 3.28.3 | 6.5.3 | `libqxcb.so` / `libqxcb.so` |

  八次路径 B 示例均显示真实窗口（`exposed=1`），候选和回读为 `#800080`，业务样式绘制与选区中心像素为 `#00ff00`。B1～B5 从蓝写紫、业务选绿后再次写紫；等值提交与非法颜色后仍为版本 1、一次通知，均无续权。另一序列中预览保留纹理 A，实际应用保留 B；仅 `Inactive / Highlight` 未满足，首次结果为 `PartiallyApplied`，先取得结果再通知一次 5 → 6。两次新授权依次为 `Applied`、`AlreadySatisfied`，没有再提交或发布。

  独立工程和宿主子目录各核对 8 种开关组合以及不传项目选项的默认目标。复跑源码和移走原安装目录的静态、动态包：完整包按需提供 Widgets，无 Widgets 套件仍可只用核心。另在四套环境各用 CMake 3.16.8 的普通入口（Windows NMake、Linux Unix Makefiles），按配置分目录复跑 Debug、Release 的源码接入与静态、动态迁移包接入。每个环境每种配置各执行 21 次宿主，其中 5 次核对真实窗口。新版 CMake 每个环境另执行 38 次宿主，合计 320 次，不含单独的 C++20 编译选项检查。完整开发预设下四套环境分目录运行 Debug、Release，合计 508 次 CTest 执行；另按文档在 Linux 指定套件独立目录交替复跑 Qt 5 → 6 → 5。本轮只验 A、B，不包含路径 C。

## #106 独立宿主实载与绘制证据

对 `BusinessStyleHost` 单独采集加载记录，不用开发预设中 `X76CPathB` 的输出代替。下表每格 8 次，分别为上面四套环境的 Debug 和 Release。两列均用 C++17，复核的是 48 个接入组合，不重复计入前述 320 次宿主运行。普通入口在 Windows 使用 NMake，在 Linux 使用 Unix Makefiles。

| 业务宿主接入方式 | CMake 3.16.8 普通入口 | Ninja Multi-Config 独立工程 | 实测的 `X76CStyleCore`、`X76CStyleWidgets` 来源 | PAL-56（回读 / 实绘） |
| --- | ---: | ---: | --- | --- |
| 源码子目录，动态链接 | 8/8 | 8/8 | 宿主构建树内的两个动态库 | `#800080` / `#00ff00` |
| 迁移完整动态包 | 8/8 | 8/8 | 迁移后前缀的 `bin/`（Windows）或 `lib/`（Linux） | `#800080` / `#00ff00` |
| 迁移完整静态包 | 8/8 | 8/8 | 未加载上述两个动态库；Qt 仍动态加载 | `#800080` / `#00ff00` |

三种接入均核对编译和运行 Qt 版本、进程实际加载的 Core、Gui、Widgets 以及平台插件。Windows 读取运行中宿主的 `Process.Modules`，Linux 从 `LD_DEBUG=libs` 取 `calling init:` 路径；两边再与 `QT_DEBUG_PLUGINS=1` 的 `loaded library` 记录交叉核对。完整路径逐一匹配对应套件后，以下只列相对套件根目录的实载路径。`{模块}` 分别为 `Core`、`Gui`、`Widgets`，`{主版本}` 为 `5` 或 `6`。

| 环境与套件 | 配置 | Qt 模块 | 平台插件 |
| --- | --- | --- | --- |
| Windows 5.15.2 和 6.5.3，`msvc2019_64` | Debug | `bin/Qt{主版本}{模块}d.dll` | `plugins/platforms/qwindowsd.dll` |
| Windows 5.15.2 和 6.5.3，`msvc2019_64` | Release | `bin/Qt{主版本}{模块}.dll` | `plugins/platforms/qwindows.dll` |
| WSLg 5.15.16，`x64-linux-dynamic` | Debug | `debug/lib/libQt5{模块}.so.5` | `debug/plugins/platforms/libqxcb.so` |
| WSLg 5.15.16，`x64-linux-dynamic` | Release | `lib/libQt5{模块}.so.5` | `plugins/platforms/libqxcb.so` |
| WSLg 6.5.3，`gcc_64` | Debug、Release | `lib/libQt6{模块}.so.6` | `plugins/platforms/libqxcb.so` |

48 份记录都包含 `exposed=1 candidate=solid:#800080 readback=solid:#800080 style=#00ff00 pixel=#00ff00`。同一进程还核对 B1～B5 结束时版本 1、通知 1 次，以及 Ocean → Forest 仅通知一次 5 → 6、后端部分完成后独立重试成功、再次授权免写。窗口绘制与回读分别判定。

## 核心逐票回归

| 工单 | Qt 5 核心 | Qt 6 核心 | 四组环境 × 两配置 | 独立公开头文件 |
| --- | ---: | ---: | --- | ---: |
| [#83](https://github.com/xialichen/x76c-style-core/issues/83) 从尚未生效的快照预览一处换色，区分缺值与类型不符 | 61 | 60 | 通过 | 19 |
| [#84](https://github.com/xialichen/x76c-style-core/issues/84) 整组生成选区配色，区分空映射与不完整输入 | 61 | 60 | 通过 | 19 |
| [#85](https://github.com/xialichen/x76c-style-core/issues/85) 按颜色组和角色合并同源映射，拒绝异源冲突 | 61 | 60 | 通过 | 19 |
| [#86](https://github.com/xialichen/x76c-style-core/issues/86) 把完整 16 位 sRGB 及透明色带入候选画刷 | 61 | 60 | 通过 | 19 |
| [#87](https://github.com/xialichen/x76c-style-core/issues/87) 整项替换目标画刷，保留未映射的渐变与纹理 | 61 | 60 | 通过 | 19 |
| [#88](https://github.com/xialichen/x76c-style-core/issues/88) 在没有 Widgets 开发组件的宿主中独立预览 | 61 | 60 | 通过 | 19 |
| [#89](https://github.com/xialichen/x76c-style-core/issues/89) 保留业务样式，确认准备、比较和提交不自动换色 | 61 | 60 | 通过 | 19 |
| [#90](https://github.com/xialichen/x76c-style-core/issues/90) 启用可选 Widgets 组件，在写入前检查整组换色请求 | 61 | 60 | 通过 | 19 |
| [#91](https://github.com/xialichen/x76c-style-core/issues/91) 让同一安装包按需提供 Widgets，默认仍可只用核心 | 61 | 60 | 通过 | 19 |
| [#92](https://github.com/xialichen/x76c-style-core/issues/92) 单次授权只改活动组选区，区分空映射与目标已满足 | 61 | 60 | 通过 | 19 |
| [#93](https://github.com/xialichen/x76c-style-core/issues/93) 对多组、多角色执行完整映射，验证整组预检与实际写入一致 | 61 | 60 | 通过 | 19 |
| [#94](https://github.com/xialichen/x76c-style-core/issues/94) 按纯色填充和完整 RGBA 决定实际是否需要写入 | 61 | 60 | 通过 | 19 |
| [#95](https://github.com/xialichen/x76c-style-core/issues/95) 预览不授予写入权限，确认换色保留新配色和按钮纹理 | 61 | 60 | 通过 | 19 |
| [#96](https://github.com/xialichen/x76c-style-core/issues/96) 写入前拦截过期请求，按最新授权核对全部目标 | 61 | 60 | 通过 | 19 |
| [#97](https://github.com/xialichen/x76c-style-core/issues/97) 应用自行换样式或缩小范围后，只改仍被选中的目标 | 61 | 60 | 通过 | 19 |
| [#98](https://github.com/xialichen/x76c-style-core/issues/98) 完整写入后分清失败、部分完成与无法确认 | 61 | 60 | 通过 | 19 |
| [#99](https://github.com/xialichen/x76c-style-core/issues/99) 在换色前说明不可避免的影响，事后区分归因和观测限制 | 61 | 60 | 通过 | 19 |
| [#100](https://github.com/xialichen/x76c-style-core/issues/100) 另行授权后按项恢复画刷，保留原写入事实 | 61 | 60 | 通过 | 19 |
| [#101](https://github.com/xialichen/x76c-style-core/issues/101) 用真实业务样式区分调色板回读与控件绘制 | 61 | 60 | 通过 | 19 |
| [#102](https://github.com/xialichen/x76c-style-core/issues/102) 按预检、提交、应用、发布顺序完成一次协调换色 | 61 | 60 | 通过 | 19 |
| [#103](https://github.com/xialichen/x76c-style-core/issues/103) 提交无变化也可换色，主题变化也可无需写入 | 61 | 60 | 通过 | 19 |
| [#104](https://github.com/xialichen/x76c-style-core/issues/104) 主题已提交后，换色失败不能回退主题或扣留通知 | 61 | 60 | 通过 | 19 |
| [#105](https://github.com/xialichen/x76c-style-core/issues/105) 只重试仍有效的换色目标，不重新提交主题 | 61 | 60 | 通过 | 19 |
| [#106](https://github.com/xialichen/x76c-style-core/issues/106) 用同一独立宿主复跑路径 B 与 Ocean → Forest 完整场景 | 61 | 60 | 通过 | 19 |
