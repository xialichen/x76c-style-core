# 工程与详细设计待办

[架构基线](../X76C-StyleCore.md) · [首期三条路径](first-milestone.md#三条首期验收路径) · [架构复盘清单](../architecture-review.md) · [工单约定](../agents/issue-tracker.md)

**职责、依赖、选择权和首期范围的讨论统一在[架构复盘清单](../architecture-review.md)逐项跟踪。** 本页保留详细设计、功能规格、工程与发布问题，按对应工作启动时机处理。勾选表示问题已有结论，须附上结论或对应记录的链接；不表示实现通过验收。不把全部后续问题作为首期开工条件。

## 首期施工前优先确认

以下保留[施工前提](specification-closeout.md#施工前提)中的原问题，按[首期联合验收](../validation/first-milestone.md)及[预览版平台政策](../engineering/platform-support.md)区分工程证据和支持承诺。

- [x] Windows 正式支持从仍在常规支持期的 Windows 11 x64 开始。Windows 10 x64 和已结束常规支持的 Windows 11 x64 尽力兼容。见[平台支持政策](../engineering/platform-support.md#如何判断目标环境)。
- [x] 首期[四环境结果](../validation/first-milestone.md#四环境结果)：Windows 验证 Qt 5.15.2、6.5.3，Linux 验证 Qt 5.15.16、6.5.3。Linux 的[独立维护清单](../../tools/qt65-linux/)与公共工程隔离。
- [x] [首期三种内置设计类型](../architecture/token-system.md#内置与自定义设计类型)的单位、范围、精度及相等性已确认，均采用整体替换，不使用专用合并规则。见 [SPEC-01 讨论结论](specification-plan.md#spec-01-讨论结论)。
- [x] 路径 C 仅由有权者显式移动独占句柄。接管前检查已知归属冲突；拒绝时保留原持有者的处置权，接管后由代理清理。见[交接入口](../../examples/StylePreviewHost/BaseDelivery.h)和[失败对照](../validation/spec-08-runs.md)。这不是通用工厂或应用安装接口。

## 分专题继续讨论

### 资源、工具与标准设计系统

[标准设计系统](../architecture/extension-boundaries.md#标准设计系统的交付责任)、[图标资源](../architecture/extension-boundaries.md#图标主题与资源)与[通用计算和视觉策略](../architecture/style-integration.md#通用计算与视觉策略)的职责已确认。发布形式和图标加载细节留待工程规划与详细设计，具体辅助能力按实际复用需求评估。

### 后端应用与平台

[系统外观回退](../architecture/theme-model.md#系统外观不可用时的回退)、[后端授权](../architecture/appearance-management.md#后端能力与外观连带变化)、[局部主题](../architecture/theme-runtime.md#主题上下文的作用域)与[共享目标协调](../architecture/appearance-management.md#共享外观写入目标的协调)的职责已确认。以下问题留待后端详细设计。

- [x] 首期 Widgets 单次请求由宿主确认请求仍有效并提供本次授权，写入前重新检查整组目标；区分提交内容、应用回读和连带变化，独立恢复须重新授权。见[单次应用、复核与补救](../validation/spec-06-runs.md)及[组合回归](../../tests/integration/FirstJoint/)。
- [ ] 持续管理外观时，各后端如何识别操作批次的边界，并区分外部修改、自身操作及 Qt 连带变化？
- [ ] 跨后端或长期保存重试请求时，协调者如何标识和比较应用目标？一次性请求的复核不提供通用的持久标识。
- [ ] 同时更换 QStyle、调色板和字体时，Qt Widgets 适配层应按什么顺序调用各项设置，如何处理期间的原生事件？
- [ ] Qt Widgets 适配层如何按应用选择关联窗口或控件与主题上下文？

### 类型与主题数据

跨设计类型的转换由[上层显式适配](../architecture/token-system.md#显式主题适配)，首期不引入通用转换体系。[外部主题的信任边界](../architecture/extension-boundaries.md#外部主题的信任边界)已确认，加载器的具体限额与执行方式留待详细设计。

- [x] [ThemeContext](../../src/core/theme/ThemeContext.cpp) 注册并通过信号交付可保留的只读 [ThemeStateChangePtr](../../src/core/include/x76c/style/ThemeStateChange.h)。Qt 5.15 不单独注册 `TokenId`，只传递标识时也可由宿主[注册自己的事件载体](../../tests/core/TokenIdQueueTest.cpp)。
- [x] [完整类型标识](../architecture/token-system.md#类型标识与重复注册)的命名空间和局部名称分别为非空文本，按原文区分大小写。
- [ ] 如何为第三方类型开发者提供可复用的设计类型契约测试？
- [x] [类型身份](../architecture/token-system.md#类型身份与跨注册表比较)随不可变定义传递，内置种类跨表一致，自定义类型须共享定义，不能按名称推断。
- [ ] 外部加载器如何设置与执行标识长度、文件大小、Token 数量等资源限额？

### 样式与插件

[创建输入与运行时依赖](../architecture/style-lifecycle.md#创建输入与运行时依赖)、[插件的存活责任](../architecture/style-lifecycle.md#插件的存活责任)与 [EyTheme 兼容责任和写入移交](../architecture/extension-boundaries.md#eytheme-兼容责任与写入移交)已确认。以下问题在相应能力进入设计时处理。

- [x] 安装前的基础样式交付由宿主和具体样式说明各自的必需条件。区分推荐、冲突、创建输入不足、实际不符和无法确认；见[指定供应](../../examples/StylePreviewHost/BaseSelection.h)与[创建条件](../../examples/StylePreviewHost/BusinessSupply.h)。
- [ ] 将来需要公共样式创建接口时，如何跨实现表达创建要求并报告缺少的输入？
- [ ] 样式工厂的返回类型如何表达独立所有权？安装交接与非拥有式观测如何避免重复释放和悬空引用？
- [ ] 样式标识如何表示和持久化？是否支持简短名称查找，来源及局部标识的命名与大小写规则如何约定？
- [ ] 静态样式元数据如何组织和校验？调用者如何指定发现范围并授权运行时发现？
- [ ] 接入插件来源时，如何验证插件实现的有效期覆盖依赖对象的释放、异步任务、回调与延期清理？
- [ ] 首个实际样式引擎的设计语言、名称及绘制覆盖范围。

### 工程与发布

[首期版本定位与发布策略](first-release.md)已落实到 [0.1.0 — Developer Preview](https://github.com/xialichen/x76c-style-core/releases/tag/v0.1.0)。后续先收集[实际接入反馈](https://github.com/xialichen/x76c-style-core/issues/new/choose)，再评估是否需要共享机制；下列未决问题不等于下一版功能承诺。

- [ ] 外部主题文件格式与兼容策略如何确定？
- [x] [公共契约范围](../engineering/public-contract.md)：核心和 Widgets 均包括对消费者公开的 C++ 接口、行为及工程接入约定；各发行版本须提供独立查阅入口。
- [x] [预览期兼容策略](../engineering/preview-compatibility.md)：同系列保持源码、行为和工程接入向后兼容。组件与头文件配套升级，重建受影响的消费方，不承诺跨发行版本 ABI 兼容。
- [x] [预览版编号与变更治理](../engineering/versioning.md)：首发版本为 `0.1.0`，按 `0.y` 划分兼容系列，修订版只作维护。正常移除前保留完整过渡系列，常规维护最新公开系列。发行内容不可变，逐版维护[变更记录](../../CHANGELOG.md)。
- [x] [平台支持政策](../engineering/platform-support.md)将维护责任和实际验证状态分开。正式支持动态 Qt 搭配两种 StyleCore 链接形式，静态 Qt 暂不承诺。
- [x] [首发平台复验](../engineering/platform-support.md#已有证据和首发门槛)：四组 Qt 5.15、6.5 基线和 Ubuntu + Qt 6.12.1 已实测，现行 Windows 11 x64 补验仅本版获豁免。
- [ ] 稳定发行阶段是否提供 ABI 兼容保证？如提供，适用哪些环境和期限？
- [x] 首期已按[结果选型原则](../design/operation-results.md#操作结果与结构化诊断)区分可复制单值、[主题准备的阶段产物](../../src/core/include/x76c/style/ThemePreparation.h)、[提交结论](../../src/core/include/x76c/style/ThemeSubmissionResult.h)、[实际换色结果](../../src/widgets/include/x76c/style/widgets/PaletteApplication.h)及[协调结果](../../src/widgets/include/x76c/style/widgets/PaletteSwitch.h)。不把独占候选塞入单值结果。
- [x] `Diagnostic` 和 `DiagnosticId` 的[受检创建、只读访问与域及码的文本约束](../design/diagnostics.md#创建与只读访问)。
- [x] 内置诊断的[强类型参数读取](../design/diagnostic-arguments.md#诊断参数集合与严格读取)采用具名函数，校验完整标识和参数契约后返回可选的强类型详情值，独立于[标识获取入口](../design/diagnostics.md#内置诊断标识的具名函数)。
- [x] [辅助诊断上下文、涉及对象和来源位置](../design/diagnostics.md#创建与只读访问)由 `DiagnosticContext` 分别提供。
- [ ] 公共接口中的容器、共享所有权和类型擦除如何按场景选择？
- [x] 本仓库采用 [MIT](../../LICENSE)，保留[第三方声明](../../THIRD_PARTY_NOTICES.md)。不另建公开仓库，公开时机由仓库所有者决定。
- [x] 所有者已完成[首发公开前核对](first-release.md#v6--开源许可与公开审查)，包括权利来源、历史、关联材料与第三方义务。
- [x] [首发范围与渠道](../engineering/versioning.md#首发交付范围)：原仓库已获授权公开，以 `v0.1.0` 标签和 GitHub Release 提供源码；不捆绑 Qt，不提供预编译 SDK，暂不向包管理器发布。
- [x] 项目与包版本统一。已复验[实际安装包选版及组件](https://github.com/xialichen/x76c-style-core/issues/170)、[独立消费](https://github.com/xialichen/x76c-style-core/issues/169)与[安装许可](https://github.com/xialichen/x76c-style-core/issues/158)。
- [x] [发行细节](first-release.md#发行细节)：首发以普通 Release 标为 Latest，使用附注标签和不可变发行保护，提供两种正式源码包及 `SHA256SUMS`。
- [x] 完成[技术汇验](https://github.com/xialichen/x76c-style-core/issues/171)并分别取得设置授权和发行批准。首发后已回读不可变状态、[发行和三件附件的证明](../engineering/versioning.md#正式源码包与校验)。
