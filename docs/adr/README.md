# 架构决策索引

[架构基线](../X76C-StyleCore.md) · [复盘问题与结论](../architecture-review.md) · [首期交付](../roadmap/first-milestone.md) · [待确认事项](../roadmap/open-questions.md)

按**决策影响的范围**查找，而不是按编号推断层次。左侧是取舍理由，右侧是相应正文。每份 ADR 只有一个主分类，分类不撤销决策，也不把后续能力变成首期要求。原编号保留，0081–0083 没有对应文件。

例如，ADR 0150 划分通用模型和诊断域的校验职责；ADR 0148 约定调用者如何批量提交和遍历；ADR 0146 选择内部存储。三者涉及同一种数据，约束对象不同。[原型对照](../validation/experiments.md#诊断参数集合的原型验证)解释选择依据，不定义性能承诺。

| 分类 | 份数 | 约束对象 |
| --- | ---: | --- |
| [架构与跨模块行为](#架构与跨模块行为) | 101 | 约束职责、依赖、选择权、状态一致性及扩展协议。 |
| [首期范围与工程基线](#首期范围与工程基线) | 19 | 约束验收范围、构建与消费方式。开发工具的选择不等于消费方必须使用同一环境。 |
| [接口与详细设计](#接口与详细设计) | 43 | 约束具体输入、类型、返回方式、生命周期或错误语义。功能规格和施工工单仍按[项目约定](../agents/issue-tracker.md)维护。 |
| [首期内部实现选择](#首期内部实现选择) | 5 | 记录私有表示，不将它提升为公共契约。混合记录中的公共保证仍然有效，例如 0139 要求显式构造，不向调用者暴露存储类型。 |
| 合计 | 168 | 仅统计现有的编号记录。 |

## 架构与跨模块行为

### 应用选择权与独立接入

| 决策与理由 | 对应正文 |
| --- | --- |
| [0001 · 由应用决定是否将全局外观交给 StyleCore 管理](0001-opt-in-appearance-management.md) | [2. 设计目标与边界](../X76C-StyleCore.md#2-设计目标与边界) |
| [0002 · 用外观预设组合样式引擎与主题](0002-separate-appearance-presets-from-themes.md) | [主题和外观的独立维度](../architecture/theme-model.md#主题和外观的独立维度) |
| [0075 · 主题准备与主题运行时并列，共享设计值和快照能力](0075-independent-theme-preparation-and-runtime.md) | [主题能力的依赖方向](../architecture/overview.md#主题能力的依赖方向) |
| [0088 · 仅用 Qt Core 和 Qt Gui 即可构建和使用主题核心](0088-theme-core-without-qt-widgets.md) | [Qt 模块依赖边界](../engineering/build-and-platforms.md#qt-模块依赖边界) |
| [0089 · 核心与 Widgets 分成两个物理库，共用一个组件化 CMake 包](0089-two-libraries-one-component-package.md) | [工程与组件边界](../engineering/build-and-platforms.md#工程与组件边界) |
| [0077 · 保留 Qt 5.15 接入路径，支持逐步替换 EyTheme](0077-qt-5-15-incremental-migration.md) | [Qt 5.15 接入与渐进迁移](../architecture/extension-boundaries.md#qt-515-接入与渐进迁移) |
| [0163 · EyTheme 兼容留在核心之外，按实际外观写入目标移交职责](0163-eytheme-compatibility-and-handover.md) | [EyTheme 兼容责任与写入移交](../architecture/extension-boundaries.md#eytheme-兼容责任与写入移交) |

### Token 契约与设计规则

| 决策与理由 | 对应正文 |
| --- | --- |
| [0003 · 由样式库开发者约定共享主题所需的 Token 契约](0003-library-defined-token-contracts.md) | [设计 Token 与契约](../architecture/token-system.md) |
| [0004 · 将标准设计系统作为 StyleCore 之上的可选层](0004-optional-standard-design-system.md) | [标准设计系统的交付责任](../architecture/extension-boundaries.md#标准设计系统的交付责任) |
| [0005 · 由 Token 契约决定分层和引用规则](0005-contract-defined-token-layers.md) | [通用机制与契约规则](../architecture/token-system.md#通用机制与契约规则) |
| [0006 · 处理 Token 不要求显式契约](0006-optional-token-contracts.md) | [数据合法性与契约兼容性](../architecture/token-system.md#数据合法性与契约兼容性) |
| [0007 · 保留原生存储类型，允许主题或契约声明设计类型](0007-token-type-sources.md) | [存储类型、设计类型与设计语义](../architecture/token-system.md#存储类型设计类型与设计语义) |
| [0008 · 设计类型冲突时判定契约不兼容](0008-design-type-conflicts.md) | [主题声明与契约要求](../architecture/token-system.md#主题声明与契约要求) |
| [0009 · 由 Token 契约决定如何处理额外 Token](0009-contract-extra-token-policy.md) | [额外 Token](../architecture/token-system.md#额外-token) |
| [0100 · 用 TokenId 标识 Token，强类型 Token 键只作可选辅助](0100-token-identity-and-optional-typed-keys.md) | [Token 标识与强类型键](../architecture/token-system.md#token-标识与强类型键) |
| [0101 · Token 名称用点分段，身份由完整标识确定](0101-segmented-token-names-flat-identity.md) | [点分段与独立标识](../architecture/token-system.md#点分段与独立标识) |
| [0103 · TokenId 不预设长度和分段上限，资源限额与命名约束分层处理](0103-token-id-limits-by-layer.md) | [标识规模与分层约束](../architecture/token-system.md#标识规模与分层约束) |
| [0154 · X76C 独立维护官方设计系统，与第三方使用相同的扩展能力](0154-official-design-system-stewardship.md) | [标准设计系统的交付责任](../architecture/extension-boundaries.md#标准设计系统的交付责任) |
| [0156 · 按复用范围划分通用计算与视觉策略](0156-share-mechanisms-not-visual-policy.md) | [通用计算与视觉策略](../architecture/style-integration.md#通用计算与视觉策略) |
| [0157 · 跨设计类型的转换由上层显式适配主题](0157-explicit-theme-adaptation.md) | [显式主题适配](../architecture/token-system.md#显式主题适配) |

### 主题准备、设计类型与快照

| 决策与理由 | 对应正文 |
| --- | --- |
| [0010 · 组合主题层后再校验契约并生成只读快照](0010-layered-theme-composition.md) | [从主题定义到主题快照](../architecture/theme-model.md#从主题定义到主题快照) |
| [0011 · 由设计类型决定 Token 合并策略，默认整体替换](0011-design-type-merge-policy.md) | [Token 合并策略](../architecture/token-system.md#token-合并策略) |
| [0012 · 内置通用设计类型，允许样式库扩展](0012-extensible-design-types.md) | [内置与自定义设计类型](../architecture/token-system.md#内置与自定义设计类型) |
| [0013 · 由使用者决定类型注册表的作用域和共享范围](0013-explicit-type-registry-scope.md) | [类型注册表的作用域](../architecture/token-system.md#类型注册表的作用域) |
| [0014 · 同一注册表内按完整类型标识判重，默认拒绝重复注册](0014-unique-design-type-identifiers.md) | [类型标识与重复注册](../architecture/token-system.md#类型标识与重复注册) |
| [0015 · 分离类型注册表的构建与使用，构建后只读](0015-immutable-type-registry.md) | [构建与使用](../architecture/token-system.md#构建与使用) |
| [0016 · 保留未知设计类型，按实际依赖判断主题能否应用](0016-preserve-unknown-design-types.md) | [未知设计类型与实际依赖](../architecture/token-system.md#未知设计类型与实际依赖) |
| [0017 · 分离有效主题定义与主题快照](0017-effective-theme-definition.md) | [从主题定义到主题快照](../architecture/theme-model.md#从主题定义到主题快照) |
| [0018 · 将主题补丁与修改目标及应用环境分离](0018-target-independent-theme-patches.md) | [主题补丁与修改目标](../architecture/theme-model.md#主题补丁与修改目标) |
| [0019 · 分离主题编辑与主题生效](0019-separate-theme-editing-and-activation.md) | [主题编辑与主题生效](../architecture/theme-model.md#主题编辑与主题生效) |
| [0020 · 用主题快照的差异描述实际变更，由消费者决定如何响应](0020-snapshot-based-theme-change-sets.md) | [主题变更集](../architecture/theme-model.md#主题变更集) |
| [0021 · 由设计类型判断解析值是否相等](0021-design-type-value-equality.md) | [设计值相等性](../architecture/theme-model.md#设计值相等性) |
| [0022 · 区分类型标识与类型身份，按身份判断设计值能否比较](0022-design-type-identity.md) | [类型身份与跨注册表比较](../architecture/token-system.md#类型身份与跨注册表比较) |
| [0031 · 设计值只表达数据，运行时资源由消费者管理](0031-separate-design-values-from-runtime-resources.md) | [设计值与运行时资源](../architecture/token-system.md#设计值与运行时资源) |
| [0032 · 所有设计类型遵守统一的线程安全契约](0032-design-type-thread-safety.md) | [设计类型的线程安全契约](../architecture/token-system.md#设计类型的线程安全契约) |

### 运行时、版本与订阅

| 决策与理由 | 对应正文 |
| --- | --- |
| [0023 · 主题上下文可独立创建、按需共享](0023-independent-theme-contexts.md) | [主题上下文的作用域](../architecture/theme-runtime.md#主题上下文的作用域) |
| [0024 · 由 ThemeContext 协调已就绪的主题状态切换](0024-theme-context-state-transitions.md) | [主题上下文的职责](../architecture/theme-runtime.md#主题上下文的职责) |
| [0025 · 创建 ThemeContext 时显式提供有效的初始快照](0025-explicit-initial-theme-snapshot.md) | [主题上下文的初始状态](../architecture/theme-runtime.md#主题上下文的初始状态) |
| [0026 · 由上层解析外观，主题上下文只持有并发布有效外观](0026-effective-appearance.md) | [外观偏好、系统外观与有效外观](../architecture/theme-model.md#外观偏好系统外观与有效外观) |
| [0027 · 以完整主题状态为单位，先提交再通知](0027-coherent-theme-state.md) | [主题状态与变更通知](../architecture/theme-runtime.md#主题状态与变更通知) |
| [0028 · 区分操作完成与主题状态变更](0028-no-op-theme-state-submissions.md) | [操作完成与无变化提交](../architecture/theme-runtime.md#操作完成与无变化提交) |
| [0029 · 同一主题上下文拒绝重入提交，调度由上层决定](0029-reject-reentrant-theme-submissions.md) | [重入提交](../architecture/theme-runtime.md#重入提交) |
| [0030 · 主题上下文遵循线程归属，跨线程调度由上层负责](0030-theme-context-thread-affinity.md) | [线程归属与跨线程交接](../architecture/theme-runtime.md#线程归属与跨线程交接) |
| [0033 · 分离上下文的状态版本与上层的请求标识](0033-state-revision-and-request-id.md) | [状态版本与请求标识](../architecture/theme-runtime.md#状态版本与请求标识) |
| [0034 · 主题状态变更通知携带本次提交的新状态和前后版本](0034-self-contained-theme-state-changes.md) | [不可变的状态变更通知](../architecture/theme-runtime.md#不可变的状态变更通知) |
| [0035 · 分离订阅时的初始状态同步与后续变更通知](0035-initial-state-synchronization.md) | [初始状态同步与后续订阅](../architecture/theme-runtime.md#初始状态同步与后续订阅) |
| [0036 · 用非拥有式订阅句柄管理单次订阅的生命周期](0036-subscription-handle-lifetime.md) | [订阅句柄与取消交付](../architecture/theme-runtime.md#订阅句柄与取消交付) |
| [0037 · 取消订阅立即生效，资源清理可以稍后完成](0037-nonblocking-subscription-cancellation.md) | [取消的生效时点与资源清理](../architecture/theme-runtime.md#取消的生效时点与资源清理) |

### 协调、外观解析、资源与保存

| 决策与理由 | 对应正文 |
| --- | --- |
| [0038 · 每个主题管理器只协调一个目标上下文](0038-single-context-theme-manager.md) | [主题管理器的协调范围](../architecture/theme-coordination.md#主题管理器的协调范围) |
| [0039 · 由外部创建并持有主题上下文](0039-externally-owned-theme-context.md) | [主题上下文的所有权](../architecture/theme-runtime.md#主题上下文的所有权) |
| [0040 · 建议每个主题上下文由一个协调者统筹，但不强制独占](0040-single-coordinator-without-exclusivity.md) | [协调来源与提交权限](../architecture/theme-coordination.md#协调来源与提交权限) |
| [0041 · 区分期望状态、派生数据与已生效状态](0041-desired-and-active-theme-state.md) | [期望配置与实际生效结果](../architecture/theme-coordination.md#期望配置与实际生效结果) |
| [0042 · 协调基准失效时拒绝隐式覆盖](0042-theme-manager-synchronization-baseline.md) | [协调基准与外部提交冲突](../architecture/theme-coordination.md#协调基准与外部提交冲突) |
| [0043 · 允许主题管理器以未协调状态创建，显式应用或采纳配置](0043-explicit-theme-manager-synchronization.md) | [协调状态与首次接入](../architecture/theme-coordination.md#协调状态与首次接入) |
| [0044 · 主题管理器只确认成功应用或采纳的配置](0044-transactional-theme-configuration.md) | [配置修改的事务边界](../architecture/theme-coordination.md#配置修改的事务边界) |
| [0045 · 主题切换分为准备、提交和发布三个阶段](0045-prepare-commit-publish.md) | [主题切换事务的三个阶段](../architecture/theme-coordination.md#主题切换事务的三个阶段) |
| [0151 · 主题仓库只管理主题资源，不接管用户配置和编辑草稿](0151-theme-repository-resource-boundary.md) | [主题仓库与用户配置](../architecture/extension-boundaries.md#主题仓库与用户配置) |
| [0152 · 主题生效、后端应用与配置保存分别报告结果](0152-independent-theme-persistence.md) | [配置保存与启动恢复](../architecture/theme-coordination.md#配置保存与启动恢复) |
| [0153 · 导入主题不授予访问其所引用资源的权限](0153-external-theme-trust-boundary.md) | [外部主题的信任边界](../architecture/extension-boundaries.md#外部主题的信任边界) |
| [0155 · 按指定图标主题查找资源，不要求切换全局图标主题](0155-independent-icon-lookup.md) | [图标主题与资源](../architecture/extension-boundaries.md#图标主题与资源) |
| [0158 · 跟随系统时由应用明确选择外观回退策略](0158-explicit-system-appearance-fallback.md) | [系统外观不可用时的回退](../architecture/theme-model.md#系统外观不可用时的回退) |

### 后端授权、事务与恢复

| 决策与理由 | 对应正文 |
| --- | --- |
| [0046 · 分离主题状态事务与后端应用的保证范围](0046-theme-activation-and-backend-application.md) | [主题生效与后端应用的保证范围](../architecture/appearance-management.md#主题生效与后端应用的保证范围) |
| [0047 · 在内部提交后、对外发布前应用后端外观](0047-apply-backend-after-commit-before-publish.md) | [正常切换的执行顺序](../architecture/appearance-management.md#正常切换的执行顺序) |
| [0048 · 后端失败不撤销已提交的主题状态，补偿由上层决定](0048-backend-failure-after-commit.md) | [提交后的后端结果与恢复](../architecture/appearance-management.md#提交后的后端结果与恢复) |
| [0049 · 后端重试只针对仍然有效的应用目标](0049-backend-retry-target.md) | [后端应用目标与重试有效性](../architecture/appearance-management.md#后端应用目标与重试有效性) |
| [0050 · 按外观维度独立授权，默认不管理](0050-per-dimension-appearance-management.md) | [按维度授权外观管理](../architecture/appearance-management.md#按维度授权外观管理) |
| [0051 · 外部修改造成偏离时，只暂停受影响维度的自动管理](0051-per-dimension-management-divergence.md) | [持续管理期间的差异处理](../architecture/appearance-management.md#持续管理期间的差异处理) |
| [0052 · 按维度以实际生效的后端结果为比较基准](0052-observed-backend-application-baseline.md) | [后端应用基准与观测状态](../architecture/appearance-management.md#后端应用基准与观测状态) |
| [0053 · 后端差异来源未明时暂停该维度的自动管理](0053-uncertain-appearance-management.md) | [持续管理期间的差异处理](../architecture/appearance-management.md#持续管理期间的差异处理) |
| [0054 · 按事件合并后端检查，自动写入前复核实际状态](0054-event-driven-backend-observation.md) | [后端状态复核的时机](../architecture/appearance-management.md#后端状态复核的时机) |
| [0055 · 由应用按维度显式选择如何建立首次后端应用基准](0055-explicit-backend-baseline-establishment.md) | [首次建立后端应用基准](../architecture/appearance-management.md#首次建立后端应用基准) |
| [0056 · 采纳后端现状不要求具备重建能力](0056-adopt-without-reproducibility.md) | [采纳现状与重新应用的能力边界](../architecture/appearance-management.md#采纳现状与重新应用的能力边界) |
| [0071 · 提交后延迟安装不挂起主题事务](0071-deferred-style-installation.md) | [延迟安装与事务边界](../architecture/appearance-management.md#延迟安装与事务边界) |
| [0159 · 接受后端连带变化不授予主动写入权限](0159-backend-side-effects-and-authorization.md) | [后端能力与外观连带变化](../architecture/appearance-management.md#后端能力与外观连带变化) |
| [0160 · 上下文隔离主题状态，共享外观写入由应用协调](0160-local-themes-and-shared-appearance-targets.md) | [主题上下文的作用域](../architecture/theme-runtime.md#主题上下文的作用域) |

### 样式来源、创建与交接

| 决策与理由 | 对应正文 |
| --- | --- |
| [0057 · 样式注册表只负责可选的样式发现与创建](0057-optional-style-registry.md) | [样式发现与创建](../architecture/style-lifecycle.md#样式发现与创建) |
| [0058 · 用来源标识和局部样式标识共同确定样式](0058-source-qualified-style-identifiers.md) | [样式标识与同名解析](../architecture/style-lifecycle.md#样式标识与同名解析) |
| [0059 · 样式发现不依赖样式实例化](0059-style-discovery-without-instantiation.md) | [样式描述与实例化边界](../architecture/style-lifecycle.md#样式描述与实例化边界) |
| [0060 · 样式发现优先读取静态元数据，主动加载插件须显式授权](0060-explicit-runtime-style-discovery.md) | [样式来源与发现授权](../architecture/style-lifecycle.md#样式来源与发现授权) |
| [0061 · 按来源隔离样式发现故障，返回可用描述和诊断](0061-isolated-style-discovery-results.md) | [部分发现结果与按来源诊断](../architecture/style-lifecycle.md#部分发现结果与按来源诊断) |
| [0062 · 用独立的样式创建上下文提供本次工厂输入](0062-style-creation-context.md) | [样式创建上下文](../architecture/style-lifecycle.md#样式创建上下文) |
| [0063 · 按样式需要提供创建输入，允许工厂声明创建要求](0063-on-demand-style-creation-inputs.md) | [创建要求与前置检查](../architecture/style-lifecycle.md#创建要求与前置检查) |
| [0064 · 基础样式由样式库或使用者选择，代理只接管独立实例](0064-proxy-base-style-ownership.md) | [代理样式的基础样式与所有权](../architecture/style-integration.md#代理样式的基础样式与所有权) |
| [0065 · 样式工厂交付独立新实例，安装时明确转移所有权](0065-style-instance-ownership-transfer.md) | [样式实例的交付与所有权](../architecture/style-lifecycle.md#样式实例的交付与所有权) |
| [0161 · 样式创建上下文只传递输入，不托管运行时依赖](0161-style-input-and-dependency-lifetimes.md) | [创建输入与运行时依赖](../architecture/style-lifecycle.md#创建输入与运行时依赖) |
| [0162 · 插件存活由宿主统筹，不能确认依赖已结束时不卸载](0162-plugin-lifetime-responsibilities.md) | [插件的存活责任](../architecture/style-lifecycle.md#插件的存活责任) |

### 样式绑定、就绪性与状态采用

| 决策与理由 | 对应正文 |
| --- | --- |
| [0066 · 推荐消费者通过非拥有式订阅保留最近有效主题状态](0066-consumers-retain-last-theme-state.md) | [消费者保留最近有效主题状态](../architecture/style-integration.md#消费者保留最近有效主题状态) |
| [0067 · 候选样式先用初始状态构造，提交后再绑定主题](0067-bind-styles-after-state-commit.md) | [候选样式的初始化与运行时主题绑定](../architecture/style-lifecycle.md#候选样式的初始化与运行时主题绑定) |
| [0068 · 由样式单独声明运行时主题绑定要求](0068-runtime-theme-binding-requirements.md) | [运行时主题绑定要求](../architecture/style-lifecycle.md#运行时主题绑定要求) |
| [0069 · 只安装能够立即工作的样式，不阻塞 GUI 线程等待就绪](0069-style-installation-readiness.md) | [安装就绪性](../architecture/style-lifecycle.md#安装就绪性) |
| [0070 · 分层确认样式就绪性，由安装方在交接前最终检查](0070-layered-style-readiness-checks.md) | [安装前的职责分工](../architecture/style-lifecycle.md#安装前的职责分工) |
| [0072 · 消费者检查主题兼容性，上层协调新旧样式的状态隔离](0072-consumer-compatibility-and-style-transition-isolation.md) | [消费者兼容性与样式过渡隔离](../architecture/style-integration.md#消费者兼容性与样式过渡隔离) |
| [0073 · 仅在消费者实际采用的状态与通知起点一致时复用差异](0073-consumer-revision-continuity.md) | [版本连续性与差异恢复](../architecture/style-integration.md#版本连续性与差异恢复) |
| [0074 · 消费者单调采用状态版本，使用异步结果前复核实际依赖](0074-monotonic-consumer-revisions.md) | [消费者的版本单调采用与差异恢复](../architecture/style-integration.md#消费者的版本单调采用与差异恢复) |

### 诊断协议与领域责任

| 决策与理由 | 对应正文 |
| --- | --- |
| [0095 · 用显式结果报告可预期的失败，区分操作结果与诊断](0095-explicit-results-and-structured-diagnostics.md) | [操作结果与结构化诊断](../design/operation-results.md#操作结果与结构化诊断) |
| [0096 · 用诊断域与域内诊断码共同标识问题](0096-domain-scoped-diagnostic-identifiers.md) | [诊断标识与扩展边界](../design/diagnostics.md#诊断标识与扩展边界) |
| [0097 · 诊断采用三级严重程度，与操作结果和日志分离](0097-diagnostic-severity-and-logging.md) | [诊断严重程度与日志](../design/diagnostics.md#诊断严重程度与日志) |
| [0098 · 诊断保留英文开发者说明，用户可见消息由上层本地化](0098-diagnostic-messages-and-localization.md) | [诊断内容与本地化](../design/diagnostics.md#诊断内容与本地化) |
| [0099 · 公开诊断参数属于 API 契约，辅助上下文可独立演进](0099-public-diagnostic-argument-contracts.md) | [诊断参数的兼容性](../design/diagnostics.md#诊断参数的兼容性) |
| [0136 · 第三方扩展诊断参数契约，不向公共参数中放入任意业务对象](0136-diagnostic-argument-extension-boundary.md) | [诊断参数的扩展边界](../architecture/extension-boundaries.md#诊断参数的扩展边界) |
| [0150 · 通用诊断只校验共同结构，具体规则由各诊断域负责](0150-diagnostic-validation-responsibilities.md) | [操作结果与诊断责任](../architecture/extension-boundaries.md#操作结果与诊断责任) |

## 首期范围与工程基线

### 交付与兼容目标

| 决策与理由 | 对应正文 |
| --- | --- |
| [0076 · 首期用三条接入路径验证基础能力](0076-first-milestone-three-integration-paths.md) | [首期交付范围](../roadmap/first-milestone.md#首期交付范围) |
| [0164 · 首次公开预览以独立接入为门槛，不等待特定下游完成迁移](0164-independent-developer-preview.md) | [首期版本定位](../roadmap/first-release.md#v1--版本定位与交付目标) |
| [0165 · 按使用者能依赖的约定划定公共契约](0165-consumer-facing-public-contract.md) | [公共契约边界](../engineering/public-contract.md) |
| [0166 · 预览兼容系列保证重新构建后的向后兼容，不保证跨版本二进制替换](0166-preview-rebuild-compatibility.md) | [开发者预览版兼容策略](../engineering/preview-compatibility.md) |
| [0168 · 按 0.y 划分预览兼容系列，修订版只做兼容维护](0168-preview-version-lines.md) | [预览版编号与变更治理](../engineering/versioning.md) |
| [0170 · 预览版安装包按次版本匹配兼容系列](0170-preview-package-version-matching.md) | [安装包版本查找](../engineering/versioning.md#安装包版本查找) |
| [0171 · 正式源码包按上传文件校验，不依赖平台按需压缩的字节](0171-release-asset-integrity.md) | [正式源码包与校验](../engineering/versioning.md#正式源码包与校验) |
| [0078 · 首期用同一份源码支持 Qt 5.15 与 Qt 6，分别构建](0078-qt5-qt6-shared-source-separate-builds.md) | [Qt 版本支持与构建边界](../engineering/build-and-platforms.md#qt-版本支持与构建边界) |
| [0079 · 统一以 C++17 为最低语言标准](0079-cxx17-minimum-standard.md) | [C++ 语言基线](../engineering/build-and-platforms.md#c-语言基线) |
| [0080 · 分离 CMake 消费兼容目标与开发环境基线](0080-cmake-consumer-and-development-baselines.md) | [CMake 版本与接入方式](../engineering/build-and-platforms.md#cmake-版本与接入方式) |
| [0084 · 首期只验收 Windows x64 和 Linux x64，其他目标按需验证](0084-first-milestone-windows-linux-x64.md) | [首期平台与按需验证范围](../engineering/build-and-platforms.md#首期平台与按需验证范围) |
| [0169 · 首发保留最低兼容基线，另验处于常规支持期的环境](0169-platform-support-and-release-verification.md) | [平台支持与首发补验](../engineering/platform-support.md) |
| [0085 · Qt 6 系列最低支持 Qt 6.5](0085-qt6-minimum-6-5.md) | [Qt 版本支持与构建边界](../engineering/build-and-platforms.md#qt-版本支持与构建边界) |
| [0086 · Windows 日常开发优先使用 MSVC v143](0086-windows-msvc-v143-development.md) | [Windows x64 开发与验证环境](../engineering/build-and-platforms.md#windows-x64-开发与验证环境) |
| [0087 · Linux 开发使用 GCC、Ninja Multi-Config 和相互隔离的 vcpkg 动态 Qt](0087-linux-gcc-isolated-dynamic-qt.md) | [Linux x64 开发与验证环境](../engineering/build-and-platforms.md#linux-x64-开发与验证环境) |

### 工程组织与构建选项

| 决策与理由 | 对应正文 |
| --- | --- |
| [0090 · 统一工程命名，用子命名空间和头文件路径区分后端](0090-project-and-backend-naming.md) | [工程与公开接口命名](../engineering/project-layout.md#工程与公开接口命名) |
| [0091 · 两个库统一选择链接形式，默认动态，也支持静态](0091-unified-static-or-shared-build.md) | [静态与动态构建](../engineering/build-and-platforms.md#静态与动态构建) |
| [0092 · 默认只构建核心库，完整开发预设显式启用可选能力](0092-minimal-build-explicit-development-presets.md) | [构建选项与开发预设](../engineering/build-and-platforms.md#构建选项与开发预设) |
| [0093 · 按物理库划分源码根目录和公共头文件入口](0093-per-library-source-roots.md) | [按物理库组织源码](../engineering/project-layout.md#按物理库组织源码) |

## 接口与详细设计

### 接口选型与前置条件

| 决策与理由 | 对应正文 |
| --- | --- |
| [0094 · 公共 API 结合 Qt 领域类型与 C++17 语义](0094-qt-domain-types-and-cxx17-api-semantics.md) | [公共 API 的类型与语义](../design/operation-results.md#公共-api-的类型与语义) |
| [0167 · 业务决策依赖的公开结果枚举默认封闭](0167-closed-operation-outcomes.md) | [结果枚举与扩展](../engineering/preview-compatibility.md#结果枚举与扩展) |
| [0119 · 按接口约定快速失败，复用 Qt 致命消息机制](0119-explicit-fail-fast-via-qt.md) | [公共接口的快速失败边界](../design/operation-results.md#公共接口的快速失败边界) |

### Token 标识与解析

| 决策与理由 | 对应正文 |
| --- | --- |
| [0102 · TokenId 使用区分大小写的 ASCII 点分段语法](0102-case-sensitive-ascii-token-ids.md) | [TokenId 的字符与匹配规则](../architecture/token-system.md#tokenid-的字符与匹配规则) |
| [0104 · 在创建时校验 TokenId，成功得到的标识始终合法](0104-validate-token-ids-at-creation.md) | [创建时校验 TokenId](../design/token-id.md#创建时校验-tokenid) |
| [0105 · TokenId 不提供默认构造，Qt 5 队列传递使用事件载体](0105-token-id-qt5-metatype-boundary.md) | [TokenId 的默认构造与 Qt 5 互操作](../design/token-id.md#tokenid-的默认构造与-qt-5-互操作) |
| [0106 · TokenId 的移动构造与移动赋值保留源标识](0106-token-id-source-preserving-moves.md) | [TokenId 的复制与移动](../design/token-id.md#tokenid-的复制与移动) |
| [0107 · TokenId 按完整名称判等和排序，哈希值不代表身份](0107-token-id-comparison-and-hashing.md) | [TokenId 的比较与哈希](../design/token-id.md#tokenid-的比较与哈希) |
| [0109 · TokenId 显式接受 Qt 文本和字节输入，按值导出完整名称](0109-explicit-token-id-text-conversions.md) | [TokenId 的显式文本转换](../design/token-id.md#tokenid-的显式文本转换) |
| [0110 · TokenId 专用字面量入口在 C++17 编译期拒绝非法标识](0110-compile-time-token-id-literals.md) | [TokenId 字面量的编译期校验](../design/token-id.md#tokenid-字面量的编译期校验) |
| [0111 · 用 X76C_TOKEN_ID 作为 TokenId 的受检字面量入口](0111-token-id-literal-macro.md) | [TokenId 字面量的编译期校验](../design/token-id.md#tokenid-字面量的编译期校验) |
| [0112 · TokenId 用带 `[[nodiscard]]` 的 parse 重载解析动态输入](0112-token-id-dynamic-parse.md) | [TokenId 的动态解析入口](../design/token-id.md#tokenid-的动态解析入口) |
| [0129 · TokenId 动态解析按可区分的失败原因报告诊断](0129-token-id-parse-diagnostic-categories.md) | [TokenId 动态解析的诊断分类](../design/token-id.md#tokenid-动态解析的诊断分类) |
| [0131 · TokenId 动态解析只报告首个语法错误，默认不保留完整输入](0131-token-id-first-error.md) | [TokenId 动态解析的诊断分类](../design/token-id.md#tokenid-动态解析的诊断分类) |
| [0132 · TokenId 解析诊断按原始输入单元定位](0132-token-id-input-coordinates.md) | [TokenId 解析诊断的公开参数](../design/token-id.md#tokenid-解析诊断的公开参数) |
| [0133 · 优先报告可直接判定的 TokenId 表示能力问题](0133-token-id-representation-precheck.md) | [TokenId 动态解析的诊断分类](../design/token-id.md#tokenid-动态解析的诊断分类) |

### 单值结果

| 决策与理由 | 对应正文 |
| --- | --- |
| [0113 · 用 `Result<T>` 表达可失败的单值操作，不取代专用领域结果](0113-single-value-results.md) | [单值结果与适用边界](../design/operation-results.md#单值结果与适用边界) |
| [0114 · 用具名工厂创建单值结果，禁止无值也无诊断的空结果](0114-result-named-factories.md) | [单值结果的具名工厂](../design/operation-results.md#单值结果的具名工厂) |
| [0115 · 单值失败结果要求一条明确的失败原因，可附加其他诊断](0115-result-required-failure-reason.md) | [单值结果的具名工厂](../design/operation-results.md#单值结果的具名工厂) |
| [0116 · 单值结果分别提供失败原因和全部诊断的只读访问](0116-result-diagnostic-access.md) | [失败原因与完整诊断集合](../design/operation-results.md#失败原因与完整诊断集合) |
| [0117 · 单值结果提供只读借用，禁止借用临时结果的内部数据](0117-result-read-only-borrows.md) | [单值结果的只读访问与借用期限](../design/operation-results.md#单值结果的只读访问与借用期限) |
| [0118 · 对无值结果调用 value() 时快速失败](0118-result-value-fail-fast.md) | [无值时调用 value() 的处理](../design/operation-results.md#无值时调用-value-的处理) |
| [0120 · 单值结果的五个只读接口承诺 noexcept](0120-result-noexcept-observers.md) | [单值结果的只读访问与借用期限](../design/operation-results.md#单值结果的只读访问与借用期限) |
| [0121 · 首期单值结果只承载可复制的值](0121-copyable-result-values.md) | [单值结果与适用边界](../design/operation-results.md#单值结果与适用边界) |
| [0122 · 单值结果支持整体赋值，不要求值类型可赋值](0122-result-strong-whole-assignment.md) | [单值结果的复制、移动与整体赋值](../design/operation-results.md#单值结果的复制移动与整体赋值) |
| [0123 · 移动单值结果时保留源对象的完整内容](0123-result-source-preserving-moves.md) | [单值结果的复制、移动与整体赋值](../design/operation-results.md#单值结果的复制移动与整体赋值) |
| [0125 · 单值结果的跨线程能力取决于所含数据](0125-result-threading-follows-payload.md) | [单值结果的共享与线程边界](../design/operation-results.md#单值结果的共享与线程边界) |

### 诊断标识与参数值

| 决策与理由 | 对应正文 |
| --- | --- |
| [0127 · 诊断构造即完整，读取不依赖原始输入](0127-self-contained-diagnostic-values.md) | [诊断的值语义与生命周期](../design/diagnostics.md#诊断的值语义与生命周期) |
| [0128 · 用独立的 DiagnosticId 表达完整诊断标识](0128-diagnostic-id-value.md) | [诊断标识与扩展边界](../design/diagnostics.md#诊断标识与扩展边界) |
| [0130 · 诊断标识用稳定的文本对，内置诊断提供具名入口](0130-textual-diagnostic-ids.md) | [诊断标识与扩展边界](../design/diagnostics.md#诊断标识与扩展边界) |
| [0134 · 内置诊断通过命名空间中的具名函数按值取得标识](0134-named-diagnostic-id-functions.md) | [内置诊断标识的具名函数](../design/diagnostics.md#内置诊断标识的具名函数) |
| [0137 · 诊断参数值独立封装，构造和读取都精确匹配类型](0137-exact-diagnostic-argument-values.md) | [诊断参数值与支持的类型](../design/diagnostic-arguments.md#诊断参数值与支持的类型) |
| [0138 · 诊断参数首期支持六种基础类型和独立的输入单位枚举](0138-diagnostic-argument-type-set.md) | [诊断参数值与支持的类型](../design/diagnostic-arguments.md#诊断参数值与支持的类型) |
| [0140 · 移动保留原诊断参数值，整体赋值提供强异常保证](0140-preserve-diagnostic-argument-values.md) | [诊断参数值的复制与整体替换](../design/diagnostic-arguments.md#诊断参数值的复制与整体替换) |
| [0141 · 诊断参数值通过独立类型标识和只读借用访问](0141-diagnostic-argument-type-and-borrow.md) | [诊断参数值的类型查询与只读借用](../design/diagnostic-arguments.md#诊断参数值的类型查询与只读借用) |

### 参数集合与创建结果

| 决策与理由 | 对应正文 |
| --- | --- |
| [0135 · 用独立的只读参数集合提供严格查询和内置诊断的强类型读取](0135-strict-diagnostic-arguments.md) | [诊断参数集合与严格读取](../design/diagnostic-arguments.md#诊断参数集合与严格读取) |
| [0142 · 诊断参数集合允许为空，按输入顺序校验并整体交付](0142-diagnostic-arguments-creation.md) | [诊断参数集合的创建与校验](../design/diagnostic-arguments.md#诊断参数集合的创建与校验) |
| [0143 · 诊断参数先按名称查找，再按类型借用](0143-diagnostic-arguments-read-only-lookup.md) | [诊断参数集合的查找与遍历](../design/diagnostic-arguments.md#诊断参数集合的查找与遍历) |
| [0144 · 诊断参数集合用专用创建结果报告输入错误](0144-diagnostic-arguments-creation-result.md) | [诊断参数集合的专用创建结果](../design/diagnostic-arguments.md#诊断参数集合的专用创建结果) |
| [0145 · 用独立的诊断参数输入项和批量工厂替代构建器](0145-diagnostic-argument-entry-batch.md) | [诊断参数集合的创建与校验](../design/diagnostic-arguments.md#诊断参数集合的创建与校验) |
| [0147 · 只有集合创建入口产生结果，两个分支对称借用](0147-diagnostic-arguments-creation-branches.md) | [诊断参数集合的专用创建结果](../design/diagnostic-arguments.md#诊断参数集合的专用创建结果) |
| [0148 · 诊断参数用 QVector 批量提交，用独立的只读前向迭代器遍历](0148-diagnostic-arguments-batch-and-iteration.md) | [诊断参数集合的创建与校验](../design/diagnostic-arguments.md#诊断参数集合的创建与校验) |
| [0149 · 移动保留诊断参数集合及创建结果，整体替换提供强异常保证](0149-diagnostic-arguments-preserving-replacement.md) | [诊断参数集合及创建结果的值语义](../design/diagnostic-arguments.md#诊断参数集合及创建结果的值语义) |

## 首期内部实现选择

### 值存储与共享

| 决策与理由 | 对应正文 |
| --- | --- |
| [0108 · TokenId 首期用 QByteArray 存储，公共接口不依赖内部表示](0108-token-id-private-byte-array-storage.md) | [TokenId 的内部存储边界](../design/token-id.md#tokenid-的内部存储边界) |
| [0124 · 单值结果共享不可变数据，对外只承诺值语义](0124-shared-immutable-result-data.md) | [单值结果的共享与线程边界](../design/operation-results.md#单值结果的共享与线程边界) |
| [0126 · 单值结果首期统一用 std::shared_ptr 保存不可变数据](0126-uniform-result-shared-storage.md) | [单值结果的首期存储实现](../design/operation-results.md#单值结果的首期存储实现) |
| [0139 · 诊断参数值显式构造，首期私有存储采用 std::variant](0139-explicit-variant-diagnostic-argument-values.md) | [诊断参数值的构造边界](../design/diagnostic-arguments.md#诊断参数值的构造边界) |
| [0146 · 诊断参数集合首期用 QVector 连续存储并线性查找](0146-diagnostic-arguments-vector-storage.md) | [诊断参数集合的首期存储](../design/diagnostic-arguments.md#诊断参数集合的首期存储) |

## 维护索引

新增或调整记录时同步本页的分类、链接与计数。[探测与临时原型](../validation/experiments.md)只记录已有证据，正式验收条件见[首期路线](../roadmap/first-milestone.md#配套验收)。实验本身不构成新增 ADR 的理由。
