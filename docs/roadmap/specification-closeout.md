# 首期功能规格整体收口复核

[八份正式规格](specification-plan.md#编制顺序) · [九项行为与工单](specification-review.md) · [三条交付路径](first-milestone.md#三条首期验收路径) · [工程与详细设计待办](open-questions.md)

> 本页是施工前的规格复核记录。已交付范围与测试结果见[首期联合验收](../validation/first-milestone.md)。

**复核完成：5/5。** 首期八份正式规格已具备交给 `/to-tickets` 的条件。复核确认了各方的职责、交付路径、验收依据和施工前提，不代表施工工单已经获批或功能已实现、验收。

## 复核清单

按编号逐项确认。勾选表示复核结论已确认，不表示实现或测试通过。新问题先记在所属项下；只在现有依据无法回答时，才按[架构复盘规则](../architecture-review.md#如何使用)重议。正式要求以 GitHub Issue 为准，不改写发布时的审阅稿。

- [x] **CLOSE-01 · 跨规格职责与结果**。已确认[八组交接](#跨规格职责与结果)及[两处澄清](#已确认的两处澄清)。联合验收不要求重复实现，不增加第九份规格或应用级样式安装能力。
- [x] **CLOSE-02 · 三条路径的覆盖**。[16 个示例步骤](#三条路径的覆盖)均有依据，已补明[三处示例条件](#已确认的示例说明)。保留[独立配套验收](#与示例分开的配套验收)，不新增路径或功能规格。
- [x] **CLOSE-03 · 双向追溯**。从[原始行为查到验收](#从原始行为查到验收)，再[从验收反查工单和决策](#从验收反查工单和决策)。区分[首期适用范围](#如何判定首期适用范围)，见[已确认的追溯说明](#已确认的追溯说明)。
- [x] **CLOSE-04 · 施工前提**。已核对[整体开工依据](#已具备的开工依据)、[优先项](#优先项分别影响哪一步)、[交接前须确认的约定](#哪些约定必须在交接前确认)和[其他待办](#其他待办的处理时机)。见[已确认的施工前提](#已确认的施工前提)。
- [x] **CLOSE-05 · 能否交给 `/to-tickets`**。已确认[施工工单的输入](#施工工单的输入)足够。逐份拆分、跨规格复用，不在复核清单中另排工单和依赖。

## 跨规格职责与结果

**已确认。** 现有八份规格分别负责下列判断，共用验收场景不改变各自职责。下表按容易混淆的操作核对结果，不按库、类或工单划分实现。各行中的示例独立执行。

| 交接处 | 同一操作分别由谁判断 | 可区分两种结果的验收依据 |
| --- | --- | --- |
| [#1](https://github.com/xialichen/x76c-style-core/issues/1) 类型规则与 [#2](https://github.com/xialichen/x76c-style-core/issues/2) 分层组合 | 类型声明支持专用合并，组合时再看两层是否满足条件。只由契约要求材质，不能补出上层未声明的合并意图。 | [TYPE-11～12](../validation/scenarios.md#类型注册与自定义类型) · [DECL-14～21](../validation/scenarios.md#引用与专用合并) |
| #2 编辑、[#3](https://github.com/xialichen/x76c-style-core/issues/3) 准备与 [#4](https://github.com/xialichen/x76c-style-core/issues/4) 查询 | 编辑可留下合法草稿。组合失败没有有效主题定义；组合后解析失败可保留有效定义但没有快照。准备成功的空快照可正常查询。 | [PATCH-23](../validation/scenarios.md#补丁应用与草稿校验) · [PREP-02、05～08](../validation/scenarios.md#主题准备的阶段产物) · [SNAP-02](../validation/scenarios.md#快照中的可用项) |
| #2 原始定义、#4 解析值与 [#5](https://github.com/xialichen/x76c-style-core/issues/5) 完整状态 | 引用改成等值字面值，编辑已修改而变更集为空。提交时若有效外观也相同则不增版；仅外观改变仍会增版并通知。 | [PATCH-30](../validation/scenarios.md#原始定义相等性与补丁结果) · [DIFF-06](../validation/scenarios.md#比较方向与差异归类) · [CTX-15～17](../validation/scenarios.md#完整状态与等值快照) |
| #3 准备、#4 查询与 [#7](https://github.com/xialichen/x76c-style-core/issues/7) 采用 | 准备解释为何没有可用值。快照区分缺值与类型不符，不推测原因。描边样式可以据此报告自己的拒绝原因；局部要求没有自动成为共享契约。 | [REQ-05、13](../validation/scenarios.md#契约与本次使用要求) · [SNAP-38～41](../validation/scenarios.md#按预期类型读取) · [ADOPT-15～19](../validation/scenarios.md#消费者局部要求与兼容性) · [ADOPT-22～24](../validation/scenarios.md#拒绝诊断与状态隔离) |
| #5 主题提交与 [#6](https://github.com/xialichen/x76c-style-core/issues/6) 授权换色 | 同次切换预检失败没有提交结果；提交被拒有失败结果；提交成功后换色失败保留新版本，仍通知一次。只重试换色要重新授权，不重复提交。 | [CTX-41～42](../validation/scenarios.md#提交结果与版本) · [PAL-99～106](../validation/scenarios.md#主题提交与后端联合验收) |
| #5 通知与 #7 呈现 | 通知的起点是前一生效版本，恢复绘制的起点是本实例实际采用的版本。描边拒绝 `2` 后收到 `2 → 3`，须从 `1` 恢复颜色和宽度。 | [CTX-12](../validation/scenarios.md#就绪快照的接纳边界) · [ADOPT-86～91](../validation/scenarios.md#拒绝隔离与度量恢复) · [ADR 0073](../adr/0073-consumer-revision-continuity.md) |
| #7 代理委托与 [#8](https://github.com/xialichen/x76c-style-core/issues/8) 基础实例交付 | #8 核对独立实例的要求、转交与清理，#7 核对未定制行为实际委托给它。可共用一次菜单度量及委托记录，不要求相互等待整份规格完成。 | [BASE-12](../validation/scenarios.md#按当前实现重建基础样式) · [ADOPT-94](../validation/scenarios.md#独立接入与职责边界) |
| #5、#6 与 #8 的失败隔离 | 谁清理基础实例看代理是否接管；保留哪个版本看主题是否提交；能否改调色板另看本次授权。不得临时改动应用外观再恢复。 | [BASE-71～76](../validation/scenarios.md#主题状态与应用外观隔离) · [PAL-57～58](../validation/scenarios.md#单次授权与写入前复核) |

### 已确认的两处澄清

1.  **CLOSE-01.1 · 未声明类型的引用。** 已修订 [#1 R2、R4](https://github.com/xialichen/x76c-style-core/issues/1)，保留[原审阅稿](spec-01-review.md)。主题和契约都未指定类型时，**字面值**保留原生存储类型，**引用**沿用目标的解析结果。比较时仅两端都是原生值才按原生类型和值比较。例如 `button.radius` 未声明类型，引用 `Dimension(8)` 得到尺寸，引用原生整数 `8` 得到整数，两者之间为修改。依据：[引用与设计类型](../architecture/token-system.md#引用与设计类型)、[#3 R2](https://github.com/xialichen/x76c-style-core/issues/3)、[#4 R2、R5](https://github.com/xialichen/x76c-style-core/issues/4)、[REF-01、04](../validation/scenarios.md#引用与设计类型)、[SNAP-17～18](../validation/scenarios.md#快照中值的实际类型)、[DIFF-13](../validation/scenarios.md#比较方向与差异归类)。
2.  **CLOSE-01.2 · 基础实例交接与安装后观测。** 采用方案 B，[公开头文件验收](../validation/build.md#源码与安装头文件验收)分开验证两件事：路径 C 验证代理 P 接管独立基础实例 B 及安装前的清理；对宿主自行安装的样式 A 只作非拥有式观测，不要求安装 P。将来若应用接管 P，仍遵守 [ADR 0065](../adr/0065-style-instance-ownership-transfer.md)，不把这次交接纳入 [#8](https://github.com/xialichen/x76c-style-core/issues/8)。依据：[两次交接的区别](../architecture/style-integration.md#所有权交接与失败清理)、[BASE-75～76](../validation/scenarios.md#主题状态与应用外观隔离)。

## 三条路径的覆盖

**已确认。** 三条路径的 16 个步骤均有规格依据。步号沿用[首期交付路径](first-milestone.md#三条首期验收路径)，`#n Rm` 指[正式工单](specification-plan.md#编制顺序)中的行为要求。表中列的是应观察到的结果，不是运行记录。每条路径都能单独执行，不把另一条路径的示例或执行结果作为前提。

### A · 独立处理主题数据

[路径 A](first-milestone.md#a--独立处理主题数据)只使用内存数据、主题核心、Qt Core 和 Qt Gui。无须显示服务、Widgets、`QApplication`、主题上下文或管理器。

| 步骤 | 操作及预期结果 | 主要规格与验收依据 |
| --- | --- | --- |
| A1 | `accent` 为蓝色，`button.background` 引用它。组合后保留引用，准备后可按两个不同标识分别取得蓝色。 | #1 R1～R3、#2 R1～R3、#3 R2 · [引用与设计类型](../validation/scenarios.md#引用与设计类型) |
| A2 | 用户层将强调色覆盖为紫色。两项均为 `Modified`，旧快照仍可读到两项蓝色。 | #3 R1、#4 R4～R6 · [覆盖、引用与快照差异](../validation/scenarios.md#覆盖引用与快照差异) |
| A3 | 把背景固定为同色的紫色，定义改变但差异为空。再将强调色改绿，只有强调色改变；移除背景覆盖，背景重新跟随强调色变绿，记为修改而非移除。 | #2 R5、R7、#4 R5 · [等值修改后的跟随关系](../validation/scenarios.md#等值修改后的跟随关系) |
| A4 | 不指定契约，保持其余输入不变。把本次必需项从两项减为仅 `accent`，两次快照仍各有两项，差异为空。 | #3 R1、R4、#4 R1、R5 · [必需项与快照内容](../validation/scenarios.md#必需项与快照内容) |
| A5 | 分别制造必需项缺失、类型冲突、目标缺失和循环引用。诊断区分原因，准备失败不交付新快照，已持有的快照不变。 | #1 R2、#3 R2～R4、R7 · [引用链](../validation/scenarios.md#引用链与不可用依赖) · [准备结果](../validation/scenarios.md#主题准备的阶段产物) |
| A6 | 另用契约用例。可选项可缺失，已知非法值仍失败。若仅缺少材质类型实现，且本次必需项不包含也不依赖材质，则准备成功并报告诊断；保持输入不变，删去契约中的材质声明后，`Reject` 才因额外项拒绝。 | #1 R5～R6、#3 R3～R4、#4 R1 · [可选项与设计类型校验](../validation/scenarios.md#可选项与设计类型校验) |

### B · 保留应用自己的样式

[路径 B](first-milestone.md#b--保留应用自己的样式)由宿主选择和安装样式。无需样式注册表、主题仓库、管理器、标准设计系统或持续外观管理。分别记录主题提交、适配层主动写入和运行环境的连带变化。

| 步骤 | 操作及预期结果 | 主要规格与验收依据 |
| --- | --- | --- |
| B1 | 宿主设置三组不同的选区背景，记录样式实例、字体和调色板。仅按自定义契约准备并查询强调色，三者均不变。 | #3 R7、#4 R7、#6 R1 · [PAL-98](../validation/scenarios.md#主题提交与后端联合验收) |
| B2 | 从就绪快照创建上下文，将强调色改为紫色并提交。每份持续有效的订阅收到一次真实变更，初始同步另计。未请求换色，不写入，也不报缺少授权。 | #5 R1～R5、#6 R4 · [提交与通知](../validation/scenarios.md#提交结果与通知验收) · [PAL-57～58](../validation/scenarios.md#单次授权与写入前复核) |
| B3 | 仅授权 `Active / Highlight`。目标原色与强调色不同，替换为紫色纯色画刷；保留其他组和未映射的完整画刷，不主动改样式或字体。 | #6 R2～R6 · [单次换色范围](../validation/scenarios.md#单次换色的映射范围) · [画刷保留](../validation/scenarios.md#目标画刷替换与未映射项保留) |
| B4 | 宿主自行换样式、字体和配色，不再请求时不写回。以相同主题重新授权，只把绿色选区改回紫色，保留新正文色、样式和字体。只请求换色，无提交结果、不增版、不通知。 | #6 R4、R7 · [再次单次换色](../validation/scenarios.md#再次单次换色) · [PAL-78～80](../validation/scenarios.md#等值换色与独立结果) |
| B5 | 快照等值且有效外观不变时，提交成功、确认原版本。另试非法颜色，准备失败、未提交。两次都不增版、不通知，不能沿用上次授权。 | #1 R3、#3 R1、#5 R2～R3、#6 R4 · [CTX-15～16](../validation/scenarios.md#完整状态与等值快照) · [CTX-41](../validation/scenarios.md#提交结果与版本) |

另验[整组预检](../validation/scenarios.md#映射整组预检)和[后端失败](../validation/scenarios.md#主题提交与后端联合验收)：同次切换预检失败时不提交、不写入。若提交成功后写入失败，保留新版本并发布一次真实变更；再次授权仅重试换色时，不重复提交或通知。

### C · 两个独立样式共享主题

[路径 C](first-milestone.md#c--两个独立样式共享主题)由样式库约定共享契约。无需共同的 StyleCore 样式基类、插件发现、样式注册表、标准主题包、全局换色或安装候选代理。全程以实际绘制、度量和应用外观记录核对，不只看版本号。

| 步骤 | 操作及预期结果 | 主要规格与验收依据 |
| --- | --- | --- |
| C1 | 应用或样式库向描边代理交付独立基础实例。供应失败时保留原应用样式，不代选 Fusion 或借用当前实例。成功时未定制的度量确实委托给独立实例。 | #8 R1～R3、R6、#7 R7 · [供应与交接](../validation/scenarios.md#基础样式供应与交接) · [ADOPT-94](../validation/scenarios.md#独立接入与职责边界) |
| C2 | 先分别验证两个样式可独立工作，再共用一个上下文。版本 `0` 的同一蓝色分别用于填充和描边；描边宽度为 `2`，核对一项相关度量。 | #5 R4、#7 R1、R6 · [ADOPT-78～81](../validation/scenarios.md#独立样式与真实呈现) |
| C3 | 仅将主题强调色改绿，两个样式都采用 `1`，绘制策略各自不变。另作反例：只改宿主选区色，两者仍画绿色。 | #5 R2、#7 R6 · [ADOPT-82～83](../validation/scenarios.md#独立样式与真实呈现) |
| C4 | 改为紫色，确保组合后没有 `border.width`。共享契约允许缺失，本次准备未另行要求宽度。提交 `2` 成功，填充变紫；描边拒绝，仍按 `1` 绘制绿色、宽度 `2`，度量不变。 | #2 R5、#3 R4、#5 R1、#7 R2 · [REQ-13](../validation/scenarios.md#契约与本次使用要求) · [ADOPT-86～87](../validation/scenarios.md#拒绝隔离与度量恢复) |
| C5 | 仅补回宽度 `4`。`2 → 3` 的通知只有宽度新增，但描边从实际采用的 `1` 恢复到 `3`，须画紫色、宽度 `4`，并更新度量。 | #4 R5、#5 R5、#7 R3、R6 · [ADOPT-88～91](../validation/scenarios.md#拒绝隔离与度量恢复) |

另验[接管前后失败与清理](../validation/scenarios.md#所有权交接与失败清理)及[主题状态隔离](../validation/scenarios.md#主题状态与应用外观隔离)。`5 → 6` 是独立对照，不接续示例的 `0 → 1 → 2 → 3`。不用先安装代理再恢复来证明隔离。

### 与示例分开的配套验收

-   [无 Widgets 的核心消费](../validation/build.md#无-widgets-的核心接入验收)：除 A 外，另用就绪快照验证独立运行时（CTX-04），再单独生成候选调色板（PAL-03）。后者不创建上下文或应用对象，也不写入全局外观。
-   [四组环境](../validation/build.md#必验环境)分别用 C++17 构建并运行 A、B、C。另由[独立宿主](../validation/build.md#cmake-接入验收)通过源码及安装包运行 B，按[配套清单](first-milestone.md#配套验收)核对接口、头文件、可选目标与链接形式。示例成功不能代替这些检查。

### 已确认的示例说明

以下条件已写回[首期交付路径](first-milestone.md#三条首期验收路径)，只澄清示例输入和判定依据，不改变正式规格：

1.  **CLOSE-02.1 · A3 等值覆盖。** 直接指向[等值修改后的跟随关系](../validation/scenarios.md#等值修改后的跟随关系)。同节主表的 S3 用固定红色替换紫色，预期有差异，不能用来证明等值覆盖后差异为空。
2.  **CLOSE-02.2 · B4 再次写入。** 让宿主先把目标改成不同颜色，验证再次授权确实写入。目标原本已满足时应成功但不写，另按 [PAL-68](../validation/scenarios.md#等值换色与独立结果) 验证，不能代替实际写入。
3.  **CLOSE-02.3 · C4 宽度确实缺失。** 例如只在一个参与组合的层中提供宽度，随后移除该层的宽度定义。若下层仍提供兼容宽度，[移除覆盖](../validation/scenarios.md#补丁的目标与冲突)后仍有值；若调用者要求宽度，则在[准备阶段就失败](../validation/scenarios.md#消费者局部要求与兼容性)。两者都无法验证成功提交后仅描边拒绝。

## 双向追溯

**已确认。** 双向追溯表是后续拆分施工任务的依据之一。 从原始问题出发，先看决策解决了什么，再查正式工单中的要求和反例。反查时，按验收编号找到主责工单，再读相应决策与当前架构正文。以下是查找入口，不另立规格；`R` 编号只在本工单内有效。

### 从原始行为查到验收

[FS-01～09](specification-review.md)记录使用者希望完成的操作。表中列出能区分正确行为与误判的例子，联合验证不重复计数。

| 行为 | 主要决策 | 正式规格 | 怎样区分 |
| --- | --- | --- | --- |
| FS-01 · 换色范围 | [0001](../adr/0001-opt-in-appearance-management.md)、[0050](../adr/0050-per-dimension-appearance-management.md) | [#6](https://github.com/xialichen/x76c-style-core/issues/6) R2～R3 | [PAL-01](../validation/scenarios.md#单独生成调色板) 指定活动组；[PAL-29](../validation/scenarios.md#空映射与目标完整性) 只指定角色不推断组。 |
| FS-02 · 整组预检 | [0046](../adr/0046-theme-activation-and-backend-application.md)、[0159](../adr/0159-backend-side-effects-and-authorization.md) | [#6](https://github.com/xialichen/x76c-style-core/issues/6) R2、R5～R7 | [PAL-20](../validation/scenarios.md#映射重叠与来源冲突) 同色异源仍冲突，整组不写；[PAL-83](../validation/scenarios.md#后端执行与实际结果) 是实际写入后部分完成。 |
| FS-03 · 再次换色 | [0049](../adr/0049-backend-retry-target.md)、[0050](../adr/0050-per-dimension-appearance-management.md) | [#6](https://github.com/xialichen/x76c-style-core/issues/6) R4、R7 | [PAL-62、67](../validation/scenarios.md#单次授权与写入前复核) 保留当前未映射画刷，不能沿用旧授权；[PAL-78～80](../validation/scenarios.md#等值换色与独立结果) 区分是否提交及是否写入。 |
| FS-04 · 覆盖、引用与差异 | [0018](../adr/0018-target-independent-theme-patches.md)、[0020](../adr/0020-snapshot-based-theme-change-sets.md) | [#2](https://github.com/xialichen/x76c-style-core/issues/2) R5、R7 → [#4](https://github.com/xialichen/x76c-style-core/issues/4) R5 | [PATCH-30](../validation/scenarios.md#原始定义相等性与补丁结果) 编辑已修改，[DIFF-06](../validation/scenarios.md#比较方向与差异归类) 快照差异为空；[再改引用目标](../validation/scenarios.md#等值修改后的跟随关系)验证是否跟随。 |
| FS-05 · 必需项与不可用值 | [0016](../adr/0016-preserve-unknown-design-types.md)、[0017](../adr/0017-effective-theme-definition.md) | [#3](https://github.com/xialichen/x76c-style-core/issues/3) R1、R3～R4 → [#4](https://github.com/xialichen/x76c-style-core/issues/4) R1、R3 | [PREP-04](../validation/scenarios.md#主题准备的阶段产物) 保留不可用材质定义；[SNAP-03、05](../validation/scenarios.md#快照中的可用项) 不按必需项裁剪，[SNAP-38](../validation/scenarios.md#按预期类型读取) 不推测缺值原因。 |
| FS-06 · 类型与契约 | [0008](../adr/0008-design-type-conflicts.md)、[0009](../adr/0009-contract-extra-token-policy.md) | [#1](https://github.com/xialichen/x76c-style-core/issues/1) R2～R6 → [#3](https://github.com/xialichen/x76c-style-core/issues/3) R4～R5 | [可选项](../validation/scenarios.md#可选项与设计类型校验)可缺失，提供后仍受约束；[REQ-08～10](../validation/scenarios.md#契约与本次使用要求) 的额外项策略只作用于未声明项。 |
| FS-07 · 提交与通知 | [0027](../adr/0027-coherent-theme-state.md)、[0028](../adr/0028-no-op-theme-state-submissions.md)、[0048](../adr/0048-backend-failure-after-commit.md) | [#5](https://github.com/xialichen/x76c-style-core/issues/5) R2～R5 → [#6](https://github.com/xialichen/x76c-style-core/issues/6) R7 | [CTX-41～42](../validation/scenarios.md#提交结果与版本) 区分未提交和提交后失败；[PAL-102、106](../validation/scenarios.md#主题提交与后端联合验收) 保留新版本，单独重试不再通知。 |
| FS-08 · 独立呈现 | [0003](../adr/0003-library-defined-token-contracts.md)、[0072](../adr/0072-consumer-compatibility-and-style-transition-isolation.md)、[0073](../adr/0073-consumer-revision-continuity.md) | [#7](https://github.com/xialichen/x76c-style-core/issues/7) R2～R3、R6～R7 | [ADOPT-86～91](../validation/scenarios.md#拒绝隔离与度量恢复) 从实际采用版本恢复；[ADOPT-95～96](../validation/scenarios.md#独立接入与职责边界) 换契约无需改核心，也不保证其他消费者兼容。 |
| FS-09 · 供应与交接 | [0064](../adr/0064-proxy-base-style-ownership.md)、[0065](../adr/0065-style-instance-ownership-transfer.md) | [#8](https://github.com/xialichen/x76c-style-core/issues/8) R1～R7 | [BASE-27～29](../validation/scenarios.md#实际供应结果与回退边界) 不代选；[BASE-53](../validation/scenarios.md#所有权交接与失败清理) 同样没拿到候选，处置权不同。 |

### 从验收反查工单和决策

按编号前缀查表。范围对应正式工单的“验收与分工”，同一行有多个要求时按该组联合核对。右栏为相关 ADR 编号，按[决策索引](../adr/README.md)可查取舍理由及对应正文，不表示整份 ADR 都在首期交付。

| 验收入口 | 工单 | 编号范围 → 主要要求 | 主要 ADR |
| --- | --- | --- | --- |
| [TokenId 的 18 项检查](../validation/api.md#tokenid-验收) | [#1](https://github.com/xialichen/x76c-style-core/issues/1) | 标识、创建、诊断、比较与边界 → R1 | 0100～0112、0129、0131～0134 |
| [必需项](../validation/scenarios.md#必需项与快照内容)、[可选项](../validation/scenarios.md#可选项与设计类型校验)、[声明与契约](../validation/scenarios.md#解析设计类型与契约) | #1 | 未编号的类型判断 → R2、R5 | 0006～0009、0016 |
| [C](../validation/scenarios.md#颜色与-alpha)、[DIM](../validation/scenarios.md#尺寸的值语义与设备缩放)、[DUR](../validation/scenarios.md#时长的值语义与运行策略) | #1 | 各 01～22 → R3、R4 | 0012、0021、0031 |
| [MERGE](../validation/scenarios.md#内置类型的整体替换)、[TYPE](../validation/scenarios.md#类型注册与自定义类型) | #1 | MERGE-01～04 → R4；TYPE-01～15 → R4～R6 | 0011～0016、0022、0032 |
| [DEF](../validation/scenarios.md#同一份输入中的重复定义)、[LAYER](../validation/scenarios.md#层的选择与顺序) | [#2](https://github.com/xialichen/x76c-style-core/issues/2) | DEF-01～11 → R1；LAYER-01～14 → R2 | 0010、0017 |
| DECL | #2 | [01～10](../validation/scenarios.md#字面值覆盖与类型声明) → R3；[11～21](../validation/scenarios.md#引用与专用合并) → R3、R4 | 0007、0011、0022 |
| PATCH | #2 | [01～15](../validation/scenarios.md#补丁的目标与冲突) → R5；[16～26](../validation/scenarios.md#补丁应用与草稿校验) → R6；[27～39](../validation/scenarios.md#原始定义相等性与补丁结果) → R7 | 0018～0021 |
| PREP | [#3](https://github.com/xialichen/x76c-style-core/issues/3) | [01～11](../validation/scenarios.md#主题准备的阶段产物) → R1；[12～18 → R6，19～21 → R7](../validation/scenarios.md#多处诊断与重试隔离) | 0010、0017、0075、0095、0097 |
| REF | #3 | [01～09](../validation/scenarios.md#引用与设计类型) → R2；[10～21](../validation/scenarios.md#引用链与不可用依赖) → R3 | 0007、0016～0017 |
| [REQ](../validation/scenarios.md#契约与本次使用要求)、[RULE](../validation/scenarios.md#契约的引用约束) | #3 | REQ-01～13 → R4；RULE-01～12 → R5 | 0005～0009 |
| SNAP | [#4](https://github.com/xialichen/x76c-style-core/issues/4) | [01～12](../validation/scenarios.md#快照中的可用项) → R1；[13～24](../validation/scenarios.md#快照中值的实际类型) → R2；[25～41](../validation/scenarios.md#按预期类型读取) → R3；[42～48](../validation/scenarios.md#快照不可变性与独立性) → R4 | 0015～0017、0022、0032、0157、0162 |
| DIFF | #4 | [01～20](../validation/scenarios.md#比较方向与差异归类) → R5；[21～35](../validation/scenarios.md#变更集的内容) → R6；[36～41](../validation/scenarios.md#差异比较与变更集独立性) → R7 | 0020～0022、0032、0075 |
| CTX | [#5](https://github.com/xialichen/x76c-style-core/issues/5) | [01～13](../validation/scenarios.md#就绪快照的接纳边界) → R1；[14～26](../validation/scenarios.md#完整状态与等值快照) → R2；[27～42](../validation/scenarios.md#提交结果与版本) → R3 | 0023～0030、0033 |
| SUB | #5 | [01～07 → R4，08～14 → R5](../validation/scenarios.md#初始同步与通知交接)；[15～26 → R6，27～30 → R7](../validation/scenarios.md#取消销毁与结果独立性) | 0034～0037、0067 |
| PAL · 生成 | [#6](https://github.com/xialichen/x76c-style-core/issues/6) | [01～15](../validation/scenarios.md#单独生成调色板) → R1；[16～25](../validation/scenarios.md#映射重叠与来源冲突)、[26～35](../validation/scenarios.md#空映射与目标完整性) → R2；[36～43](../validation/scenarios.md#调色板颜色精度与透明度)、[44～56](../validation/scenarios.md#目标画刷替换与未映射项保留) → R3 | 0001、0004、0088、0156 |
| PAL · 应用 | #6 | [57～67](../validation/scenarios.md#单次授权与写入前复核)、[68～80](../validation/scenarios.md#等值换色与独立结果) → R4；[81～87](../validation/scenarios.md#后端执行与实际结果) → R5；[88～97](../validation/scenarios.md#连带变化与恢复边界) → R6；[98～107](../validation/scenarios.md#主题提交与后端联合验收) → R7 | 0045～0050、0159～0160 |
| ADOPT · 采用 | [#7](https://github.com/xialichen/x76c-style-core/issues/7) | [01～14](../validation/scenarios.md#首次接入与首次采用) → R1；[15～21](../validation/scenarios.md#消费者局部要求与兼容性)、[22～33](../validation/scenarios.md#拒绝诊断与状态隔离) → R2；[34～39](../validation/scenarios.md#状态采用与刷新分离)、[40～48](../validation/scenarios.md#版本连续性与跨版本恢复)、[49～53](../validation/scenarios.md#状态衔接辅助能力与责任边界) → R3 | 0066、0069～0070、0072～0074 |
| ADOPT · 来源与呈现 | #7 | [54～63](../validation/scenarios.md#来源切换与重新订阅) → R4；[64～70](../validation/scenarios.md#迟到业务任务与计算结果适用性)、[71～77](../validation/scenarios.md#上下文销毁与状态存活期) → R5；[78～85](../validation/scenarios.md#独立样式与真实呈现)、[86～91](../validation/scenarios.md#拒绝隔离与度量恢复) → R6；[92～97](../validation/scenarios.md#独立接入与职责边界) → R7 | 0003、0037、0064、0073～0074、0156、0161 |
| BASE · 供应 | [#8](https://github.com/xialichen/x76c-style-core/issues/8) | [01～12](../validation/scenarios.md#按当前实现重建基础样式) → R1；[13～21](../validation/scenarios.md#指定要求与创建条件)、[22～29](../validation/scenarios.md#实际供应结果与回退边界) → R2；[30～39](../validation/scenarios.md#独立实例与转交资格)、[40～45](../validation/scenarios.md#重复交付与实例共享) → R3 | 0057、0063～0065 |
| BASE · 交接 | #8 | [46～53](../validation/scenarios.md#所有权交接与失败清理) → R4；[54～62](../validation/scenarios.md#候选保留放弃与独立清理) → R5；[63～70](../validation/scenarios.md#失败诊断与交接事实) → R6；[71～78](../validation/scenarios.md#主题状态与应用外观隔离) → R7 | 0001、0064～0065、0095、0161 |

例如，反查 `BASE-12` 时，沿 BASE 供应行查到 #8 R1、ADR 0064 和 FS-09；要确认真实委托，再联查 #7 R7 的 `ADOPT-94`。这不把应用接管代理的后续环节变成同一场景的前置要求。

### 如何判定首期适用范围

**698 项是统计口径，不是无条件执行清单。** 它包括 20 组共 680 个编号场景及 18 项 TokenId 检查。未编号的要求也可能必验；同一段里不同操作可以有不同的适用前提。

| 归属 | 应如何处理 | 核对依据 |
| --- | --- | --- |
| 首期必验，使用者可不采用 | 首期提供并验证状态衔接辅助，但具体样式可以自行处理恢复。重新比较与完整刷新都要验证，不强制同一实现支持两套策略。 | [ADR 0073](../adr/0073-consumer-revision-continuity.md) · [#7 R3](https://github.com/xialichen/x76c-style-core/issues/7) · [ADOPT-49～53](../validation/scenarios.md#状态衔接辅助能力与责任边界)、[ADOPT-91](../validation/scenarios.md#拒绝隔离与度量恢复) |
| 首期指定环境必验 | Qt 5.15 在独立进程中用事件载体队列交付标识，不单独注册 `TokenId`。另验上下文所属线程。不把这些用例搬进示例 A，也不在这里选定事件载体接口。 | [ADR 0105](../adr/0105-token-id-qt5-metatype-boundary.md) · [队列交付](../validation/scenarios.md#解析设计类型与契约) · [所属线程](../validation/scenarios.md#上下文订阅与通知) |
| 仅在提供相应能力时验证 | 提供可独立修改的取值副本才验 SNAP-44；支持无法可靠判等的原生值才验 DIFF-18～19 及 DIFF-05 中的相应分支。同一快照自比较始终必验，不能以类型未注册代替无法判等。 | [#4 R4～R5](https://github.com/xialichen/x76c-style-core/issues/4) · [SNAP-44](../validation/scenarios.md#快照不可变性与独立性)、[DIFF-05、18～19](../validation/scenarios.md#比较方向与差异归类) |
| 独立配套检查 | 从[工程基线](../adr/README.md#首期范围与工程基线)查[构建与消费](../validation/build.md)，从[诊断协议](../adr/README.md#诊断协议与领域责任)与[接口决策](../adr/README.md#接口与详细设计)查[操作结果及诊断](../validation/api.md#操作结果与诊断验收)。[私有表示](../adr/README.md#首期内部实现选择)单独核对，不作为消费方契约。 | [配套验收](first-milestone.md#配套验收) · [工具链探测及原型](../validation/experiments.md)不代替正式验收。 |
| 随对应能力另验 | 首期要保留未知类型的内存定义，换注册表重新准备时可以恢复；不要求保存到文件再打开。已有的换色失败与部分完成必须验证，不要求样式来源发现或延迟安装。 | [首期范围](first-milestone.md#首期交付范围) · [TYPE-13](../validation/scenarios.md#类型注册与自定义类型)、[SNAP-05～06](../validation/scenarios.md#快照中的可用项) · [ADR 0061](../adr/0061-isolated-style-discovery-results.md)、[0071](../adr/0071-deferred-style-installation.md) |

### 已确认的追溯说明

1.  **CLOSE-03.1 · 早期决策的简写。** [ADR 0007](../adr/0007-token-type-sources.md) 和 [ADR 0021](../adr/0021-design-type-value-equality.md) 的“未指定／未声明”不能用来判定引用结果一定是原生值。保留决策原文，按[引用与设计类型](../architecture/token-system.md#引用与设计类型)、[设计值相等性](../architecture/theme-model.md#设计值相等性)和[已修订的 #1](https://github.com/xialichen/x76c-style-core/issues/1)解读，沿用 [CLOSE-01.1](#已确认的两处澄清) 的对照，不重新表决。
2.  **CLOSE-03.2 · 防止漏验。** 已在[配套验收](first-milestone.md#配套验收)补上 Qt 5.15 的[标识队列交付](../validation/scenarios.md#解析设计类型与契约)入口。保留已有的独立进程要求，具体事件载体仍在[详细设计待办](open-questions.md#类型与主题数据)。
3.  **CLOSE-03.3 · 防止扩大范围。** 已在[解析、设计类型与契约](../validation/scenarios.md#解析设计类型与契约)中把内存重试与文件往返分开，在[诊断验收](../validation/api.md#领域契约诊断标识和本地化)中标明依赖样式发现和延迟安装的部分随对应能力另验。保留原验收要求，不将整节推迟，也不为它们新增首期功能。

## 施工前提

**已确认。** 复核时[工程与详细设计待办](open-questions.md)有 25 项未勾选，没有一项会阻塞所有工作。判断依据是：**缺少这个答案时，哪一项具体工作无法继续，取得什么证据后才能继续？** 可以开始准备工程和设计独立能力，不等于所有接口都可供他人依赖，更不等于四组环境已经通过验收。

### 已具备的开工依据

-   [工程与组件边界](../engineering/build-and-platforms.md#工程与组件边界)和[源码布局](../engineering/project-layout.md#按物理库组织源码)已定。C++17、同源分建 Qt 5.15 和 Qt 6.5 起的 Qt 6、默认只建核心动态库、Widgets 可选，从第一次构建就适用。核心只依赖 Qt Core 和 Gui，不需要等代理交接接口或 Windows 专用选择。
-   [三种内置设计类型](open-questions.md#首期施工前优先确认)的单位、范围、精度、相等性及整体替换已确认。设计类型标识如何表示、不同注册表如何共享类型身份是另外两个问题，不重开数值规则。
-   **缺少实现不等于缺少决策。** 仓库已有[构建预设](../../CMakePresets.json)，尚无根构建脚本，预设也未显式打开[完整开发所需的四项选项](../engineering/build-and-platforms.md#构建选项与开发预设)。这是工程工作，不需要先重议默认构建范围。实际编译某一目标仍须具备相应工具链和依赖。

### 优先项分别影响哪一步

[四项优先问题](open-questions.md#首期施工前优先确认)中，内置类型一项已确认。其余三项按下表所列时点处理。表中的版本来自[已有探测](../validation/experiments.md#工具链探测)，不是本轮指定的最终版本。

| 未决事项 | 最迟何时要有结论 | 如何判断已具备条件 |
| --- | --- | --- |
| Windows x64 最低系统与 Qt 6.5.x 套件 | 选用依赖具体 Windows 版本的能力或承诺系统下限前确定最低系统；Windows Qt 6 基线实测前备好相容套件。前者与后者不能互相推断。 | 明确目标系统、套件和工具集，留存匹配环境的实测结果。已有 Qt 6.11.0 不能代替 6.5.x；[v143 是开发选择](../engineering/build-and-platforms.md#windows-x64-开发与验证环境)，不是对所有宿主的限制。 |
| 两个平台各自的 Qt 补丁与套件 | 可与核心工作并行准备。每组正式验收前分别选定、记录并验证，不要求两平台补丁号相同。 | Windows Qt 5.15.2 与 v143 仍须实际编译、链接和运行。Linux Qt 5.15.16 仅有独立工程证据，Qt 6.5.3 仅有独立清单的依赖预演；按[隔离要求](../engineering/build-and-platforms.md#linux-x64-开发与验证环境)实测。记录补丁号不改变公共兼容下限。 |
| 独立基础样式的交接表达 | 供应方和代理分别依赖同一交接接口前，与路径 C 的创建输入、拒绝结果和清理责任一起确认。不阻塞 A、B 或不涉及代理的采用验证。 | 双方能区分明确转交与借用，接管前拒绝已知冲突。用 [BASE-32、36～39](../validation/scenarios.md#独立实例与转交资格)和 [BASE-53](../validation/scenarios.md#所有权交接与失败清理)说明两次都未取得候选时谁能处置 B。不要求查明所有外部归属、先建通用工厂或安装候选。 |

**套件就绪不等于项目通过。** [四组必验环境](../validation/build.md#必验环境)缺一组，仍可报告其他组的实际进展，但不能宣布首期验收完成。每组须验证同一份源码、测试、A/B/C 和独立宿主 B；另验[无 Widgets 的核心消费](../validation/build.md#无-widgets-的核心接入验收)、[源码与安装包接入](../validation/build.md#cmake-接入验收)等配套要求。依赖预演、较新 Qt 或无头绘制均不能代替各自缺少的验证。

### 哪些约定必须在交接前确认

同一项待办可能同时涉及首期和后续工作。只把下游**实际要依赖**的部分列为前置；设计可以与首个使用它的任务一起完成，独立开发者不能各自猜测同一约定。以下列的是确认所需的对照，不指定 C++ 签名、容器或算法。

| 交接处 | 何时要确认什么 | 用什么对照判断约定足够明确 |
| --- | --- | --- |
| [诊断与结果](open-questions.md#工程与发布) → 标识解析及其他操作 | 多方开始使用公共诊断前，统一诊断标识和诊断的创建、读取、域与码的命名约束，以及[完整诊断集合的公开表示](../design/operation-results.md#单值结果的只读访问与借用期限)。这不是[一条诊断的参数集合](../design/diagnostic-arguments.md#诊断参数集合与严格读取)。 | [单值结果](../validation/api.md#单值结果)能区分成功带警告、失败主因与附加诊断；[动态解析](../validation/api.md#动态解析与诊断)失败时能识别原因和位置。内置标识入口已定，强类型参数读取方式在交付读取能力前确定，不阻塞无关的值语义验证。 |
| [类型标识和类型身份](open-questions.md#类型与主题数据) → 定义、准备与快照 | 公开注册和声明接口前统一命名空间与局部名的表达；准备、查询及比较共用设计值前统一类型身份的传递。类型标识不沿用 `TokenId` 语法作为隐含前提。 | [TYPE-06、10、14](../validation/scenarios.md#类型注册与自定义类型)和 [SNAP-32～34](../validation/scenarios.md#按预期类型读取)：不同表可复用同一定义；仅同名不能相互读取或调用对方的比较器。 |
| [单次换色](open-questions.md#后端应用与平台) → Widgets 写入及联合验收 | 在实际写入、重试和恢复前，明确本次请求、目标有效性、授权及能确认的连带变化。同次切换还要对齐内部提交、后端结果和通知的顺序，不把这些条件加给纯映射。 | [PAL-63、65](../validation/scenarios.md#单次授权与写入前复核)：换了样式而请求仍有效可以写；版本未变但映射已改选不能写。[PAL-92](../validation/scenarios.md#连带变化与恢复边界)允许如实报告来源未明；[PAL-104～106](../validation/scenarios.md#主题提交与后端联合验收)核对通知时点及独立重试。 |

### 其他待办的处理时机

下表按原清单专题核对。括号是该专题未勾选的原始条数，包含上面已经说明的交接部分；一条混合问题不因分阶段处理而重复计数。

| 专题 | 随首期相应工作确定 | 不要求首期先完成 |
| --- | --- | --- |
| [后端应用与平台](open-questions.md#后端应用与平台)（4） | 单次请求的操作边界、写入前复核和可观测影响，见上表。 | 通用重试调度、持续管理、同时设置样式与字体及调色板的顺序、局部窗口或控件绑定。 |
| [类型与主题数据](open-questions.md#类型与主题数据)（5） | 除类型标识和身份外，在 [Qt 5.15 队列交付](first-milestone.md#配套验收)前确定载体与注册方式。首期用自定义材质验证契约与并发、生命周期，保留 [TYPE-15](../validation/scenarios.md#类型注册与自定义类型)。 | 向第三方独立分发可复用测试工具、外部加载器的资源预算。不能因此跳过内存输入校验。 |
| [样式与插件](open-questions.md#样式与插件)（6） | 仅处理首期实际用到的创建条件、缺失报告、独立交接和[非拥有式观测](../validation/build.md#源码与安装头文件验收)。两个最小样式仍要真实绘制和度量。 | 通用工厂与安装交接、样式标识持久化和查找、元数据与发现授权、插件卸载验证、首个正式样式引擎的视觉设计。 |
| [工程与发布](open-questions.md#工程与发布)（7） | 除公共诊断约定外，按[操作语义](../design/operation-results.md#操作结果与结构化诊断)逐项决定结果、容器、共享和类型擦除。涉及对象、来源位置及辅助上下文按实际需报告的信息确定。接口公开前评估兼容影响，不弱化已有公开契约。 | 文件格式随读写能力处理。对外承诺 API／ABI 稳定性前明确策略；开源授权、发布渠道和名称在相应对外发布前确认。独立宿主消费本地安装包无需先公开发包。 |

[资源、工具与标准设计系统](open-questions.md#资源工具与标准设计系统)没有额外勾选项。图标加载、标准设计系统发布和按复用需要提供的工具，不是三个示例的前提。

### 已确认的施工前提

1.  **CLOSE-04.1 · 整体开工。** 沿用现有工程与行为基线，未发现需要所有工作一起等待的未决问题；不能把尚待实现的构建入口或尚未实测的环境记作已交付。
2.  **CLOSE-04.2 · 平台验证。** 及早并行准备套件，按实际影响确定系统下限和各组补丁。四组及配套检查全部满足前，不宣称首期通过。
3.  **CLOSE-04.3 · 局部前置。** 公共诊断、类型标识与身份、单次换色、独立实例交接分别在相应交接前对齐。其余按专题表处理，不统一冻结全部接口，也不提前建设后续能力。
4.  **CLOSE-04.4 · 清理过时提示。** [TokenId 内部存储说明](../design/token-id.md#tokenid-的内部存储边界)已改为引用[显式文本转换](../design/token-id.md#tokenid-的显式文本转换)，沿用 [ADR 0109](../adr/0109-explicit-token-id-text-conversions.md) 和 [ADR 0112](../adr/0112-token-id-dynamic-parse.md)，保留存储和 ABI 的说明。

本轮只确认处理时点。原待办在具体问题得到答案并附上依据后才勾选。

## 施工工单的输入

**已确认。** 先提交并推送本次复核文档，再从 [SPEC-01 #1](https://github.com/xialichen/x76c-style-core/issues/1) 开始，按[八份正式规格](specification-plan.md#编制顺序)逐份提出施工工单草案。每次先核对相关规格和已有施工工单，复用共同行为及验收依据，只在确有前置关系时跨规格建立依赖。不另建任务清单、依赖图或审批流程。

-   **`/to-spec` 的产物已有。** #1～#8 采用[项目范本](specification-template.md)，均明确了使用场景、条件与结果、行为要求、验收分工和范围。直接读取源 Issue 最新正文及评论，不为匹配另一种章节格式重写或再发一份规格。
-   **`/to-tickets` 负责拆分。** 按[交付路径](#三条路径的覆盖)、[追溯表及配套检查](#如何判定首期适用范围)和[施工前提](#施工前提)补足上下文。每张施工工单交付一个可独立验证的行为，只列真正阻止它开始的前置工单。先审阅交付内容、粒度、阻塞关系及是否合并或拆开，确认后才按[工单约定](../agents/issue-tracker.md)发布为源规格的子工单，使用[分诊标签](../agents/triage-labels.md)和原生依赖。不因拆票改写或关闭父规格。
-   **`/implement` 负责实现。** 领取阻塞已解除的施工工单，回读工单和父规格，在已确认的公开边界验证行为。若尚未约定从哪里观察结果，写测试前先确认；不把私有实现检查当作外部行为验收。

例如，[#7 与 #8 的真实代理委托](#跨规格职责与结果)可以共用一次度量记录。`/to-tickets` 只需明确哪张工单承担这次联合验证，其他工单引用同一依据；不能由此推断两份规格必须相互等待。规格编号、章节编号和验收编号都不是施工顺序。

**交接时注意版本。** 正式工单中的文档链接指向[发布基线](#发布基线核对)。拆票时同时查阅本次确认的澄清，例如 [Qt 5.15 的队列交付](first-milestone.md#配套验收)。向其他开发者交付施工工单时，所引用的澄清须能从共享版本访问，不能只存在于本地工作区。

## 发布基线核对

以[回填提交 `fca7043`](https://github.com/xialichen/x76c-style-core/commit/fca704318592d4078e7ecff8992bfc8090572f5a)与 CLOSE-01 修订前回读的 #1～#8 为准。以下仅记录发布时的文档检查。修订后已回读 #1，只有 R2、R4 的措辞变化，22 处文档引用未变。后续规格变更以对应 Issue 为准。

-   发布时八份 Issue 的标题及正文与各自审阅稿对应。正文中 227 处固定版本文档引用（含 215 处章节引用）和 22 处工单引用均能定位到相应文件、章节或工单。
-   55 条行为要求均有验收依据。按各份规格验收表的主要归属，680 条[编号场景](../validation/scenarios.md)无重号或遗漏，另有 [TokenId 的 18 项检查](../validation/api.md#tokenid-验收)，共 698 项。联合引用不重复计数；构建、示例及其他未编号要求仍须另查。
-   对照各工单发布时的编号场景行，唯一文字差异是 [TYPE-12](../validation/scenarios.md#类型注册与自定义类型)。[SPEC-02 发布基线](https://github.com/xialichen/x76c-style-core/commit/462d14a6ae9d1607fe978e86add7f3bd8c7d4558)补明两层均为字面值并显式声明同一材质类型，预期结果未变。按 #1 R6 与 #2 R4 联验，无须另立一套合并规则。
