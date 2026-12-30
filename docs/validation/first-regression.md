# 首期规格与回归入口

从[联合验收记录](first-milestone.md)追溯到八份正式规格的 55 项行为要求。下表列出 `9066a5d` 完整开发预设中的代表性 CTest 名称，方便排查回归；不表示一项测试足以替代该要求的全部场景。工单中的固定版本、[场景](scenarios.md)及[接口验收](api.md)说明输入与预期。

使用 `development` 默认构建目录完成[开发构建](build.md#示例-abc)后可按名称筛选。若通过 `-B` 单独指定了套件目录，下例改用该目录：

```sh
ctest --test-dir build/development -C Debug -R '^Widgets[.]SharedPreview$' --no-tests=error --output-on-failure
```

`TokenId.Qt5QueuedDelivery` 只在 Qt 5.15 运行。[FirstJoint](../../tests/integration/FirstJoint/) 是另行配置的安装包工程，不在这里的测试清单中。

## SPEC-01 · 设计 Token 与设计类型

[#1](https://github.com/xialichen/x76c-style-core/issues/1) · [验收评论](https://github.com/xialichen/x76c-style-core/issues/1#issuecomment-8190954998) · [实施记录](build.md#tokenid-首次源码接入)

| 要求 | 典型 CTest 入口 |
|---|---|
| R1 · 标识与身份 | `TokenId.Valid`、`TokenId.Parse`、`TokenId.Keys`、`TokenId.Qt5QueuedDelivery`、`Examples.X76CPathA` |
| R2 · 确定设计类型 | `ThemePreparation.Native`、`ThemePreparation.Builtins`、`ThemePreparation.ReferenceType`、`ThemePreparation.Contract` |
| R3 · 内置设计值 | `Color.Value`、`Dimension.Value`、`Duration.Value`、`DesignValues.ConsumerPolicies` |
| R4 · 覆盖与比较 | `ThemeDefinition.Merge`、`ThemeChangeSet.Compare`、`ThemeChangeSet.Reference` |
| R5 · 缺值和失败边界 | `ThemePreparation.Contract`、`ThemePreparation.Builtins`、`ThemeSnapshot.TokenIds` |
| R6 · 类型注册与第三方扩展 | `TypeRegistry.Builtins`、`TypeRegistry.Custom`、`ThemeChangeSet.Material` |

## SPEC-02 · 主题定义与组合

[#2](https://github.com/xialichen/x76c-style-core/issues/2) · [验收评论](https://github.com/xialichen/x76c-style-core/issues/2#issuecomment-8172361047) · [实施记录](spec-02-runs.md)

| 要求 | 典型 CTest 入口 |
|---|---|
| R1 · 每份输入中的标识唯一 | `ThemeDefinition.Input`、`ThemeDefinition.Validation` |
| R2 · 按本次选择组合，不改写输入 | `ThemeDefinition.Composition`、`ThemeDefinition.Validation` |
| R3 · 整体替换与类型声明 | `ThemeDefinition.Composition`、`ThemeDefinition.Merge` |
| R4 · 专用合并的条件与失败处理 | `ThemeDefinition.Merge` |
| R5 · 补丁只修改显式指定的目标 | `ThemeDefinition.Patch`、`Examples.X76CPathA` |
| R6 · 一次编辑整体成功或失败，允许保留草稿 | `ThemeDefinition.Patch`、`ThemeDefinition.Draft` |
| R7 · 按原始定义判断整份补丁的结果 | `ThemeDefinition.Patch`、`ThemeChangeSet.Reference`、`Examples.X76CPathA` |

## SPEC-03 · 主题准备与契约校验

[#3](https://github.com/xialichen/x76c-style-core/issues/3) · [验收评论](https://github.com/xialichen/x76c-style-core/issues/3#issuecomment-8210140081) · [实施记录](spec-03-runs.md)

| 要求 | 典型 CTest 入口 |
|---|---|
| R1 · 区分组合完成与准备成功 | `ThemePreparation.Native`、`ThemePreparation.Builtins` |
| R2 · 引用取得目标的解析结果 | `ThemePreparation.ReferenceType`、`ThemePreparation.Contract`、`Examples.X76CPathA` |
| R3 · 追溯不可用依赖，区分缺失与未知类型 | `ThemePreparation.ReferenceType`、`ThemeChangeSet.Material`、`Examples.X76CPathA` |
| R4 · 分开判断契约兼容性与本次使用要求 | `ThemePreparation.Contract`、`ConsumerCheck.LocalRequirements`、`Widgets.SharedPreview` |
| R5 · 逐项检查有效定义中的表达方式 | `ThemePreparation.Contract`、`ThemePreparation.ReferenceType` |
| R6 · 收集有依据的独立问题 | `ThemePreparation.Native`、`ThemePreparation.Contract` |
| R7 · 重试隔离与准备的独立性 | `Examples.X76CPathA`、`Examples.X76CPathB` |

## SPEC-04 · 主题快照与差异比较

[#4](https://github.com/xialichen/x76c-style-core/issues/4) · [验收评论](https://github.com/xialichen/x76c-style-core/issues/4#issuecomment-8190663495) · [实施记录](spec-04-runs.md)

| 要求 | 典型 CTest 入口 |
|---|---|
| R1 · 发现全部可用项 | `ThemeSnapshot.TokenIds`、`Examples.X76CPathA` |
| R2 · 不预设类型即可识别实际值类型 | `ThemeSnapshot.TokenIds`、`ThemePreparation.ReferenceType`、`Examples.X76CPathA` |
| R3 · 严格按预期类型取值 | `ThemeSnapshot.TokenIds`、`ConsumerCheck.LocalRequirements` |
| R4 · 保持已交付快照及独立取值稳定 | `ThemeSnapshot.Lifetime` |
| R5 · 只比较指定的两个端点 | `ThemeChangeSet.Compare`、`ThemeChangeSet.Reference`、`ThemeChangeSet.Material` |
| R6 · 变更集只记录标识和类别 | `ThemeChangeSet.Compare`、`ThemeChangeSet.Reference`、`Examples.X76CPathA` |
| R7 · 安全交接，不触发生效 | `ThemeSnapshot.Lifetime`、`ThemeChangeSet.Compare`、`ThemeContext.Outcomes` |

## SPEC-05 · 独立主题运行时

[#5](https://github.com/xialichen/x76c-style-core/issues/5) · [验收评论](https://github.com/xialichen/x76c-style-core/issues/5#issuecomment-8210144653) · [实施记录](spec-05-runs.md)

| 要求 | 典型 CTest 入口 |
|---|---|
| R1 · 接纳就绪快照，隔离不同上下文 | `ThemeContext.InitialState`、`ThemeContext.Consumers` |
| R2 · 按完整状态决定是否生效 | `ThemeContext.Submission`、`ThemeContext.Outcomes` |
| R3 · 提交者直接获知本次结果和版本 | `ThemeContext.Outcomes`、`ThemeContext.Publication`、`Examples.X76CPathB` |
| R4 · 为每份辅助订阅确定初始状态 | `ThemeContext.Subscription`、`ThemeContext.Publication` |
| R5 · 按单份订阅交付不可变通知 | `ThemeContext.Delivery`、`ThemeContext.Consumers` |
| R6 · 取消只阻止尚未开始的回调 | `ThemeContext.Subscription`、`ThemeContext.Delivery`、`Widgets.OutlineStyle` |
| R7 · 保留已交付结果，销毁不产生主题变化 | `ThemeContext.Delivery`、`ThemeContext.Outcomes`、`Widgets.SharedPreview` |

## SPEC-06 · Widgets 单次调色板应用

[#6](https://github.com/xialichen/x76c-style-core/issues/6) · [验收评论](https://github.com/xialichen/x76c-style-core/issues/6#issuecomment-8190671255) · [实施记录](spec-06-runs.md)

| 要求 | 典型 CTest 入口 |
|---|---|
| R1 · 只生成候选调色板，不接管应用外观 | `PaletteMapping.Preview`、`Examples.X76CPathB` |
| R2 · 逐个确定来源，整组检查映射 | `PaletteMapping.Preview`、`Widgets.PalettePreflight` |
| R3 · 以纯色替换目标，保留未映射画刷 | `PaletteMapping.Preview`、`Examples.X76CPathB` |
| R4 · 复核本次授权，目标已满足时不写入 | `Widgets.PalettePreflight`、`Examples.X76CPathB` |
| R5 · 分别报告写入事实与本次完成情况 | `Examples.X76CPathB` |
| R6 · 区分外观影响，恢复也须授权 | `Examples.X76CPathB` |
| R7 · 分别报告主题提交与后端应用结果 | `ThemeContext.Publication`、`Examples.X76CPathB`、`Widgets.SharedPreview` |

## SPEC-07 · 独立样式接入

[#7](https://github.com/xialichen/x76c-style-core/issues/7) · [验收评论](https://github.com/xialichen/x76c-style-core/issues/7#issuecomment-8210149474) · [实施记录](spec-07-runs.md)

| 要求 | 典型 CTest 入口 |
|---|---|
| R1 · 区分首次交付、首次采用与安装就绪 | `Widgets.FillStyle`、`Widgets.OutlineStyle` |
| R2 · 按消费者局部要求判断，独立报告采用结果 | `ConsumerCheck.LocalRequirements`、`Widgets.SharedPreview` |
| R3 · 根据实际采用的状态判断差异和刷新范围 | `ThemeState.Reconciliation`、`Widgets.OutlineStyle`、`Examples.X76CPathC` |
| R4 · 区分当前接收来源与已采用状态来源 | `Widgets.OutlineStyle`、`Widgets.SharedPreview` |
| R5 · 复核迟到任务，保留仍可安全使用的数据 | `Widgets.OutlineStyle`、`Widgets.SharedPreview` |
| R6 · 分别渲染按钮，验证主题颜色和实际度量 | `Widgets.FillStyle`、`Widgets.OutlineStyle`、`Examples.X76CPathC` |
| R7 · 保留应用的外观控制权与样式库的契约选择权 | `Widgets.PreviewCalls`、`Widgets.SharedPreview`、`Examples.X76CPathC` |

## SPEC-08 · 代理样式基础实例交付

[#8](https://github.com/xialichen/x76c-style-core/issues/8) · [验收评论](https://github.com/xialichen/x76c-style-core/issues/8#issuecomment-8214164134) · [实施记录](spec-08-runs.md)

| 要求 | 典型 CTest 入口 |
|---|---|
| R1 · 按明确要求重建当前实现，验证实际委托 | `Widgets.SharedPreview`、`Examples.X76CPathC` |
| R2 · 同时满足双方必需条件，不以默认行为掩盖供应失败 | `Widgets.SharedPreview`、`Widgets.PreviewCalls` |
| R3 · 交付方保证有权转交，接收方拒绝已知冲突 | `Widgets.SharedPreview` |
| R4 · 以实际接管确定失败后的清理责任 | `Widgets.SharedPreview` |
| R5 · 区分保留预览与放弃候选，分别清理独立实例 | `Widgets.SharedPreview`、`Examples.X76CPathC` |
| R6 · 报告真实失败阶段，保留可独立读取的诊断 | `Widgets.SharedPreview` |
| R7 · 隔离主题提交和全局外观，允许单独恢复候选 | `Widgets.SharedPreview`、`Widgets.PreviewCalls`、`Examples.X76CPathC` |

## 联合判断

- 引用与字面值分开检查。[主题和契约均未指定设计类型](../architecture/token-system.md#主题声明与契约要求)的字面值保留原生存储类型，引用则沿用目标的解析结果。组合前的局部检查不能替代准备阶段的完整解析。
- 比较不可靠时，用包含真实原生值的独立快照验证保守判定，不把未注册的设计类型当作该输入。描边恢复时分别验证重新比较和完整刷新，不强制同一实例实现两种策略。
- PAL-03 由 [#88](https://github.com/xialichen/x76c-style-core/issues/88) 主验，[#91](https://github.com/xialichen/x76c-style-core/issues/91) 在安装包边界复验，不重复计入场景。代理交接验到安装前预览和放弃，不用临时全局安装替代。
