# 开发者预览版平台支持政策

[构建与组件](build-and-platforms.md) · [升级兼容](preview-compatibility.md) · [首期工程实测](../validation/first-milestone.md#四环境结果) · [首发补验的理由](../adr/0169-platform-support-and-release-verification.md)

使用者先按下表判断目标环境是否在维护范围内，再查具体版本的验证记录。**支持等级说明维护者承担什么责任；验证状态说明具体做过什么检查。** 在一个环境里运行过，不会自动将它加入常规维护范围。

## 支持等级与验证状态

| 支持等级 | 维护责任 |
| --- | --- |
| 正式支持 | 常规回归覆盖有代表性的组合。符合公开接入条件、可复现的 StyleCore 不兼容问题按项目缺陷处理。遵守[同系列向后兼容](preview-compatibility.md#升级范围)。 |
| 尽力兼容 | 接受反馈，按需求和可用条件调查，不要求每次发行都验证该组合。若查明是通用实现缺陷，仍按缺陷处理。 |
| 范围之外 | 区分尚未评估与明确不支持。前者不推定不能运行，后者不作为可用组合。 |

范围之外的组合不作为必验条件；明确不支持不等于每种情况都能自动检测。这些等级不包含商业支持、固定响应时间或修复期限。验证状态按具体版本、环境和检查范围标注为**已验证、部分验证、尚未验证**。同时写明预期和结果。例如，显式选择 Qt 6.4.2 时已验证的是配置阶段正确拒绝，不是运行支持。

## 如何判断目标环境

各项条件要同时满足。正式支持的是源码接入和使用配套构建产物，不保证同一个预编译包能跨系统、编译器或 Qt 版本运行。

| 维度 | 正式支持范围 | 其他组合与限制 |
| --- | --- | --- |
| Windows | Windows 11 x64，按系统版本号与产品版本（如家庭版、企业版）判断是否仍在微软常规支持期 | Windows 10 x64 和已结束常规支持的 Windows 11 x64 尽力兼容。不主动设置无必要的系统限制。更早系统、x86 和 ARM64 暂不承诺。 |
| Linux | x86_64、glibc 环境的源码接入。Ubuntu 24.04 是参考发行版，不要求 WSL2 | 不承诺所有发行版、libstdc++ 版本或桌面会话都已验证。musl、32 位 x86、ARM64 等按需评估。 |
| Qt | Qt 5.15 系列；Qt 6 从 6.5 起，持续适配后续 Qt 6 次版本 | Qt 5.14 及更早版本、Qt 6.0～6.4 不支持。未来 Qt 主版本另评估。不混用不同主版本的二进制。 |
| 链接形式 | **动态 Qt** 搭配动态（默认）或静态 StyleCore。核心和可选 Widgets 统一选择 | 静态 Qt 暂不承诺；静态 StyleCore 不表示使用静态 Qt。两个 StyleCore 组件不混用链接形式。 |
| 编译工具链 | Windows 常规验证 MSVC v143，Linux 常规验证 GCC 13.x | 其他工具集版本以及 MinGW-w64、Clang、clang-cl 等尽力兼容。保留 Qt 5.15 按需验证 v142 的路径。 |

- 其他操作系统（如 macOS）和架构尚未纳入首发支持承诺。WSLg 的 `xcb` 实测不代替原生 Linux X11 或 Wayland 会话验证。
- 最低语言标准是 C++17。库的独立构建、源码嵌入及安装包消费以兼容 CMake 3.16 为目标，所用 Qt 或工具链可能要求更高版本。[开发预设](build-and-platforms.md#cmake-版本与接入方式)的 CMake 3.25+、Ninja Multi-Config 及维护者使用的 vcpkg 不是宿主的必需条件。
- 历史 Qt 系列作为兼容基线，不是新部署建议。新项目优先选择适合目标平台、仍受上游维护的 Qt 6 及可获得的维护更新。Qt 结束标准支持不会自动提高本系列的 Qt 下限。Windows 的正式覆盖则按上述系统生命周期条件判断；保留此前验证记录，不据此主动增加版本拦截。

## 已有证据和首发门槛

[首期联合验收](../validation/first-milestone.md#四环境结果)在 Windows 11 x64 上验证了 Qt 5.15.2、6.5.3，在 Ubuntu 24.04 WSL2 x64 上验证了 Qt 5.15.16、6.5.3。这不是对每个补丁版本的逐一验证。原 Windows 11 家庭版 21H2 已结束常规支持，不能作为现行 Windows 环境的证明。

### 0.1.0 实测范围

[发行说明](https://github.com/xialichen/x76c-style-core/releases/tag/v0.1.0)对应提交 `31577192e64e31bcb767f43d2bcbe8fdf251afd8`。2026-12-30 从两种正式源码包复验，表内为**每种配置**的 CTest 结果。每组还运行了[路径 A、B、C](../../README.md#运行示例)和迁移安装后的 [FirstJoint](../../tests/integration/FirstJoint/)。

| 系统与工具链 | Qt | Debug | Release |
| --- | --- | ---: | ---: |
| [Windows 11 家庭中文版 21H2 x64](https://github.com/xialichen/x76c-style-core/issues/165)，MSVC 19.44，原生 windows 插件 | 5.15.2 | 72/72 | 72/72 |
| 同一 Windows 环境 | 6.5.3 | 71/71 | 71/71 |
| [Ubuntu 24.04.2 LTS x86_64](https://github.com/xialichen/x76c-style-core/issues/166)，GCC 13.3，WSL2 / WSLg xcb | 5.15.16 | 72/72 | 72/72 |
| 同一 Ubuntu 环境 | 6.5.3 | 71/71 | 71/71 |
| [同一 Ubuntu 环境的现代组合](https://github.com/xialichen/x76c-style-core/issues/167) | 6.12.1 | 71/71 | 71/71 |

**现行 Windows 11 x64 未实测。** 首发要求四组基线、常规支持期内的 Windows 11 x64（Q24），以及系统和 Qt 6 均在标准支持期的组合（Q27）。四组基线和 Q27 已实测；所有者[仅对本候选豁免 Q24 补验](https://github.com/xialichen/x76c-style-core/issues/167#issuecomment-8239963474)。这不改变支持政策，不自动适用于后续版本。

### 如何复验

最低系列与现代组合分别取证。符合条件的 Windows 11 与 Qt 6 可同时满足两项现行环境检查；在 Linux 上验证现代 Qt 6 不能代替 Windows 检查。对图形路径核对真实窗口绘制、实际加载的库和窗口插件。仅能找到开发套件、仅配置成功或无头模拟均不够。

复验时记录候选提交、日期、系统版本号及产品版本、架构、工具链、Qt 补丁及链接形式、图形环境、执行范围和结果。按当时的 [Windows 家庭版和专业版](https://learn.microsoft.com/en-us/lifecycle/products/windows-11-home-and-pro)、[企业版和教育版](https://learn.microsoft.com/en-us/lifecycle/products/windows-11-enterprise-and-education)、[Ubuntu](https://ubuntu.com/about/release-cycle) 和 [Qt](https://doc.qt.io/qt-6/qt-releases.html) 官方周期核对实际组合，留存判断依据，不将延长维护当作标准支持。
