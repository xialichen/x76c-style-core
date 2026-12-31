# 调色板预览与单次应用

[开发者手册](README.md) · [快速接入](../engineering/source-quickstart.md)

## 预览调色板换色

只需链接 `X76C::StyleCore`，无需安装 Qt Widgets 开发组件。可直接运行[独立预览宿主](../validation/build.md#独立调色板预览宿主)。给定就绪的 `ThemeSnapshot snapshot` 和输入 `QPalette input`，无需提交快照、创建应用对象或指定明暗模式：

```cpp
#include <x76c/style/PaletteMapping.h>

using namespace x76c::style;
const PaletteMappingEntry mapping(X76C_TOKEN_ID("accent"), QPalette::Active, QPalette::Highlight);
const Result<QPalette> preview = generatePalette(snapshot, mapping, input);
```

`preview.hasValue()` 为真时，`preview.value()` 是完整候选：仅活动组选区背景使用 `accent` 的纯色画刷。原目标即使是渐变、纹理、图案或无填充，也会整项替换。未映射的窗口渐变和按钮纹理保留各自的内容与变换，其他组的选区背景和低对比度的选区文字也不变。预览不修改输入或应用外观，也不授予写入权限。

用 `preview.value().brush(QPalette::Active, QPalette::Highlight).color().rgba64()` 读取完整的 16 位 sRGB 分量和 Alpha。候选颜色不与背景预合成，也不调整对比度。即使 Alpha 为零，画刷仍为 `Qt::SolidPattern`，并保留原始 RGB。

要同时修改选区背景与文字，逐项列出具体颜色组和角色：

```cpp
const std::vector<PaletteMappingEntry> selection{
    mapping, {X76C_TOKEN_ID("selection.text"), QPalette::Active, QPalette::HighlightedText}};
const Result<QPalette> pairPreview = generatePalette(snapshot, selection, input);
```

多组仍用同一份列表，明确全部组时列出三个具体组，不传 `QPalette::All`：

```cpp
const std::vector<PaletteMappingEntry> highlights{
    mapping,
    {mapping.m_source, QPalette::Inactive, QPalette::Highlight},
    {mapping.m_source, QPalette::Disabled, QPalette::Highlight}};
const Result<QPalette> allGroups = generatePalette(snapshot, highlights, input);
```

三组都采用 `accent`，不推导禁用色，也不改 `HighlightedText`。只选两组就省去第三项；非活动组要独立选色，可将第二项的来源换成 `X76C_TOKEN_ID("selection.inactive")`。同一组和角色重复指定同一完整标识只算一项，仍要检查颜色。指定不同标识时，即使颜色相同或存在引用关系，也会在取色前报告冲突，不按声明顺序覆盖。

任一项失败都不交付部分候选。显式传入 `std::vector<PaletteMappingEntry>{}` 表示一项都不改，仍须提供就绪快照（可以为空）。不能省略映射，也不能用空组集合代替具体组。

失败时将 `preview.failureReason()->id()` 与 `PaletteDiagnostics::missingValue()`、`typeMismatch()`、`invalidTarget()` 或 `sourceConflict()` 比较。按[公开参数约定](../../src/core/include/x76c/style/PaletteMapping.h)读取 `tokenId`、`group`、`role` 定位映射，异源冲突另含 `otherTokenId`。原生值即使是可解析的颜色文本也不满足内置 `Color` 要求。见[调色板预览验收](../validation/build.md#调色板预览验收)。

## 预检应用换色请求

源码接入时，在 `add_subdirectory()` 之前设置 `set(X76C_STYLECORE_BUILD_WIDGETS ON)`。使用同一选项构建并安装完整包后，宿主可改用以下入口。两种方式都只需链接 `X76C::StyleWidgets`，由它传递核心和匹配的 Qt Widgets：

```cmake
find_package(X76CStyleCore CONFIG REQUIRED COMPONENTS Widgets)
target_link_libraries(MyApp PRIVATE X76C::StyleWidgets)
```

默认只构建核心。即使安装完整包，不指定组件时也只加载核心，不查找 Qt Widgets。

仅预览时用 `generatePalette()`。没有换色请求时，无须调用适配层。明确请求换色时，在 GUI 线程上独立核对本次授权。下例中 `app` 是当前 `QApplication`，应用已确认请求有效，并仅授权活动组选区背景：

```cpp
#include <x76c/style/widgets/PalettePreflight.h>

using namespace x76c::style;
widgets::PaletteConditions conditions;
conditions.m_current = true;
conditions.m_authorization = widgets::PaletteAuthorization{&app, {{QPalette::Active, QPalette::Highlight}}};
const Result<std::vector<PaletteMappingEntry>> check = widgets::preflightPalette(
    snapshot, {{X76C_TOKEN_ID("accent"), QPalette::Active, QPalette::Highlight}}, conditions);
```

成功只交付去重后的映射，`diagnostics()` 提示全局设置可能的影响。失败通过 `failureReason()` 定位[拒绝原因和参数](../../src/widgets/include/x76c/style/widgets/PalettePreflight.h)。两者均不写外观、不提交主题；通过不代表已执行，不能把预检结果当作以后的授权。见[预检测试](../validation/build.md#widgets-换色预检)和[两种接入方式](../validation/build.md#独立业务样式宿主)。

## 单次应用调色板

在 GUI 线程调用 `applyPalette()`，无须创建主题上下文。沿用上例的快照和初始条件；`currentConditions()` 由应用提供，针对**原请求及其目标**重新确认有效性、权限、后端能力与隔离要求，不能只返回缓存的预检结论。

```cpp
#include <x76c/style/widgets/PaletteApplication.h>

const widgets::PaletteApplicationResult result = widgets::applyPalette(
    snapshot, {{X76C_TOKEN_ID("accent"), QPalette::Active, QPalette::Highlight}},
    conditions, currentConditions);
```

`m_status` 区分拒绝、空映射、目标已满足和写入后的完成情况。`wrotePalette()` 和 `m_submitted` 记录是否调用设置及传入的整份调色板；`m_targets` 对照目标与实际回读，`m_diagnostics` 提供[结构化诊断](../../src/widgets/include/x76c/style/widgets/PaletteApplication.h)。仅在复核通过且需要改色时，以最新应用配色生成并设置一次。不会提交主题、安装样式、设置字体或自动恢复；下次请求须重新授权。见[业务宿主](../../examples/BusinessStyleHost/main.cpp)的 `verifyApplication`。

在没有授权、隔离或证据异常时，写入后全部满足为 `Applied`，全部未满足为 `NotSatisfied`，两者都有为 `PartiallyApplied`。只要有一项无法可靠确认，就返回 `Unconfirmed`，保留其余目标的结论。重试或宿主改色不改写旧结果和诊断。

若业务环境限制回读，可在写前复核返回的 `PaletteConditions` 中设置 `m_readbackLimit`。设置调色板后，适配层对每个具体画刷（包括映射外画刷）传入 `PaletteTarget`；返回 `std::nullopt` 表示可正常回读，否则返回原因标识，例如 `InactiveSelectionPending`。先检查 `PaletteObservation::m_readbackLimit`：有值时该项为 `TargetUnconfirmed`，不能根据 `m_actual` 或 `satisfied()` 推断成败；无限制且未满足才报 `TargetNotSatisfied`。两种诊断都带完整来源标识、组和角色。见[写后复核验收](../validation/build.md#widgets-换色预检)。

**连带影响与隔离**：若业务样式必然调整正文，在预检与写前复核的 `m_effects` 中列出具体目标，例如 `{{{QPalette::Active, QPalette::WindowText}, false}}`。未接受返回 `EffectNotAccepted`；明确接受后改为 `true`，`ExpectedEffect` 只表示预期，不授权主动改正文。要求字体或指定的映射外画刷严格不变时，用 `m_preserveFont` 或 `m_preserveBrushes`，宿主须在两个时点分别用 `m_canPreserveFont`、`m_canPreserveBrushes` 确认当前能力；不能保证或与必然影响冲突则拒绝，不先写再恢复。

预检和写入前复核时，用 `m_fontEffect` 声明预见的必然字体变化。`PaletteFontEffect::NotAccepted` 拒绝执行，`Accepted` 只接受连带影响，不允许主动设置字体，也不能与字体隔离要求并存。缺省 `NotExpected` 不是不变保证。

写后查看 `m_impacts` 的前后画刷和来源。`PaletteImpact::m_readbackLimit` 有值时仅记录观测限制 `BrushUnconfirmed`，不推断该画刷是否改变；要求隔离时不能确认成功，否则给出警告。`m_submitted` 和写后记录独立保留纹理像素，与应用画刷比较时应检查像素和变换，不能依赖缓存标识或直接比较整份 `QPalette`。复核返回的 `m_evidence` 可同步提供本次 `PaletteEvidence`：只有样式处理记录能确认最终差异时才填 `m_styleChanges`；仅有事件、预期或色差时保留 `Unknown`。`m_adapterWrites`、`m_adapterWroteFont` 仅用于审计确认的适配层主动操作，不含业务自行设置。每项的 `m_unauthorizedWrite` 与 `m_origin` 分别记录主动越权和终态差异来源。两者可同时有证据，即使终态没有色差也保留越权记录。越权或隔离失败为 `ConstraintViolated`，优先于 `Unconfirmed`，仍可查 `m_targets`。字体无法可靠比较时填 `m_fontReadbackLimit` 原因，结果 `m_fontChanged` 为空；未要求字体隔离时仅警告，要求隔离时无法确认。证据回调抛异常不会抹去目标回读，也不报完整成功。

**按项恢复**：发现额外变化后不自动写回。宿主从 `result.m_impacts` 选出仍适用的项，用新的 `PaletteConditions` 单独授权，在 GUI 线程调用 `widgets::restorePalette(selected, conditions, recheck)`。预检及写前复核均要求授权覆盖全部目标、原影响可确认且当前画刷仍与 `m_after` 相同。即使颜色相同，宿主已改选也须在复核时报告失效。通过后只在最新配色上恢复所选 `m_before`，包括渐变和纹理。

原设置与恢复是两份独立记录。`PaletteRestorationResult::wrotePalette()` 为假时没有尝试；否则 `m_targets` 逐项报告 `Restored`、`NotRestored` 或 `Unconfirmed`，对照原画刷、实际回读和限制原因。整体状态另计隔离与越权。恢复不撤回 Qt 事件，不保证原子回滚，也不恢复旧主题。见[恢复验收](../validation/build.md#widgets-换色预检)。

宿主在预检后更换样式或配色，不等于撤销或授予权限。复核仍通过时，以新环境中的实际画刷判断是否需要写入。若上次映射了 `Highlight` 和 `Text`，这次只想改选区，应发起仅映射 `Highlight` 的新请求并重新授权；正文保留当前画刷，不恢复历史颜色。只缩小授权而保留原映射会导致整组拒绝。

写入前由宿主确认原请求仍是当前选择，不比较不同上下文的版本，也不按到达顺序决定。已知失效时，在复核返回的 `PaletteConditions::m_invalidation` 中指定 `PaletteInvalidation` 的 `RequestReplaced`（例如同版本改选映射）、`RequestExpired`、`WriteTargetInvalid` 或 `AuthorizationRevoked`。这些原因优先于 `m_current` 和授权，整组拒绝并报告同名诊断。无法确认时不要沿用旧条件；空回调或回调抛出异常会得到 `RequestNotCurrent`。见业务宿主 `verifyRequestChoice`。

预览不授予写入权限。用户确认时，传入快照和映射并重新授权，不要把旧候选整份写回。比如预览后应用改为白字深灰底，或两次换色之间替换了按钮纹理，只映射 `Active / Highlight` 时会保留最新的正文、背景和按钮画刷。参见业务宿主的 `verifyPreview`。

`Applied` 确认本次写入后应用调色板的目标画刷已满足要求，不保证控件采用该角色。[业务样式宿主](../validation/build.md#独立业务样式宿主) 中，`Active / Highlight` 的候选和回读都是紫色纯色，宿主安装的样式仍把列表选区画成绿色。适配层不会为此替换样式或调整其他配色。

多组、多角色直接传入与预览相同的映射列表，初始授权和写前复核都须覆盖全部具体目标，包括已满足项。扩大授权不会增加映射目标。任一项不合法就整组拒绝；只要一项仍需换色，就按完整映射执行并逐项复核。若全部已满足，即使未映射画刷已变化，也会保留现状并返回 `AlreadySatisfied`。参见[双目标对照](../validation/build.md#独立业务样式宿主) `verifySelectionPair`。

目标已满足要求画刷为 `Qt::SolidPattern`，且 RGBA 四个分量的 16 位等级逐一相同。即使 Alpha 为零也比较 RGB；同色渐变、纹理、图案或无填充都不能替代纯色。判断本次结果可用 `PaletteObservation::satisfied()`，不必折算成 8 位颜色或从控件显示效果推断。

## 协调主题提交与换色

若同步主题订阅者需要在通知时读到本次换色结果，不要先调用 `context.submit()` 再换色。让目标 `ThemeContext` 与 `QApplication` 同属 GUI 线程，由应用在该线程调用 [`widgets::switchPalette()`](../../src/widgets/include/x76c/style/widgets/PaletteSwitch.h)。无需管理器，也不改变独立上下文的线程要求。

```cpp
#include <x76c/style/widgets/PaletteSwitch.h>

// forest 已准备好两个颜色 Token。宿主提供 selectionConditions，
// 每次调用都复核当前请求和两组 Highlight 的单次授权。
std::optional<widgets::PaletteApplicationResult> backend;
const widgets::PaletteSwitchResult attempt = widgets::switchPalette(
    context, ThemeState(forest, EffectiveAppearance::Light),
    {{X76C_TOKEN_ID("accent"), QPalette::Active, QPalette::Highlight},
     {X76C_TOKEN_ID("selection.inactive"), QPalette::Inactive, QPalette::Highlight}},
    selectionConditions(), selectionConditions,
    [&backend](const widgets::PaletteApplicationResult &result) { backend = result; });
```

- `m_preflight` 失败时查 `failureReason()`，没有 `m_submission`。预检通过但提交被拒绝时，`m_submission->failure()` 给出原因。两者都没有 `m_application`，不换色、不发布。
- 提交成功后才复核授权并按最新配色执行。可选的末尾回调在 `m_application` 确定后同步收到本次结果，随后仅对真实变更发布一次主题通知。原生事件可读到已提交的状态，但不代表后端已完成。无变化提交仍复核换色，不增版、不发布。

提交成功后，分别看 `m_submission->status()` 和 `m_application->wrotePalette()`。`Changed` 即使遇到空映射（`NoTargets`）或目标已满足（`AlreadySatisfied`），也正常增版并通知，不写调色板。`Unchanged` 时若宿主已改色，新授权仍可写回目标颜色，不必等通知。每次请求结束后授权即止。

`attempt.isPartialSuccess()` 表示同次切换已确认提交，但后端拒绝执行、全部未满足、仅部分完成或违反明确约束。后端 `Unconfirmed` 不据此判成失败或成功，须查看 `m_targets` 和诊断确认已知范围与观测限制。真实变更仍在后端结果确定后发布一次，不自动重试或回退主题。

只提交主题用 `context.submit()`，不触发换色。之后独立调用 `widgets::applyPalette()` 只返回本次后端结果，即使失败也不改写先前提交或重复通知。

见[业务宿主](../../examples/BusinessStyleHost/main.cpp)的 `verifySwitch`。如只需返回结果，省略末尾回调即可。

### 只重试换色

例如，上例中 Forest 已提交到版本 6，但活动组和非活动组的选区均未满足。若用户仍要这次换色，**重新授权完整映射，只调用 `applyPalette()`**。保留 `attempt`，另读本次结果，不再调用 `switchPalette()`：

```cpp
// retryConditions 由宿主提供，每次都针对原请求读取当前选择与本次授权。
const widgets::PaletteApplicationResult retry = widgets::applyPalette(
    forest, attempt.m_preflight.value(), retryConditions(), retryConditions);
```

宿主先确认仍选用原来源，再在该上下文内核对 `attempt.m_submission->confirmedRevision()`，并核对映射是否仍是原选择。即使同为版本 6，改选来源或映射也应填 `m_invalidation = widgets::PaletteInvalidation::RequestReplaced`。所依据状态已变用 `RequestExpired`，撤销授权用 `AuthorizationRevoked`；不确定时保持 `m_current = false`。用户明确选回原配色时按新请求检查和授权，不重放旧操作。见[重试验收](../validation/build.md#widgets-换色预检)。
