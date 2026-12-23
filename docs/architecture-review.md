# X76C StyleCore 架构复盘清单

**本轮复盘完成：18/18，当前无待讨论项。** 勾选表示职责边界已有结论，不表示功能已经实现或通过验收。新问题按[记录规则](#新问题与记录方式)追加。

复盘的标准是：**应用能否只使用它需要的能力，样式库能否保留自己的设计选择？** EyTheme 的问题不在于用了 Fusion，而在于应用只想换色，底层却替它换了样式。把 Fusion 改成可配置的默认值，仍然没有归还这项决定权。

[架构基线](X76C-StyleCore.md) · [模块职责](architecture/overview.md#职责分工) · [术语表](../GLOSSARY.md) · [决策索引](adr/README.md) · [后续专题](#后续专题)

## 本轮复盘结论

**应用可以只接入数据处理，不移交任何外观管理权。** 选择共享契约、授权修改外观和采用兼容层，是三个独立决定。

| 专题 | 已确认的边界 |
| --- | --- |
| [首期接入 · AR-01–05](#首期复盘结论) | 使用者声明需求与映射，核心校验已知需求，消费者决定是否采用。样式库保留基底和绘制选择。 |
| [来源与持久化 · AR-06–08](#主题来源与持久化) | 资源、个人配置和编辑草稿分开管理；主题生效、后端应用和保存分别报告。主题声明不授予资源访问权。 |
| [共享能力 · AR-09–12](#视觉规则与共享能力) | 官方设计系统与第三方使用相同能力。图标查找不要求全局切换，具体视觉策略和跨类型适配留在上层。 |
| [平台与作用域 · AR-13–15](#平台后端与局部作用域) | 应用决定回退和共享写入的优先级。局部请求不扩大为全局操作，接受连带变化不授予写回权。 |
| [扩展与迁移 · AR-16–18](#样式扩展与迁移) | 创建输入不等于长期托管，切换样式不代表可以卸载插件。兼容逻辑留在核心之外，实际写入职责由应用逐项移交。 |

**交接到规格阶段**：沿用[首期三条验收路径](roadmap/first-milestone.md#三条首期验收路径)，在 GitHub Issues 分别描述可独立验证的行为、不得引入的依赖和失败时应保留的状态。后续专题不是首期必交功能；[工程与详细设计待办](roadmap/open-questions.md)仍按工作启动时机处理。

## 如何使用

-   一次讨论一个编号。先给出使用场景和已有约束，再说明还需要谁作什么决定、哪些行为不能擅自发生。能回答这些问题就停止，不继续推演函数签名或内部实现。
-   新问题先查本表和 ADR。涉及职责、依赖方向、选择权、全局副作用或交付范围的，取现有最大编号加一，追加到相应组，必要时注明前置编号。除非阻塞当前问题，否则先记录、后讨论，不改变当前议题。其余问题转到[详细设计与工程待办](roadmap/open-questions.md)。
-   经确认后，在原项下写一句结论并链接到更新后的架构正文或 ADR，再把 `[ ]` 改为 `[x]`，移动“当前”标记。只在有重大取舍时新增 ADR；改变旧决定要指明原编号和重议理由。暂缓的项目保留未勾选状态并写明重启条件。
-   本清单只追踪讨论。术语以术语表为准，稳定结论回到架构正文，施工规格按[项目约定](agents/issue-tracker.md)进入 GitHub Issues。

## 已确认的边界

以下是本次复盘的依据，不是新提案。除非出现原决定无法解释的场景，不重新表决。

| 场景 | 谁负责 | 不能越过的边界 |
| --- | --- | --- |
| A · 编辑器只检查内存主题 | 主题准备负责组合、解析和适用校验；使用者决定是否校验某份 Token 契约 | 不要求上下文、管理器、标准设计系统或 Widgets；没有契约不宣称兼容。[0006](adr/0006-optional-token-contracts.md) · [0075](adr/0075-independent-theme-preparation-and-runtime.md) · [0088](adr/0088-theme-core-without-qt-widgets.md) |
| B · 业务应用只换色 | 应用选样式、映射和授权范围；Widgets 适配层执行获准的操作 | 生成快照或调色板不等于安装。换色不授权换引擎、改字体或以后继续管理。[0001](adr/0001-opt-in-appearance-management.md) · [0050](adr/0050-per-dimension-appearance-management.md) |
| C · 独立样式共用主题 | 样式库开发者约定共享契约，各消费者判断能否采用；代理的基础样式由样式库或使用者选定 | 使用同一核心不保证主题通用，不强制共同基类、标准 Token 或 Fusion。不能接管应用已拥有的样式。[0003](adr/0003-library-defined-token-contracts.md) · [0064](adr/0064-proxy-base-style-ownership.md) · [0072](adr/0072-consumer-compatibility-and-style-transition-isolation.md) |
| 主界面与预览各自切换 | 应用持有上下文；每个上下文只对自己的已生效状态负责。可选协调者维护配置意图 | 共享主题不要求共享上下文；确认配置不等于保存，预览不自动写入主界面。[0024](adr/0024-theme-context-state-transitions.md) · [0041](adr/0041-desired-and-active-theme-state.md) · [0044](adr/0044-transactional-theme-configuration.md) |
| 发现、创建、安装样式 | 注册表按需发现和创建；应用选择，安装方在交接时检查授权与就绪性 | 发现不等于加载许可，创建不等于安装，安装不等于持续管理。[0057](adr/0057-optional-style-registry.md) · [0060](adr/0060-explicit-runtime-style-discovery.md) · [0070](adr/0070-layered-style-readiness-checks.md) |
| 样式库扩展设计类型或诊断 | 核心提供通用机制，类型定义者负责值语义，诊断域负责参数契约，消费者管理绘制资源 | 不把第三方视觉规则、业务对象或渲染资源变成核心的必需依赖。[0012](adr/0012-extensible-design-types.md) · [0031](adr/0031-separate-design-values-from-runtime-resources.md) · [0150](adr/0150-diagnostic-validation-responsibilities.md) |

**发布时机已有结论。** [ADR 0047](adr/0047-apply-backend-after-commit-before-publish.md) 约束提交、后端操作与发布的顺序，后端成功不是发布的前提。[ADR 0048](adr/0048-backend-failure-after-commit.md) 和 [0071](adr/0071-deferred-style-installation.md) 已明确：内部提交确有变更，后端失败、部分完成或延迟也要发布这次变更；准备失败不发布候选状态。详见[切换流程](architecture/appearance-management.md#正常切换的执行顺序)，无需重新表决。

## 首期问题

按 [ADR 0076](adr/0076-first-milestone-three-integration-paths.md) 的三条接入路径评审，先查最可能重现 EyTheme 越权行为的 B，再查 A、C。本组只讨论影响首期接入的边界，不将整份后续路线变成首期开工条件。

- [x] **AR-01 · 局部换色的权限**（[路径 B](roadmap/first-milestone.md#b--保留应用自己的样式)）。应用已经自定义正文色和背景色，只授权单次应用调色板，且映射只指定选区色。未映射的颜色应当保留，还是允许适配层自行补齐？谁有权选择整套替换？
    - **结论**：应用决定授权范围，适配层只按选定的映射修改指定内容，保留未映射的颜色；整套替换须由应用明确选择。见[按维度授权外观管理](architecture/appearance-management.md#按维度授权外观管理)。Qt 连带变化另见 AR-14。
- [x] **AR-02 · 无显式契约时谁说明使用需求**（[路径 A](roadmap/first-milestone.md#a--独立处理主题数据)）。同一份主题含可用颜色和当前无法解析的材质。编辑器、只用颜色的样式和依赖材质的样式各能得到什么保证？未提供契约时，谁来声明本次必须可用的项，谁能拒绝采用？不重新讨论[保留未知类型](adr/0016-preserve-unknown-design-types.md)。
    - **结论**：使用者决定本次需要哪些 Token，StyleCore 校验数据及已明确的需求，不猜测业务依赖。消费者独立决定是否采用；拒绝采用不否决其他消费者。见[数据合法性与契约兼容性](architecture/token-system.md#数据合法性与契约兼容性)和[消费者兼容性](architecture/style-integration.md#消费者兼容性与样式过渡隔离)。
- [x] **AR-03 · 谁解释快照中缺值的原因**（接 AR-02）。只拿到快照的消费者能否区分“未定义”和“类型不可用”？谁负责解释缺值，才能让运行时独立于主题准备？
    - **结论**：快照只回答有无可用值及已有值的类型是否匹配；缺值原因由同一次主题准备的有效主题定义和诊断说明，运行时无需找回原始输入。见[未知设计类型与实际依赖](architecture/token-system.md#未知设计类型与实际依赖)和 [ADR 0016](adr/0016-preserve-unknown-design-types.md)。
- [x] **AR-04 · 首批通用设计类型的边界**（[路径 A](roadmap/first-milestone.md#首期交付范围)）。哪些值的含义和单位可以跨样式库一致解释，哪些应由样式库扩展？对照颜色、尺寸、时长和自定义材质，划出首期最小集合。具体字段和合并算法不在此讨论。[0011](adr/0011-design-type-merge-policy.md) · [0012](adr/0012-extensible-design-types.md)
    - **结论**：首期仅内置颜色（Color）、尺寸（Dimension）和时长（Duration）。样式库可自行扩展其他类型，后续按稳定的跨样式库语义和实际复用需求评估是否纳入。见[内置与自定义设计类型](architecture/token-system.md#内置与自定义设计类型)。
- [x] **AR-05 · 谁提供独立的基础样式**（[路径 C](roadmap/first-milestone.md#c--两个独立样式共享主题)）。首期只要求调用方或样式库提供独立实例，还是也由可选集成层根据指定来源创建？若无法提供，谁负责报告？已有[所有权约束](architecture/style-integration.md#代理样式的基础样式与所有权)不变；不讨论指针类型。
    - **结论**：应用或样式库负责选择和提供基础样式。可委托创建，但创建方只负责按要求创建并报告失败，无权代选或回退。首期只验证显式提供独立实例及其交接。见[基础样式的供应与所有权](architecture/style-integration.md#代理样式的基础样式与所有权)。

### 首期复盘结论

三条路径都不要求完整的 ThemeManager、主题仓库、标准设计系统、样式注册表或动态插件。以下是职责核对结果，实际编译与运行仍按[首期验收](roadmap/first-milestone.md#三条首期验收路径)另行验证。

| 路径 | 最少参与者与决定权 | 失败时的边界 |
| --- | --- | --- |
| A · 独立处理主题数据 | 使用者提供内存定义和已明确的需求，主题准备负责校验、解析和解释结果。无需运行时或 Widgets。 | 必需依赖无法解析时不交付不合格的快照，原有快照不变；仅凭缺值不推断原因。 |
| B · 保留应用自己的样式 | 应用保留样式、决定映射和单次授权，上下文提交状态，Widgets 适配层只修改指定颜色。 | 准备失败不提交、不写外观；提交后换色失败，报告后端结果，不撤销已提交的主题状态。 |
| C · 两个独立样式共享主题 | 两个样式约定示例契约，共用上下文并分别绘制；应用或样式库为代理提供独立实例，代理接管后持有它。 | 无法取得指定实例时不接管当前样式、不自行回退；单个消费者拒绝新状态不影响另一方。 |

## 后续专题

以下结论在相应能力进入设计时适用，不要求首期实现全部能力，也不意味着每项能力都要新增一个模块。

### 主题来源与持久化

- [x] **AR-06 · 主题仓库的读写边界**。假设主题包只读，用户可以长期修改强调色，预览还可以临时覆盖。主题资源、用户偏好、用户覆盖分别由谁提供、保存和报告错误？`ThemeRepository` 是否应该知道当前用户？[主题层与补丁](architecture/theme-model.md#主题补丁与修改目标)
    - **结论**：仓库发现、读取并按来源能力写入主题资源，报告资源操作结果；应用选择如何保存偏好和用户覆盖，编辑者管理草稿。共用存储不合并这些职责。见[主题仓库与用户配置](architecture/extension-boundaries.md#主题仓库与用户配置)和 [ADR 0151](adr/0151-theme-repository-resource-boundary.md)。
- [x] **AR-07 · 生效与保存的独立结果**（接 AR-06）。换色已生效但保存失败，谁保留未保存的意图、告知用户和决定重试？重启时资源缺失，谁决定恢复或回退？[配置确认不等于保存](architecture/theme-coordination.md#配置修改的事务边界)
    - **结论**：主题生效、后端应用与配置保存分别报告结果。保存失败不自动回滚，单独重试保存不切换主题。应用或其委托的上层协调者跟踪未保存的选择，决定提示、重试、补偿及启动恢复策略。见[配置保存与启动恢复](architecture/theme-coordination.md#配置保存与启动恢复)和 [ADR 0152](adr/0152-independent-theme-persistence.md)。
- [x] **AR-08 · 外部主题的信任边界**。第三方主题可能来自文件、网络或编辑器。谁决定可信来源、资源访问范围与预算，谁在处理前拒绝越界输入？区分[加载层限额](adr/0103-token-id-limits-by-layer.md)与核心数据合法性，不在此定数值。
    - **结论**：宿主决定可信来源、访问范围与预算，主题声明不授予权限。实际访问或处理资源的组件执行限制，核心校验数据。整包超限拒绝加载，单项资源不可用按实际需求判断影响。见[外部主题的信任边界](architecture/extension-boundaries.md#外部主题的信任边界)和 [ADR 0153](adr/0153-external-theme-trust-boundary.md)。

### 视觉规则与共享能力

- [x] **AR-09 · 标准设计系统的交付责任**。谁维护标准契约、配套主题和默认映射，使自定义样式仍可完全绕开它？[ADR 0004](adr/0004-optional-standard-design-system.md) 已决定它是可选上层，未规定仓库或发布形式。
    - **结论**：X76C 独立维护可选的官方设计系统，负责标准契约及其兼容性、配套浅深主题和默认映射。官方与第三方使用同一套公共能力，不要求 StyleCore 或样式库依赖官方规则。见[标准设计系统的交付责任](architecture/extension-boundaries.md#标准设计系统的交付责任)和 [ADR 0154](adr/0154-official-design-system-stewardship.md)。
- [x] **AR-10 · 图标主题与资源**。同名图标在不同主题或设备上呈现不同结果。谁选择主题、查找资源、决定缺图回退，哪些能力适合共享？[运行时缓存归消费者](architecture/token-system.md#设计值与运行时资源)。
    - **结论**：图标资源能力可独立使用，负责发现、查找、加载、执行选定的回退规则和管理自身资源。使用者决定图标语义、主题、回退策略与呈现；查找不要求修改全局设置。见[图标主题与资源](architecture/extension-boundaries.md#图标主题与资源)和 [ADR 0155](adr/0155-independent-icon-lookup.md)。
- [x] **AR-11 · 通用工具与视觉策略**。哪些颜色、几何和绘制能力有多个真实消费者且不预设视觉风格？没有共同需求的部分是否留给具体样式，而不先设立 `StyleUtils`？[样式引擎](architecture/style-integration.md#样式引擎与继承策略)
    - **结论**：不预设统一的 `StyleUtils` 模块。StyleCore 按实际跨设计语言需求提供通用计算与绘制辅助，特定视觉策略由对应设计系统或配套组件共享，具体绘制留给样式库。见[通用计算与视觉策略](architecture/style-integration.md#通用计算与视觉策略)和 [ADR 0156](adr/0156-share-mechanisms-not-visual-policy.md)。
- [x] **AR-12 · 显式设计类型转换**。两个样式库希望有意复用不同类型的数据时，转换是通用扩展能力还是上层适配责任？不改变[默认不隐式转换](adr/0008-design-type-conflicts.md)的规则。
    - **结论**：跨设计类型的转换由上层显式选择规则并生成目标数据，StyleCore 按目标契约校验。原主题声明、类型身份与快照查询和比较规则不变，首期不引入转换注册机制。见[显式主题适配](architecture/token-system.md#显式主题适配)和 [ADR 0157](adr/0157-explicit-theme-adaptation.md)。

### 平台、后端与局部作用域

- [x] **AR-13 · 跟随系统但无法获知外观**。平台只提供事实，上层已负责回退；应用没有给出策略时，可选协调者应保留现状、报告无法解析，还是可以选用某个默认策略？[外观解析](architecture/theme-model.md#外观偏好系统外观与有效外观)
    - **结论**：应用明确选择回退策略。没有可用策略时报告无法解析，保留已有状态与已确认配置，不用 `Unspecified` 代替失败。成功回退不改写 `System` 偏好。见[系统外观不可用时的回退](architecture/theme-model.md#系统外观不可用时的回退)和 [ADR 0158](adr/0158-explicit-system-appearance-fallback.md)。
- [x] **AR-14 · 后端授权和连带变化**。各后端支持哪些维度与作用范围？只授权修改一项，却可能连带改变另一项时，谁判断能否执行、谁告知影响、何时需要重新授权？[按维度授权](architecture/appearance-management.md#按维度授权外观管理)
    - **结论**：适配层按能力和授权预检，事先说明可预见的影响，事后复核并报告可观测的变化。应用决定是否接受和如何补偿；接受连带变化不授予主动写回或持续管理权限。见[后端能力与外观连带变化](architecture/appearance-management.md#后端能力与外观连带变化)和 [ADR 0159](adr/0159-backend-side-effects-and-authorization.md)。
- [x] **AR-15 · 多个上下文与同一外观目标**（接 AR-14）。主窗口和预览各有上下文，但共享一个应用级样式。局部主题能改变哪些绘制和布局行为？多个请求指向同一全局目标时，谁裁决优先级、使过期请求失效？[上下文作用域](architecture/theme-runtime.md#主题上下文的作用域) · [后端重试](adr/0049-backend-retry-target.md)
    - **结论**：应用选择局部关联，后端和样式库决定支持的呈现范围，不支持时不得扩大为全局操作。共享写入由应用或其委托方协调，适配层写入前复核；请求失效不使局部主题失效。见[上下文作用域](architecture/theme-runtime.md#主题上下文的作用域)、[共享外观写入目标的协调](architecture/appearance-management.md#共享外观写入目标的协调)和 [ADR 0160](adr/0160-local-themes-and-shared-appearance-targets.md)。

### 样式扩展与迁移

- [x] **AR-16 · 工厂输入与运行时依赖**。哪些输入只需在创建期间有效，哪些依赖必须在样式运行时继续可用？分别由谁持有？若提供方退出，谁保证剩余实例可安全工作，谁决定是否降级？[创建要求](adr/0063-on-demand-style-creation-inputs.md) · [绑定要求](adr/0068-runtime-theme-binding-requirements.md)
    - **结论**：创建上下文只传递输入，实例按约定保留数据或接管资源。样式提供者说明外部依赖及降级条件，宿主与持有者保证所需期限内可用，样式不得访问失效依赖。见[创建输入与运行时依赖](architecture/style-lifecycle.md#创建输入与运行时依赖)和 [ADR 0161](adr/0161-style-input-and-dependency-lifetimes.md)。
- [x] **AR-17 · 插件的存活责任**。样式已替换，但旧快照还在使用插件提供的设计类型，谁保证其实现仍可用？区分插件提供者、宿主与使用者的义务；首期不要求支持热卸载。[设计类型契约](architecture/token-system.md#设计类型的线程安全契约)
    - **结论**：宿主统筹插件存活，提供者说明依赖条件，StyleCore 和其他消费者各自履约。切换样式或移除注册项不等于可以卸载；不能确认对象释放、任务、回调及清理均已结束时不卸载。见[插件的存活责任](architecture/style-lifecycle.md#插件的存活责任)和 [ADR 0162](adr/0162-plugin-lifetime-responsibilities.md)。
- [x] **AR-18 · EyTheme 迁移边界**。旧项目若需要兼容接口、配置或主题转换，由应用、独立适配层还是本项目承担？如何避免两套机制同时管理同一外观维度？[渐进迁移](adr/0077-qt-5-15-incremental-migration.md)
    - **结论**：EyQtBaseKit、应用或独立适配层承担旧接口、文件、语义与视觉兼容。新旧机制可以长期共存，同一实际写入目标须明确管理责任或统一协调；无法隔离时改造旧侧或暂缓移交。见[兼容责任与写入移交](architecture/extension-boundaries.md#eytheme-兼容责任与写入移交)和 [ADR 0163](adr/0163-eytheme-compatibility-and-handover.md)。

## 新问题与记录方式

新增项可直接加入上面的分组；尚不能归类的先放在这里。

-   提问：`AR-编号 · 一句话问题`，注明场景、受影响的路径或启动条件、前置项以及已有约束的链接。
-   结论：谁负责、谁不负责、依据在哪里。只有建议而未获确认时，不勾选。

## 文档分工

[架构基线](X76C-StyleCore.md)及各专题记录当前职责；本表保留讨论过程和结论。下次出现问题时，先区分它改变的是哪一层。

| 问题 | 处理位置 |
| --- | --- |
| 谁决定共享契约、授权范围、提交失败与后端失败的区别？ | 先查[职责分工](architecture/overview.md#职责分工)与[决策索引](adr/README.md)。真正改变边界时追加 AR。即使涉及诊断参数，[0150](adr/0150-diagnostic-validation-responsibilities.md) 划分的校验责任仍属架构约束。 |
| 哪些输入形式可用、错误如何读取、借用何时失效？ | 查[接口设计](design/operation-results.md)与[接口验收](validation/api.md)，按工作启动时机处理[详细设计与工程待办](roadmap/open-questions.md)，规格进入 GitHub Issues。 |
| 为什么选择这套内部表示，实验能说明什么？ | [ADR 0108](adr/0108-token-id-private-byte-array-storage.md) 解释选择原因，[TokenId 内部表示](design/token-id.md#tokenid-的内部存储边界)说明实现边界。[容器对照](validation/experiments.md#诊断参数集合的原型验证)等原型实验不替代正式验收。 |
