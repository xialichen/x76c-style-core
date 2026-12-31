# 主题定义、补丁与组合

[开发者手册](README.md) · [快速接入](../engineering/source-quickstart.md) · [下一章：主题准备、契约与快照](snapshots.md)

## 在内存中创建和读取主题定义与主题层

[`ThemeDefinition`](../../src/core/include/x76c/style/ThemeDefinition.h) 和它的别名 `ThemeLayer` 都从声明序列独立创建，允许空输入和部分定义。不要先用映射去重：同一份输入的完整标识重复时，`create()` 返回失败，无部分结果。[重复诊断](../design/diagnostics.md#主题声明冲突)给出冲突的完整名称。

```cpp
#include <x76c/style/ThemeDefinition.h>

using namespace x76c::style;
const TokenId accent = X76C_TOKEN_ID("accent");
const TokenId background = X76C_TOKEN_ID("button.background");
const Result<ThemeLayer> layer = ThemeLayer::create({
    {background, TokenDefinition::reference(accent)},
    {X76C_TOKEN_ID("button.radius"), TokenDefinition::literal(6)}
});
if (layer.hasValue())
{
    const auto item = layer.value().find(background);
    // 即使层内没有 accent，也能取得引用的直接目标。
    const bool followsAccent = item && item->referenceTarget() == accent;
}
```

`find()` 缺项返回空。`literal()` 和 `reference()` 的第二个参数可传 `TypeId`；`declaredType()` 只读该项的声明，不要求已注册。字面值用 `storageType()` 查看原生类型，`literalValue<int>()` 只复制整数 `int`，不转换 `double`。扩展结构体无需注册为 Qt 元类型，但必须能稳定地按值复制并自行持有嵌套数据。直接传入的 `QString` 和 `QByteArray` 会独立复制，包括 `fromRawData()` 的内容。

## 用补丁编辑原始定义或层

`ThemeDefinition.h` 中的 `ThemePatch` 只描述修改，不保存目标。应用时传入可写的 `ThemeDefinition` 或 `ThemeLayer`，不需要注册表，不改变此前的组合结果。

```cpp
const TokenId accent = X76C_TOKEN_ID("accent");
const ThemePatch paint = ThemePatch::set(accent, TokenDefinition::literal(QStringLiteral("#800080")));
const ThemePatch clear = ThemePatch::remove(accent);
const auto created = ThemeLayer::create({});
if (created.hasValue())
{
    ThemeLayer user = created.value();
    const Result<PatchChange> added = paint.apply(&user);   // Changed
    const Result<PatchChange> again = paint.apply(&user);   // Unchanged
    const Result<PatchChange> removed = clear.apply(&user); // Changed
    const Result<PatchChange> absent = clear.apply(&user);  // Unchanged
}
```

`set()` 新增或整体替换一项，包括引用和显式类型声明，不继承旧字段、不做跨层合并。只比较指定目标中的[原始定义](../architecture/theme-model.md#原始定义相等性与补丁结果)。完整类型声明和引用目标都相同时，无需解析就返回 `Unchanged`。换成同色的另一引用、固定为同色字面值、增删声明或将整数 `6` 改为浮点数 `6.0` 都返回 `Changed`。

字面值须原生类型和内容均相同。可直接比较整数、浮点数、`QString`、`QByteArray`、`TokenId`、三个内置设计值及其支持的 `BinaryInput` 和 `ColorInput` 原始字段。文本和字节区分 null 与非 null 空值，浮点数区分正负零。无法确认相等时（如 NaN 或未支持的扩展载荷），保留新定义并返回 `Changed`。

没有类型实现时，也可用 `QJsonObject`、`QJsonArray` 或 `QJsonValue` 保存未知类型的字面值。补丁按字段名、数组顺序及 Qt 实际保留的 JSON 值类型和内容比较，不序列化。若输入在构造时已损失精度（如 Qt 5 中的部分大整数），编辑器无法恢复区别。其他未支持的载荷即使定义了 `operator==` 也不调用它。

`remove()` 只查指定目标，缺项成功且无修改。空指针与空层不同：`apply(nullptr)` 失败，可通过 `failureReason()` 读取[无效目标诊断](../design/diagnostics.md#无效补丁目标)。

用 `ThemePatch::batch({paint, ThemePatch::remove(X76C_TOKEN_ID("delay"))})` 合并意图，再调用一次 `apply(&user)`。任一项改变就返回 `Changed`，全部不变（包括 `batch({})`）返回 `Unchanged`。同一完整标识出现两次即整份拒绝，哪怕两次设置相同。

动态输入可用 `set(QString, std::optional<TokenDefinition>)`、`remove(QString)` 或 `setReference(TokenId, QString)`。非法标识、缺失定义和非法引用目标不会被跳过，`apply()` 返回[结构化诊断](../design/diagnostics.md#补丁操作错误)，目标保留此前成功的编辑。见[主题补丁验收](../validation/build.md#主题补丁的独立验收)。

`apply()` 成功只表示草稿已接受这次编辑。例如，声明为 `Color` 的 `"not-a-color"` 可以写入，但随后调用 `EffectiveThemeDefinition::compose()` 会失败，即使上层提供了合法覆盖。草稿不会回滚，另用一份补丁只修正错误项即可重试。编辑和组合都不会提交主题、写文件或改变外观。见[草稿验收](../validation/build.md#主题草稿的独立验收)。

### 用同一补丁预览和正式覆盖

[ThemePatchHost](../../tests/integration/ThemePatchHost/main.cpp) 先对预览层调用 `fixBlue.apply(&preview)`，再对用户层调用 `fixBlue.apply(&user)`。两次都是 `Changed`。宿主为颜色文本显式声明 `Color`，不靠字符串形状推断类型。只组合基础主题和用户层时，预览不会影响主界面。正式覆盖后，即使 `accent` 改为紫色，`button.background` 仍是固定蓝色。移除用户层的背景定义再组合，得到的是指向 `accent` 的引用，而非历史颜色。

在仓库根目录执行以下单配置 Release 命令。`QT_PREFIX` 指向 Qt 套件，`STYLE_PREFIX` 指向与之匹配的已迁移安装前缀。两种方式可独立运行，均无需 Widgets 或显示服务。

```sh
# 源码接入
cmake -S tests/integration/ThemePatchHost -B build/patch-source -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH="$QT_PREFIX"
cmake --build build/patch-source --target ThemePatchHost
(cd build/patch-source && ctest -V)

# 安装包接入
cmake -S tests/integration/ThemePatchHost -B build/patch-package -DCMAKE_BUILD_TYPE=Release \
    -DTHEME_PATCH_HOST_USE_PACKAGE=ON -DCMAKE_PREFIX_PATH="$STYLE_PREFIX;$QT_PREFIX"
cmake --build build/patch-package --target ThemePatchHost
(cd build/patch-package && ctest -V)
```

见[源码与迁移安装包验收](../validation/build.md#主题补丁宿主的源码与迁移安装包验收)，包括在源码树外单独构建宿主的步骤。

## 按指定层序组合主题

同一头文件提供 `EffectiveThemeDefinition::compose()`。显式传入基础定义，可以为空；省略层列表时只用基础定义。以下 `base`、`brand` 和 `user` 是已创建的定义和层，调用期间须保持有效。

```cpp
const Result<EffectiveThemeDefinition> mainTheme = EffectiveThemeDefinition::compose(base, {brand});
const Result<EffectiveThemeDefinition> preview = EffectiveThemeDefinition::compose(base, {brand, user});
if (preview.hasValue())
{
    const std::optional<TokenDefinition> accent = preview.value().find(X76C_TOKEN_ID("accent"));
}
```

也可直接传入 `create()` 的结果，例如 `EffectiveThemeDefinition::compose(baseResult, {brandResult, draftResult}, registry)`。不要过滤掉已选的失败结果。省略第三个参数时只使用内置类型；传入自己的 `TypeRegistry` 时，自定义类型按注册的局部检查规则或默认的完整解析检查。

只检查所选输入中显式声明已知类型的字面值。`Color` 接受已构造的颜色、`QString` 格式的 `#RRGGBB`、8 位 `ColorInput<ColorInteger>`、归一化 `ColorInput<long double>` 和 `ColorInput<ColorRatio>`；16 位分量先用 `Color::from16Bit()` 构造。`Dimension` 和 `Duration` 分别接受同种设计值，以及 `double`、至多 64 位的非布尔整数或 `BinaryInput`，单位分别是逻辑像素和毫秒。检查不改写原始值。

如需在同一层里同时指出重复标识和独立的非法字面值，用 `EffectiveThemeDefinition::composeDeclarations()` 直接传入原始声明批次。若只传入构造失败的结果，则该结果不再包含原始条目，组合器仍会检查其他输入。

任何输入失败都不交付有效定义。用 `failureReason()` 读取原始主因，遍历 `diagnostics()` 查看原诊断和 `ThemeDiagnostics::invalidInput()` 定位信息：`inputIndex` 为 0 表示基础定义，层从 1 开始；`tokenId` 是完整标识，字面值错误另有 `namespace`、`localName`。`causeDomain` 和 `causeCode` 指明原失败种类。定位记录把原诊断的参数按原类型保存在 `cause.` 加原名的键下，例如 `cause.radius`，不需要按排列顺序配对。也可直接用 `ThemeDiagnostics::invalidInputDetails()` 取得层序号、完整标识、类型和原名参数，用 `duplicateTokenDetails()` 读取冲突标识。

全部通过后，后层缺项保留原定义，同名项默认由后层整体替换。例如用未声明类型的整数 `8` 覆盖 `Dimension(6)`，得到的仍是未声明类型的整数 `8`。引用只保留直接目标和自身声明，未知类型保留类型标识和原始数据。组合不求值引用。更换层序或取消选择时重新调用即可，原输入和此前的结果不变。见[层序组合](../validation/build.md#主题层序组合的独立验收)和[已选输入检查](../validation/build.md#已选输入检查的独立验收)。

要按字段合并材质，请将允许局部输入并提供合并策略的类型注册到 `registry`，调用 `EffectiveThemeDefinition::compose(base, {user}, registry)`。只有当前下层和新上层都是字面值，且各自显式声明的类型在本表中身份一致并提供策略时，才调用 `mergeCustom()`。契约不能补足声明。成功产物仍是可继续组合的原始输入；策略失败不回退，保留主因和附加诊断，位置指向本次覆盖的上层，不交付部分定义。见[专用合并验收](../validation/build.md#主题层专用合并的独立验收)。
