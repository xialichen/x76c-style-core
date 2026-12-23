# 首期功能规格编制清单

[三条交付路径](first-milestone.md#三条首期验收路径) · [已确认的九项行为](specification-review.md) · [开工前待办](open-questions.md#首期施工前优先确认) · [规格与工单约定](../agents/issue-tracker.md)

**[SPEC-01](spec-01-review.md) 已审阅通过，待发布。** 下一份是 SPEC-02「主题定义与组合」。SPEC-02～08 沿用[功能规格编制范本](specification-template.md)，按实际行为确定要求和验收场景，不复制上一份规格的条目数量。

本页跟踪编制与审阅。正式规格放在 GitHub Issues，发布后在对应行补链接。审阅、发布和实现验收是不同状态。下列编号不是工单号、模块划分或施工顺序。

## 编制顺序

| 编号 | 拟编制的规格 | 可复用的依据 | 进度 |
| --- | --- | --- | --- |
| SPEC-01 | 设计 Token 与设计类型 | [标识验收](../validation/api.md#tokenid-验收)、[设计类型与注册](../architecture/token-system.md#内置与自定义设计类型)、FS-06 | [审阅通过，待发布](spec-01-review.md)（5/5） |
| SPEC-02 | 主题定义与组合 | [主题层与编辑目标](../architecture/theme-model.md#主题补丁与修改目标)、FS-04 | 待编制 |
| SPEC-03 | 主题准备与契约校验 | [准备流程](../architecture/theme-model.md#从主题定义到主题快照)、FS-05、FS-06 | 待编制 |
| SPEC-04 | 主题快照与差异比较 | [变更集](../architecture/theme-model.md#主题变更集)、FS-04、FS-05 | 待编制 |
| SPEC-05 | 独立主题运行时 | [提交结果与通知](../validation/scenarios.md#提交结果与通知验收)、FS-07 | 待编制 |
| SPEC-06 | Widgets 单次调色板应用 | [路径 B](first-milestone.md#b--保留应用自己的样式)、FS-01–03 | 待编制 |
| SPEC-07 | 独立样式接入 | [独立采用与恢复](../validation/scenarios.md#路径-c-的独立采用与恢复)、FS-08 | 待编制 |
| SPEC-08 | 代理样式基础实例交付 | [供应与交接](../validation/scenarios.md#基础样式供应与交接)、FS-09 | 待编制 |

## SPEC-01 讨论结论

内置类型只描述设计值，不指定视觉用途。值是否合法、两个值是否相等由设计类型说明；SPEC-03 据此判断本次准备能否成功，SPEC-04 据此比较快照。沿用[类型声明与契约要求](../architecture/token-system.md#主题声明与契约要求)、[类型身份](../architecture/token-system.md#类型身份与跨注册表比较)和[整体替换的默认规则](../architecture/token-system.md#token-合并策略)，不重议已确认的职责。

- [x] **SPEC-01.1 · 颜色与 Alpha**。颜色本身能否带有 Alpha？完全透明时，RGB 是否仍参与查询与比较？
- [x] **SPEC-01.2 · 颜色范围与相等性**。哪些颜色必须能无损表达？不同输入表示同一颜色时，如何验证解析与比较一致？
- [x] **SPEC-01.3 · 尺寸**。`Dimension` 支持哪些单位和取值？怎样区分通用尺寸约束与某个圆角、间距的用途限制？
    - [x] 逻辑像素、符号、小数、零值及设备缩放的影响。
    - [x] 可表示范围、精度及相等性。
- [x] **SPEC-01.4 · 时长**。`Duration` 的单位、精度和合法范围是什么？等值时长如何比较？
    - [x] 毫秒、有符号时间间隔、小数、零值及运行策略的独立性。
    - [x] 可表示范围、精度及相等性。
- [x] **SPEC-01.5 · 覆盖与验收复核**。确认三个内置类型的合并策略、颜色量化规则和第三方设计类型的验收范围。

### SPEC-01.1 · 颜色与 Alpha

**已确认。** `Color` 包含 Alpha，首期不另设 `Opacity`。完全透明时仍可读取和比较 RGB；透明色是有效设计值，不表示缺失、移除覆盖、继承或恢复默认值。见[颜色的值语义](../architecture/token-system.md#颜色与-alpha)及 [C-01～C-08 验收场景](../validation/scenarios.md#颜色与-alpha)。

### SPEC-01.2 · 颜色范围与相等性

**已确认。** 首期内置 `Color` 采用 sRGB，RGBA 各分量按等价于 16 位的精度表达，所有 8 位等级都能无损表示。统一精度后逐分量精确比较，拒绝越界或非有限分量，不隐式裁剪，也不把其他颜色空间的分量直接当作 sRGB。见[颜色范围与相等性](../architecture/token-system.md#颜色范围与相等性)及 [C-09～C-17 验收场景](../validation/scenarios.md#颜色范围与相等性)。

### SPEC-01.3 · 尺寸

**语义已确认。** `Dimension` 表达以设备无关逻辑像素为单位的单个长度量。允许负数、小数和零，不把特定数值解释为控制指令。准备阶段不按设备取整。具体用途的限制、像素对齐和缓存刷新由上层处理。见[尺寸与逻辑像素](../architecture/token-system.md#尺寸与逻辑像素)及 [DIM-01～DIM-12 验收场景](../validation/scenarios.md#尺寸的值语义与设备缩放)。

**数值规则已确认。** 采用等价于 IEEE 754 binary64 的有限数值范围和精度，不另设业务上下限。范围内按最接近值舍入，中点取偶；越界或非零输入会舍入为零时拒绝。按最终数值精确比较，正零与负零相等。见[尺寸的数值范围与相等性](../architecture/token-system.md#尺寸的数值范围与相等性)及 [DIM-13～DIM-22 验收场景](../validation/scenarios.md#尺寸的数值范围与相等性)。

### SPEC-01.4 · 时长

**语义已确认。** `Duration` 表达以毫秒为单位的有符号时间间隔，允许小数，不在主题准备时取整。零和负数不自带禁用、无限期、继承或恢复默认等含义。系统偏好、动画速度和调度策略不直接改变设计值。见[时长与毫秒](../architecture/token-system.md#时长与毫秒)及 [DUR-01～DUR-12 验收场景](../validation/scenarios.md#时长的值语义与运行策略)。

**数值规则已确认。** 时长与尺寸共用 binary64 等价的有限范围与精度、就近舍入且中点取偶、拒绝越界和非零值舍入为零的规则。同类型按最终数值精确比较，正负零相等，不按计时器分辨率比较。时长与尺寸仍是不同的设计类型。见[时长的数值范围与相等性](../architecture/token-system.md#时长的数值范围与相等性)及 [DUR-13～DUR-22 验收场景](../validation/scenarios.md#时长的数值范围与相等性)。

### SPEC-01.5 · 覆盖与验收复核

- [x] **覆盖**：三个内置类型均[整体替换](../architecture/token-system.md#token-合并策略)。不从下层继承颜色分量，不隐式执行数值运算。见 [MERGE-01～04](../validation/scenarios.md#内置类型的整体替换)。
- [x] **颜色量化**：先校验归一化输入，合法分量映射到最近的 16 位等级，中点取偶。合法极小分量可以量化为零，原始越界值不能因此被接受。见 [C-18～22](../validation/scenarios.md#归一化颜色分量的量化)。
- [x] **验收范围**：复核 [TokenId 的 18 项检查](../validation/api.md#tokenid-验收)、三个内置类型各 22 项、4 项整体覆盖，以及 [TYPE-01～15](../validation/scenarios.md#类型注册与自定义类型)。后者包括独立注册、查询与冲突、类型身份、校验、合并、比较及线程安全，不要求动态插件或材质绘制。
