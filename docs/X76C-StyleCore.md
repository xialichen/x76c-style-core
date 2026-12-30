# X76C StyleCore · 项目定位与架构基线

**首轮架构复盘已完成。** 本页记录职责、依赖与目标。首期基础能力已通过[联合验收](validation/first-milestone.md)，后续架构方向不等于现有公共接口。先看[能力依赖](architecture/overview.md)与[首期三条路径](roadmap/first-milestone.md#三条首期验收路径)；需要追溯取舍时查[决策索引](adr/README.md)和[复盘清单](architecture-review.md)。

## 1. 项目背景

X76C StyleCore 是面向多个独立 Qt 样式库的共享基础设施。它要解决的第一个问题来自 EyTheme：应用只想换一组颜色，却可能连自己安装的样式也被换成基于 Fusion 的代理。仅让 Fusion 的名称可配置，仍然没有把样式选择权交还给应用。

核心目标是让不同视觉风格、不同绘制策略的样式引擎共享公共能力，避免每个样式库重复实现主题切换、明暗模式、颜色计算及资源处理。应用仍可使用自己的配置系统。

StyleCore 本身不是一种皮肤，也不是完整的 UI 组件库，更不是要求所有样式继承同一基类的框架。

## 2. 设计目标与边界

-   支持多个独立样式库及可扩展的主题资源。
-   样式引擎、主题、配色方案和图标主题可独立选择，也可由外观预设组合。外观偏好可设为浅色、深色或跟随系统。
-   建立统一、类型安全的设计 Token 访问接口。
-   将主题状态、配置持久化、资源加载与具体绘制逻辑解耦。
-   同时支持基于 QCommonStyle 和 QProxyStyle 的样式实现，不强制继承关系。
-   首期面向 Qt Widgets，用同一份源码分别支持 Qt 5.15 和 Qt 6.5 起的 Qt 6 系列，按主版本构建。现有 Qt 5.15 项目无须先升级 Qt 即可逐步替换 EyTheme。保留 Qt Quick 等后端的扩展空间。
-   主题核心只需要 Qt Core 和 Qt Gui。即使没有安装 Qt Widgets 开发组件，主题准备与主题运行时也能独立构建和使用。

ThemeManager 是可选的协调入口。应用无需注册样式、使用 ThemeManager 或继承指定基类，就能解析 Token、查询语义色和计算颜色。未经应用显式授权，StyleCore 不得修改全局样式、调色板或字体（[ADR 0001](adr/0001-opt-in-appearance-management.md)）。

非目标：替代 Qt 事件系统、窗口管理器、业务控件库，或在基础库中实现所有控件的最终绘制。

## 3. 总体架构

[主题准备与主题运行时](architecture/overview.md#主题能力的依赖方向)并列。前者从定义和有序主题层得到快照，后者从就绪快照和有效外观开始。二者都能独立使用，共享设计值、只读快照和差异比较能力。应用决定是否衔接它们，以及是否选用协调者。

[能力依赖图](architecture/overview.md)表达谁使用谁；[构建目标图](engineering/build-and-platforms.md#工程与组件边界)表达谁链接谁；[切换时序图](architecture/appearance-management.md#正常切换的执行顺序)表达先做什么。三者都不能用来推断对象所有权。

## 4. 核心模块

逻辑职责不与公开类、目录或构建目标一一对应。评审新能力时先查[职责分工](architecture/overview.md#职责分工)和[不得引入的反向依赖](architecture/overview.md#评审时重点排除的反向依赖)。

| 责任方 | 决策与职责 | 对应边界 |
| --- | --- | --- |
| 应用或受委托的上层 | 选择主题来源、共享范围、外观授权、恢复和保存策略 | [资源访问](architecture/extension-boundaries.md#外部主题的信任边界)、[保存与恢复](architecture/theme-coordination.md#配置保存与启动恢复) |
| 样式库或设计系统 | 约定 Token 语义和视觉规则；代理样式的基底要求由样式库说明 | [标准设计系统也是可选上层](architecture/extension-boundaries.md#标准设计系统的交付责任)、[共享计算与视觉策略](architecture/style-integration.md#通用计算与视觉策略) |
| 使用者与消费者 | 使用者说明本次必须解析的项；消费者决定能否采用结果、如何绘制和刷新 | [已知需求与缺值原因](architecture/token-system.md#未知设计类型与实际依赖)、[消费者兼容性](architecture/style-integration.md#消费者兼容性与样式过渡隔离) |
| 平台与后端 | 平台报告事实；适配层核实能力、按授权执行并报告实际影响 | [系统外观不可用](architecture/theme-model.md#系统外观不可用时的回退)、[后端连带变化](architecture/appearance-management.md#后端能力与外观连带变化) |
| 扩展提供者与宿主 | 提供者说明依赖，宿主统筹插件存活，持有者保证使用期有效 | [运行时依赖](architecture/style-lifecycle.md#创建输入与运行时依赖)、[插件存活](architecture/style-lifecycle.md#插件的存活责任) |

主题准备校验数据和已声明的需求，主题上下文维护已生效状态。核心提供通用的[操作结果与诊断机制](architecture/extension-boundaries.md#操作结果与诊断责任)。这些能力不替表中各方选择策略。

## 5. 主题模型

[主题模型](architecture/theme-model.md)区分编辑、准备和生效。补丁表达修改意图，变更集表达快照的实际差异。每个[主题上下文](architecture/theme-runtime.md)持有自己的已生效状态和版本。共享主题不要求共享上下文；预览状态隔离也不保证后端支持局部呈现。

[主题管理器](architecture/theme-coordination.md)可选，只协调一个由外部持有的上下文。期望状态、已生效状态和已保存配置可能不同。

## 6. Design Token 体系

一份主题能否共享，取决于它能否满足各样式库的使用需求。三个样式库的开发者可以[共同约定一份 Token 契约](architecture/token-system.md)，也可以各用各的。没有显式契约仍能处理数据，但使用同一套 StyleCore 不能证明主题兼容。跨设计类型的转换由[上层显式适配](architecture/token-system.md#显式主题适配)。

## 7. 样式引擎与继承策略

[样式库决定绘制、度量和继承方式](architecture/style-integration.md)。具体的代理样式可以明确要求 Fusion，但必须取得独立、可交接的基础样式实例。无法提供时报告失败，不能接管应用当前的样式或代选其他实现。授权[发现或创建样式](architecture/style-lifecycle.md)不等于授权安装，安装也不等于持续管理。

## 8. 运行时切换流程

[正常切换](architecture/appearance-management.md#正常切换的执行顺序)按准备、内部提交、可选的后端应用、发布推进。准备或内部提交失败时不发布候选状态。内部提交确有变化时，即使后端失败、部分完成或延迟，也要发布一次变更。无变化提交不递增状态版本、不发布主题状态变更。配置保存不阻塞发布。

[应用按维度、范围和期限授权](architecture/appearance-management.md#按维度授权外观管理)，默认不管理。只授权一次修改选区色，不允许顺带替换样式、重设字体、覆盖其余颜色或在以后继续写入。

## 9. 工程组织与品牌命名

仓库名为 `x76c-style-core`，CMake 项目和包名为 `X76CStyleCore`。[构建与平台](engineering/build-and-platforms.md)约定 C++17、按 Qt 主版本独立构建、默认只构建核心。`X76C::StyleWidgets` 公开依赖 `X76C::StyleCore`，核心不能反向依赖 Widgets。见[目标命名和源码布局](engineering/project-layout.md)及[代码风格](coding-style.md)。

[渐进接入 Qt 5.15 项目](architecture/extension-boundaries.md#qt-515-接入与渐进迁移)不要求整体替换 EyTheme。旧接口、格式和视觉兼容留在核心之外，外观管理职责按实际写入目标移交。

## 10. 与 KDE 的关系

| 参考模块 | 借鉴方向 |
| --- | --- |
| KColorScheme | 语义化颜色及配色方案 |
| Kirigami Platform | 平台主题抽象、度量与状态 |
| KConfig | 配置与持久化 |
| KIconThemes | 图标主题与资源 |
| Breeze QStyle | 具体绘制与几何计算 |
| Qt QStyleFactory / QApplication | 样式创建与应用集成 |

KDE 的共享能力分布在多个库及平台集成模块中。StyleCore 提供可选的主题协调入口和可独立使用的 Token 处理机制，不要求照搬 KDE 的拆库方式。此处是架构借鉴，不表示 KDE 模块之间存在统一的严格依赖链，也不意味着项目必须依赖 KDE。

## 11. 实施路线

### 首期交付范围

[首期范围](roadmap/first-milestone.md#首期交付范围)以三个可独立运行的示例为准，不要求完整的主题管理器、主题仓库、动态插件发现或标准设计系统。

### 三条首期验收路径

-   [A · 独立处理主题数据](roadmap/first-milestone.md#a--独立处理主题数据)：没有 Widgets、上下文和管理器也能生成和比较快照。
-   [B · 保留应用自己的样式](roadmap/first-milestone.md#b--保留应用自己的样式)：应用只授权一次选区换色，其他选择不变。
-   [C · 两个独立样式共享主题](roadmap/first-milestone.md#c--两个独立样式共享主题)：两种样式共用契约和上下文，各自绘制并决定是否采用新状态；一方拒绝不影响另一方，恢复时不遗漏变化。

| 阅读目的 | 去哪里查 |
| --- | --- |
| 确认必须通过的环境、接入方式和示例 | [首期验收](roadmap/first-milestone.md) · [构建验收](validation/build.md) |
| 查已确认的接口、值语义与内部实现选择 | [TokenId](design/token-id.md) · [操作结果](design/operation-results.md) · [诊断](design/diagnostics.md) · [诊断参数](design/diagnostic-arguments.md) |
| 区分预期行为和现有证据 | [接口验收](validation/api.md)、[分阶段场景](validation/scenarios.md)是待验证条件；[工具链探测与原型](validation/experiments.md)只说明记录中的样本。 |

## 12. 待确认决策

[施工前优先确认的四项问题与后续专题](roadmap/open-questions.md)分开跟踪。功能规格和施工任务按[项目约定](agents/issue-tracker.md)进入 GitHub Issues，不在架构正文中展开。

## 13. 项目简介

**中文：** 面向独立 Qt 样式库的共享基础设施，提供设计 Token 处理、主题状态与可选的外观协调能力。

**English:** Shared infrastructure for independent Qt style libraries, with design tokens, theme state, and optional appearance management.

## 如何维护基线

-   单一领域用语以[术语表](../GLOSSARY.md)为准。专题正文维护当前约束，[决策记录](adr/README.md)解释取舍，复盘清单保留原始问题和结论。
-   影响职责、依赖方向、使用者选择权、全局副作用或交付范围时，按[复盘规则](architecture-review.md#如何使用)追加议题。若与既有决策冲突，先指出编号及重议理由，再讨论是否改变基线。
-   确认变更后同步相关专题、交付范围与验收条件，必要时记录 ADR。修改接口细节、实验数据或工程环境时，更新对应文档，不据此扩大首期范围。
