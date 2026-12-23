# X76C StyleCore

> Shared Style Infrastructure for Qt

X76C StyleCore 是面向独立 Qt 样式库的共享基础设施。它让样式库复用设计 Token 处理、主题状态与可选的外观集成能力，同时保留各自的绘制方式和视觉语言。

**当前阶段：架构基线与首期范围已确认，尚未实现。** 仓库内的构建预设、接口示例和原型记录不代表已有可安装的库。

## 为什么需要它

应用只想改选区颜色时，不应该被换掉自己的 `QStyle`。StyleCore 不指定 Fusion，不要求共同基类，也不会因为加载了主题就接管 `QApplication`。样式库可以约定一套 Token 来共享同一份主题，也可以各用自己的契约。

## 从使用场景开始

| 如果你想…… | 首期要验证的行为 | 继续阅读 |
| --- | --- | --- |
| 在编辑器里检查一份主题 | 用内存定义生成、查询和比较快照，不需要运行时或 Widgets | [路径 A](docs/roadmap/first-milestone.md#a--独立处理主题数据) · [主题准备](docs/architecture/theme-model.md#从主题定义到主题快照) |
| 给已有应用换色 | 只按单次授权和指定映射修改颜色，保留原样式、字体和未映射颜色 | [路径 B](docs/roadmap/first-milestone.md#b--保留应用自己的样式) · [迁移 EyTheme](docs/architecture/extension-boundaries.md#eytheme-兼容责任与写入移交) |
| 让两个样式共用主题 | `QCommonStyle` 与 `QProxyStyle` 共用示例契约和上下文，独立绘制、采用状态并跨版本恢复 | [路径 C](docs/roadmap/first-milestone.md#c--两个独立样式共享主题) · [共享契约](docs/architecture/token-system.md) |

首期目标为 C++17，同一份源码分别面向 Qt 5.15 和 Qt 6.5 起的 Qt 6 系列。主题核心只依赖 Qt Core 和 Qt Gui，Widgets 集成可选。[首期交付与验收](docs/roadmap/first-milestone.md)说明哪些能力必须提供、哪些暂缓。

## 项目文档

-   首次了解项目：[定位与架构基线](docs/X76C-StyleCore.md) · [能力与依赖方向](docs/architecture/overview.md) · [领域术语](GLOSSARY.md)
-   复核设计取舍：[架构复盘清单](docs/architecture-review.md) · [ADR 分类索引](docs/adr/README.md)
-   准备开发：[构建与平台](docs/engineering/build-and-platforms.md) · [代码风格](docs/coding-style.md) · [施工前待办](docs/roadmap/open-questions.md) · [规格与工单](docs/agents/issue-tracker.md)

X76C · Identity in Code.
