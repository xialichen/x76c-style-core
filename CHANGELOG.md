# 变更记录

本页记录影响应用和样式库开发者的变化。版本选择见[预览版编号与变更治理](docs/engineering/versioning.md)。

## Unreleased

首发后整理了接入文档与示例导航。公共接口、构建要求和发行附件未变。

## [0.1.0 — Developer Preview](https://github.com/xialichen/x76c-style-core/releases/tag/v0.1.0) · 2026-12-31

首个公开版本，属于 `0.1` 预览兼容系列。附注标签 [`v0.1.0`](https://github.com/xialichen/x76c-style-core/tree/v0.1.0) 指向 [`3157719`](https://github.com/xialichen/x76c-style-core/commit/31577192e64e31bcb767f43d2bcbe8fdf251afd8)。封存源码中的 `Unreleased` 是制包时的状态，发行日期以 GitHub Release 为准。

### 首次接入

- 可从 `v0.1.0` 标签或 GitHub Release 获取源码，可用 `add_subdirectory()` 嵌入或自行构建安装。使用者提供匹配的 Qt；首发不提供预编译 SDK，不向包管理器发布。
- [正式源码包与校验](docs/engineering/versioning.md#正式源码包与校验)：已提供 ZIP、tar.gz 和 `SHA256SUMS`。清单只对应维护者上传的两份附件，不适用于 GitHub 自动生成的源码归档。
- 安装包支持[按版本查找](docs/engineering/versioning.md#安装包版本查找)。可锁定 `0.1.0 EXACT`、接收同系列兼容修订，或保留无版本请求。版本选择不代替组件检查。
- 只处理主题数据时，使用 `X76C::StyleCore` 即可。可定义、组合和校验主题，查询快照、比较设计值，也可以使用独立主题上下文接收状态变化。核心只需 Qt Core 和 Gui。
- 保留应用已有样式时，可选用 `X76C::StyleWidgets` 按单次授权调整调色板。提交主题不会自动换色，后端换色失败不回滚已生效的主题。
- 不同样式可按各自要求采用或拒绝共享状态，不必继承统一的样式基类，也不指定 Fusion。示例中的代理和基础实例供应代码不是公共样式工厂。

### 许可

- 项目采用 [MIT 许可证](LICENSE)。仅核心及完整安装默认随附 `share/licenses/X76CStyleCore/LICENSE`。Qt 调试可视化文件的原始署名和许可见[第三方声明](THIRD_PARTY_NOTICES.md)。

### 兼容性与限制

- [源码和安装包接入](docs/engineering/source-quickstart.md)使用同一套公开目标。最低语言标准为 C++17；Qt 5.15 和 Qt 6.5 起的 Qt 6 分别构建，不混用二进制。
- [平台政策](docs/engineering/platform-support.md)覆盖仍在常规支持期的 Windows 11 x64 与 Linux x86_64 glibc 源码接入，支持动态 Qt 搭配动态或静态 StyleCore。Windows 10 x64 尽力兼容。四组兼容基线及 Ubuntu 24.04 + Qt 6.12.1 已通过[发行候选复验](docs/engineering/platform-support.md#已有证据和首发门槛)。**Windows 实测仅覆盖已结束支持的 21H2，现行 Windows 11 x64 补验仅本版获豁免。**
- [同系列向后兼容](docs/engineering/preview-compatibility.md)以重新构建为前提。头文件、核心与所需的 Widgets 后端须配套；升级时重建受影响的应用、样式库和插件，不承诺只替换动态库即可运行。
- [首期联合验收](docs/validation/first-milestone.md)记录了三条独立路径和组合回归的工程证据，不代替发行候选复验。完整主题管理器、主题文件仓库、持续外观管理和插件发现不在首期交付范围内。
