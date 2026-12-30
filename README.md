# X76C StyleCore

> Shared Style Infrastructure for Qt

X76C StyleCore 是面向独立 Qt 样式库的共享基础设施。它让样式库复用设计 Token 处理、主题状态与可选的外观集成能力，同时保留各自的绘制方式和视觉语言。

**首期基础能力已通过[八份规格联合验收](docs/validation/first-milestone.md)。** 从[三个独立示例](#运行示例)选择接入方式。只处理主题数据、保留已有样式换色，或开发共享主题的样式库，都不要求安装指定样式。验收基线不代表正式发布或长期兼容承诺。

[公共契约边界](docs/engineering/public-contract.md)说明使用者可依赖的接口、行为和构建约定，以及它们与示例代码的区别。预览版在同一兼容系列内支持重新构建后向新版升级，不能假定只替换动态库即可。见[预览版兼容策略](docs/engineering/preview-compatibility.md)。

首个计划公开发行的版本是 **0.1.0 — Developer Preview**，尚未发行。首发提供源码，使用者自行提供 Qt，可嵌入工程或自行构建安装。从[解压源码完成两种接入](docs/engineering/source-quickstart.md)。见[平台支持与首发补验](docs/engineering/platform-support.md)、[版本治理](docs/engineering/versioning.md)和[变更记录](CHANGELOG.md)。

## 按需接入

| 目标 | 使用入口 |
| --- | --- |
| 定义 Token 和诊断 | [创建标识](#创建第一个-token-标识) · [解析](docs/design/token-id.md#tokenid-的动态解析入口) · [比较与哈希](docs/design/token-id.md#tokenid-的比较与哈希) · [创建和读取诊断](docs/design/diagnostics.md#创建与只读访问) · [诊断参数](#提交一条诊断的参数) · [`Result<T>`](docs/design/operation-results.md#单值结果与适用边界) |
| 读取与扩展设计值 | [sRGB 颜色](#读取和比较-srgb-颜色) · [逻辑尺寸](#读取和比较逻辑尺寸) · [毫秒时长](#读取和比较毫秒时长) · [查找内置类型](#查找内置设计类型) · [注册自定义类型](#注册自定义设计类型) |
| 实现自定义类型策略 | [局部检查](#检查自定义类型的局部字面输入) · [完整解析](#解析完整字面值) · [专用合并](#组合自定义类型的原始输入) |
| 编辑与检查主题 | [定义与主题层](#在内存中创建和读取主题定义与主题层) · [补丁](#用补丁编辑原始定义或层) · [组合](#按指定层序组合主题) · [准备](#独立准备主题) · [快照差异](#直接比较就绪快照) |
| 运行主题和接入样式 | [独立上下文](#创建独立主题上下文) · [提交与通知](#提交配色和接收变更) · [消费者局部要求](#检查消费者局部要求) · [调色板候选](#预览调色板换色) |
| 可选的 Widgets 后端 | [预检](#预检应用换色请求) · [单次应用](#单次应用调色板) · [协调主题提交与换色](#协调主题提交与换色) |

## 运行示例

在已配置 Qt 套件的环境中，用 `cmake -S . -B build/examples -DX76C_STYLECORE_BUILD_EXAMPLES=ON` 配置，再用 `cmake --build build/examples --config Debug --target X76CPathA` 构建[主题快照检查工具](examples/ThemeSnapshotHost/)。它只依赖核心，不需要应用对象、主题上下文或显示服务。

配置时另加 `-DX76C_STYLECORE_BUILD_WIDGETS=ON` 可构建两个图形示例。它们短暂显示窗口，检查实际绘制，输出结果后自动退出，不需要启用测试。

-   `X76CPathB`：[业务样式宿主](examples/BusinessStyleHost/)保留应用自己的样式，演示单次授权换色以及 Ocean → Forest 部分完成后的重试与免写。
-   `X76CPathC`：[独立样式预览](examples/StylePreviewHost/)让两款按钮样式共用一个主题上下文。观察 `C4`：填充已变紫，描边因为缺少 `border.width` 仍是绿色。`outline=2/1` 表示收到版本 2、实际使用版本 1。`C5` 只补回宽度，描边也变紫，留白从 8 变成 10。

```sh
cmake -S . -B build/preview -G "Ninja Multi-Config" -DCMAKE_PREFIX_PATH="${QT_PREFIX:?}" \
    -DX76C_STYLECORE_BUILD_EXAMPLES=ON -DX76C_STYLECORE_BUILD_WIDGETS=ON
cmake --build build/preview --config Release --target X76CPathC
```

在对应 Qt 的图形会话中运行 `build/preview/examples/Release/X76CPathC`；Windows 默认动态构建运行 `build/preview/src/core/Release/X76CPathC.exe`。参见[完整开发预设](docs/validation/build.md#示例-abc)和[独立预览接入](docs/validation/build.md#独立样式预览宿主)。

## 创建第一个 Token 标识

宿主提供 Qt 5.15 或 Qt 6.5 及以上的 Core、Gui 开发组件。假设项目位于宿主的 `third_party/x76c-style-core` 目录，已有可执行目标 `MyApp`：

```cmake
add_subdirectory(third_party/x76c-style-core)
target_link_libraries(MyApp PRIVATE X76C::StyleCore)
```

改用[已安装的核心库](docs/validation/build.md#tokenid-安装包消费)时，向 CMake 提供安装前缀和匹配的 Qt 套件，用 `find_package(X76CStyleCore CONFIG REQUIRED)` 替换 `add_subdirectory()`，链接语句和 C++ 源码不变。

```cpp
#include <x76c/style/TokenId.h>

const x76c::style::TokenId id = X76C_TOKEN_ID("color.primary");
const QString name = id.toString();
const QByteArray bytes = id.toByteArray();
```

标识区分大小写。点号分隔的每一段必须非空，只能含 ASCII 字母、数字、下划线和连字符。宏只接受字符串字面量，`"color..primary"` 等非法输入在编译期被拒绝。使用这一能力不需要 Widgets 或应用对象。见[独立宿主](tests/integration/TokenIdHost/)和[构建与验证步骤](docs/validation/build.md#tokenid-首次源码接入)。

运行时使用 `TokenId::parse()`，传入 `QString` 或明确长度的 `QByteArray`。例如，在函数内定位第一个空分段：

```cpp
const auto parsed = x76c::style::TokenId::parse(QStringLiteral("color..primary"));
if (const auto *reason = parsed.failureReason())
{
    const auto details = x76c::style::TokenDiagnostics::emptySegmentDetails(*reason);
    // 本例 details 有值，m_offset 为 6，按 UTF-16 代码单元计。
}
```

成功时从具名结果的 `value()` 读取标识。失败时不要调用 `value()`；四种错误均可[按完整标识读取详情](docs/design/token-id.md#tokenid-解析诊断的公开参数)。

## 读取和比较 sRGB 颜色

[`Color`](src/core/include/x76c/style/Color.h) 的四个创建入口均返回 `Result<Color>`。按红、绿、蓝、Alpha 的顺序传入分量。省略 Alpha 即完全不透明；即使 Alpha 为零，比较时也会检查 RGB。

```cpp
#include <x76c/style/Color.h>

using namespace x76c::style;
const Result<Color> red = Color::from8Bit({255, 0, 0, 128});
const Result<Color> half = Color::fromNormalized({1.0, 0.0, 0.0, 0.5});
// red.value().alpha() 为 32896，half.value().alpha() 为 32768，两者不相等。
```

`from16Bit()` 直接读取 0～65535 的整数等级。`fromNormalized()` 按实际二进制浮点值就近量化，中点取偶。需要精确分数时使用 `fromRatios()`，例如 `ColorRatio{3, 10}` 对应等级 19660。分子、分母均须在 `quint32` 范围内，分母非零。

动态输入可先用 `ColorInput<T>` 保存缺项或标记 `ColorSpace::DisplayP3` 等尚未适配的空间。失败时比较 `failureReason()->id()` 与 `ColorDiagnostics` 下的 `unsupportedSpace()`、`missingRgb()` 或 `invalidComponent()`；不要读取 `value()`。颜色类型本身不转换色彩空间，也不从其他颜色补齐字段。

## 读取和比较逻辑尺寸

[`Dimension`](src/core/include/x76c/style/Dimension.h) 用逻辑像素表示长度。`fromPixels()` 接受已有的 `double`、至多 64 位的非布尔整数或精确二进制输入。设备缩放与取整由消费者处理，零和负数都是有效长度。

```cpp
#include <x76c/style/Dimension.h>

using namespace x76c::style;
const Result<Dimension> offset = Dimension::fromPixels(-1.5);
const Result<Dimension> exact = Dimension::fromPixels(BinaryInput{3, -1, true});
// -3 × 2^-1 = -1.5，两者的 value() 相等，pixels() 均返回 -1.5。
```

若原值精度高于 `double`，请直接传整数或 `BinaryInput{有效数, 指数, 是否为负}`，不要先转成 `double`。创建时先检查原值范围，再就近舍入到 binary64，中点取偶。失败时用 `failureReason()->id()` 区分[尺寸输入诊断](docs/design/diagnostics.md#尺寸输入诊断)。`==` 精确比较最终尺寸，正负零相等。

## 读取和比较毫秒时长

[`Duration`](src/core/include/x76c/style/Duration.h) 表示有符号的毫秒间隔。`fromMilliseconds()` 与[逻辑尺寸](#读取和比较逻辑尺寸)接受相同的数值输入，遵循相同的范围与舍入规则，但两种设计值不能隐式互换。

```cpp
#include <x76c/style/Duration.h>

using namespace x76c::style;
const Result<Duration> offset = Duration::fromMilliseconds(-12.25);
const Result<Duration> exact = Duration::fromMilliseconds(BinaryInput{49, -2, true});
// 两者的 value() 相等，milliseconds() 均返回 -12.25。
```

零和负数不是控制指令。播放速度和计时器取整由消费者处理，`==` 精确比较最终毫秒值：正负零相等，`150.1` 与 `150.2` 不等。创建失败时用 `failureReason()->id()` 区分[时长输入诊断](docs/design/diagnostics.md#时长输入诊断)。

## 查找内置设计类型

[`TypeRegistry`](src/core/include/x76c/style/TypeRegistry.h) 默认构建独立只读表；复制表即可共享。内置命名空间是 `x76c.style`，局部名称是 `Color`、`Dimension` 或 `Duration`。两个字段都必须非空，[逐字段按原文匹配](docs/architecture/token-system.md#类型标识与重复注册)。

```cpp
#include <x76c/style/TypeRegistry.h>

using namespace x76c::style;
const TypeRegistry table;
const auto id = TypeId::create(QStringLiteral("x76c.style"), QStringLiteral("Duration"));
if (id.hasValue())
{
    const auto type = table.find(id.value());
    if (type.hasValue())
    {
        const auto parsed = type.value().parseNumber(150);
        if (parsed.hasValue())
        {
            const auto interval = parsed.value().asDuration(); // 有值，单位毫秒；asDimension() 为空
        }
    }
}
```

未声明时保留原生数据，不按名称或内容猜类型。显式选择定义后，数值用 `parseNumber()`，颜色按来源用 `parse8Bit()`、`parse16Bit()`、`parseNormalized()` 或 `parseRatios()`。查找失败报告 `TypeDiagnostics::unknownType()`；已知类型拒绝输入时报告 `TypeDiagnostics::invalidInput()` 或对应内置规则的具体诊断，不回退为原生值。`DesignValue` 保留实际定义；`type().sameIdentity()` 可跨表确认身份，`==` 只比较身份一致的值。准备主题时也沿用本次注册表中的定义。见[独立验收](docs/validation/build.md#内置类型注册表的独立验收)。

## 注册自定义设计类型

样式库只需链接 `X76C::StyleCore`，在 `<x76c/style/TypeRegistry.h>` 中使用以下接口。以[材质扩展示例](tests/core/AcrylicMaterial.h)为例：

1.  用 `DesignType::custom<AcrylicInput, AcrylicMaterial>(id, parseAcrylic, equalAcrylic)` 创建定义。解析器校验三个必需字段和非负半径，返回完整材质或失败诊断。判等函数比较全部字段。这些规则只属于扩展。
2.  创建 `TypeRegistryBuilder builder`，向 `builder.registerType()` 传入成功创建的定义。检查注册结果后用 `builder.build()` 取得只读表。复制表即可共享；默认构造的 `TypeRegistry` 仍只有内置类型。
3.  通过 `find(id)` 取得定义 `type`，调用 `type.parseCustom(input)`。对成功的 `DesignValue` 调用 `asCustom<AcrylicMaterial>(type)` 取得副本。独立创建的同名定义不能互读；要共享身份就复制原定义。

同一构建器中，即使再次提交同一定义，`registerType()` 也会拒绝并保留原定义。自定义类型不能占用内置标识。可从 `TypeDiagnostics::duplicateId()` 对应的[诊断参数](docs/design/diagnostics.md#设计类型注册冲突)取得冲突的两个字段，随后继续注册其他类型。要让两份表中的值可互读和比较，请把同一个 `DesignType` 分别交给两个构建器；用相同的名称、C++ 类型和回调重新调用 `custom()` 会创建独立身份。

回调须可安全并发调用，交付的值不能借用临时输入或依赖 GUI 资源。见[线程安全与依赖生命周期](docs/architecture/token-system.md#设计类型的线程安全契约)和[独立验收](docs/validation/build.md#自定义设计类型的独立验收)。

### 检查自定义类型的局部字面输入

`DesignType::custom()` 的签名不变。要独立校验已提供的字段，改用 `DesignType::customWithValidation()`，在合并策略之后传入检查回调。见[材质示例](tests/core/AcrylicMaterial.h)的 `partialAcrylicType()`。检查回调用 `InputValidation::success({})` 表示通过，或用 `InputValidation::failure(reason)` 说明拒绝原因。省略检查回调时，即使提供了合并策略，检查也要求输入能独立解析。

调用 `type.validateCustom(input)`，用 `hasValue()` 判断是否通过。只提供非负半径可以通过示例的局部检查，负半径报告 `NegativeRadius`；两者单独调用 `parseCustom()` 都会报告 `MissingField`。检查不调用合并策略，也不交付设计值。已持有 `TokenDefinition` 时，可用 `type.validateCustomLiteral(definition)` 检查字面值，无需知道其 C++ 类型。见[独立验收](docs/validation/build.md#局部字面输入的独立验收)。

### 解析完整字面值

已持有 `TokenDefinition` 时，由调用方选定 `DesignType`，再调用 `const Result<DesignValue> result = type.parseLiteral(definition);`。无需知道扩展的输入和值类型。成功时用 `result.value().type()` 取得实际定义，失败时查看 `result.failureReason()`。该入口不查注册表、不读取或改写声明，拒绝引用和不匹配的载荷，不回退到原生值。

使用既有第三方类型时，不需要修改其工厂调用。若扩展由旧版头文件构建，请用当前头文件重新编译后再使用完整字面解析；缺少该入口时返回 `TypeDiagnostics::invalidDefinition()`。

内置输入种类同[逐份检查](#按指定层序组合主题)：`Color` 将 `QStringLiteral("#FFFFFF")` 解析为不透明白色，`Dimension` 将整数 `8` 解释为 8 逻辑像素，`Duration` 将整数 `150` 解释为 150 毫秒。自定义类型直接使用完整解析器；只有合法半径的示例材质即使通过局部检查，仍会因缺少必需字段而失败。见[独立验收](docs/validation/build.md#完整字面值解析的独立验收)。

### 组合自定义类型的原始输入

三参数 `custom()` 默认整体替换。要让材质支持部分更新，可在创建定义时用第四个参数传入合并回调：

```cpp
const Result<DesignType> definition = DesignType::custom<AcrylicInput, AcrylicMaterial>(
    acrylicId(), parseAcrylic, equalAcrylic, mergeAcrylic);
```

用 `type.hasMergePolicy()` 查询是否声明了专用策略。调用者确认两个字面值均显式声明了同一定义后，用 `const Result<AcrylicInput> merged = type.mergeCustom(lower, upper);` 组合原始输入。示例中，只提供新半径时，`mergeAcrylic` 保留下层染色和噪声强度；默认替换则只得到半径。合并失败要保留策略诊断，不能改用上层。成功后仍须调用 `type.parseCustom(merged.value())` 校验完整值，默认替换留下的单个半径会在这一步被拒绝。见[策略边界](docs/architecture/token-system.md#专用合并策略)与[独立验收](docs/validation/build.md#自定义类型合并的独立验收)。

## 在内存中创建和读取主题定义与主题层

[`ThemeDefinition`](src/core/include/x76c/style/ThemeDefinition.h) 和它的别名 `ThemeLayer` 都从声明序列独立创建，允许空输入和部分定义。不要先用映射去重：同一份输入的完整标识重复时，`create()` 返回失败，无部分结果。[重复诊断](docs/design/diagnostics.md#主题声明冲突)给出冲突的完整名称。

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

`set()` 新增或整体替换一项，包括引用和显式类型声明，不继承旧字段、不做跨层合并。只比较指定目标中的[原始定义](docs/architecture/theme-model.md#原始定义相等性与补丁结果)。完整类型声明和引用目标都相同时，无需解析就返回 `Unchanged`。换成同色的另一引用、固定为同色字面值、增删声明或将整数 `6` 改为浮点数 `6.0` 都返回 `Changed`。

字面值须原生类型和内容均相同。可直接比较整数、浮点数、`QString`、`QByteArray`、`TokenId`、三个内置设计值及其支持的 `BinaryInput` 和 `ColorInput` 原始字段。文本和字节区分 null 与非 null 空值，浮点数区分正负零。无法确认相等时（如 NaN 或未支持的扩展载荷），保留新定义并返回 `Changed`。

没有类型实现时，也可用 `QJsonObject`、`QJsonArray` 或 `QJsonValue` 保存未知类型的字面值。补丁按字段名、数组顺序及 Qt 实际保留的 JSON 值类型和内容比较，不序列化。若输入在构造时已损失精度（如 Qt 5 中的部分大整数），编辑器无法恢复区别。其他未支持的载荷即使定义了 `operator==` 也不调用它。

`remove()` 只查指定目标，缺项成功且无修改。空指针与空层不同：`apply(nullptr)` 失败，可通过 `failureReason()` 读取[无效目标诊断](docs/design/diagnostics.md#无效补丁目标)。

用 `ThemePatch::batch({paint, ThemePatch::remove(X76C_TOKEN_ID("delay"))})` 合并意图，再调用一次 `apply(&user)`。任一项改变就返回 `Changed`，全部不变（包括 `batch({})`）返回 `Unchanged`。同一完整标识出现两次即整份拒绝，哪怕两次设置相同。

动态输入可用 `set(QString, std::optional<TokenDefinition>)`、`remove(QString)` 或 `setReference(TokenId, QString)`。非法标识、缺失定义和非法引用目标不会被跳过，`apply()` 返回[结构化诊断](docs/design/diagnostics.md#补丁操作错误)，目标保留此前成功的编辑。见[主题补丁验收](docs/validation/build.md#主题补丁的独立验收)。

`apply()` 成功只表示草稿已接受这次编辑。例如，声明为 `Color` 的 `"not-a-color"` 可以写入，但随后调用 `EffectiveThemeDefinition::compose()` 会失败，即使上层提供了合法覆盖。草稿不会回滚，另用一份补丁只修正错误项即可重试。编辑和组合都不会提交主题、写文件或改变外观。见[草稿验收](docs/validation/build.md#主题草稿的独立验收)。

### 用同一补丁预览和正式覆盖

[ThemePatchHost](tests/integration/ThemePatchHost/main.cpp) 先对预览层调用 `fixBlue.apply(&preview)`，再对用户层调用 `fixBlue.apply(&user)`。两次都是 `Changed`。宿主为颜色文本显式声明 `Color`，不靠字符串形状推断类型。只组合基础主题和用户层时，预览不会影响主界面。正式覆盖后，即使 `accent` 改为紫色，`button.background` 仍是固定蓝色。移除用户层的背景定义再组合，得到的是指向 `accent` 的引用，而非历史颜色。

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

见[源码与迁移安装包验收](docs/validation/build.md#主题补丁宿主的源码与迁移安装包验收)，包括在源码树外单独构建宿主的步骤。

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

全部通过后，后层缺项保留原定义，同名项默认由后层整体替换。例如用未声明类型的整数 `8` 覆盖 `Dimension(6)`，得到的仍是未声明类型的整数 `8`。引用只保留直接目标和自身声明，未知类型保留类型标识和原始数据。组合不求值引用。更换层序或取消选择时重新调用即可，原输入和此前的结果不变。见[层序组合](docs/validation/build.md#主题层序组合的独立验收)和[已选输入检查](docs/validation/build.md#已选输入检查的独立验收)。

要按字段合并材质，请将允许局部输入并提供合并策略的类型注册到 `registry`，调用 `EffectiveThemeDefinition::compose(base, {user}, registry)`。只有当前下层和新上层都是字面值，且各自显式声明的类型在本表中身份一致并提供策略时，才调用 `mergeCustom()`。契约不能补足声明。成功产物仍是可继续组合的原始输入；策略失败不回退，保留主因和附加诊断，位置指向本次覆盖的上层，不交付部分定义。见[专用合并验收](docs/validation/build.md#主题层专用合并的独立验收)。

## 独立准备主题

[`ThemePreparation`](src/core/include/x76c/style/ThemePreparation.h) 接受内存定义、按顺序选中的层和类型注册表。它只生成候选产物，不切换主题。可以按需提供 Token 契约，不默认选择设计系统。以下示例假定 `base`、`user` 已创建成功，`registry` 为本次使用的注册表。

```cpp
#include <x76c/style/ThemePreparation.h>

using namespace x76c::style;
const ThemePreparationOptions options{{X76C_TOKEN_ID("accent")}};
const ThemePreparationResult result = ThemePreparation::prepare(base, {user}, registry, options);
if (result.succeeded())
{
    const ThemeSnapshot snapshot = result.snapshot().value();
    const TokenId id = X76C_TOKEN_ID("button.radius");
    const std::optional<int> raw = snapshot.nativeValue<int>(id);
    const std::optional<DesignValue> value = snapshot.designValue(id);
    const std::optional<Dimension> radius = value ? value->asDimension() : std::nullopt;
    // 无值时，contains(id) 可区分已收录但类型不匹配和未收录。
}
```

`prepare()` 和 `prepareDeclarations()` 的最后一个参数可省略。`options.m_requiredTokens` 只要求本次必须取得哪些值，不筛选快照。上例只要求 `accent`，仍可取得独立解析成功的 `button.radius`。调用者显式要求的项缺失时，`ThemeDiagnostics::missingRequiredTokenDetails()` 指出缺项；空主题在无要求时产生空快照，缺少必需项时仅交付空定义。

扁平主题无需分层。快照可独立保留，安全交接后可由多个线程并发枚举和查询。全部访问结束后，最后一份持有可在任意线程释放。只拿到一份 `ThemeSnapshot` 时，用 `snapshot.tokenIds()` 取得全部可用项的完整标识（`std::vector<TokenId>` 副本），再逐项查询。每个标识只出现一次，顺序不保证；引用方和目标分别列出。合法空快照返回空列表，准备失败则没有快照。见[枚举验收](docs/validation/build.md#快照标识枚举的独立验收)。

无需预设类型或提供强类型键，直接调用 `snapshot.actualType(id)`。返回 `std::optional<ThemeSnapshot::ActualType>`，其中 `ActualType` 是 `std::variant<std::type_index, TypeId>`：原生值报告存储类型，设计值报告含命名空间的完整类型标识。标识相同不保证设计类型身份相同。引用沿用目标的实际类型。未提供的可选项和不可用项都返回空，快照不区分缺值原因。见[实际值类型验收](docs/validation/build.md#快照中实际值类型的独立验收)。

已知预期类型时，调用 `snapshot.lookupNative<T>(id)` 或 `snapshot.lookupDesign(id, expected)`（`expected` 是 `DesignType`）。两者分别返回 `ThemeSnapshot::LookupResult<T>` 和 `ThemeSnapshot::LookupResult<DesignValue>`。若原生载荷 `T` 本身是 `ThemeSnapshot::Missing` 或 `ThemeSnapshot::TypeMismatch`，请用 `result.index()` 区分缺值（`0`）、类型不匹配（`1`）和匹配成功（`2`）。其他情况下可用 `std::holds_alternative` 区分：

- `ThemeSnapshot::Missing`：没有可用值，包括未定义和类型不可用。
- `ThemeSnapshot::TypeMismatch`：已有值，但原生存储类型不符或无法确认设计类型身份一致。查询不转换或重新解析。
- `T` 或 `DesignValue`：取得值副本。零尺寸、透明色和空字符串也属于成功值。

编辑草稿或重新准备主题不会改变旧快照。查询成功取得的值可在快照释放后继续使用，修改原生值副本或 `DesignValue::asCustom()` 返回的副本也不会写回快照。扩展作者须保证集合和嵌套数据同样具有值语义，并让类型实现保持可用。若用 `std::get` 借用查询结果中的引用，只能在结果仍有效且未改变时使用，不要从临时结果保留引用。见[快照与取值的独立性验收](docs/validation/build.md#快照与取值的独立性验收)。

跨注册表读取自定义值时，两表须复用同一份 `DesignType` 定义。即使完整标识和表示相同、两份定义都接受当前值，也不能据此确认身份一致。`TypeMismatch` 只表示未满足类型要求，不证明身份不同。切换注册表后，仍可用原定义读取旧快照。

查询不自动回退、补值或记录日志。见[按预期类型读取验收](docs/validation/build.md#快照按预期类型读取的独立验收)。只需区分有无时也可沿用以下接口：

- 对字面值，主题和契约均未指定类型时，`storageType(id)` 和 `nativeValue<T>(id)` 按实际原生类型读取，不把整数推断为尺寸，也不把 `#0000ff` 文本推断为颜色。
- 由主题或契约指定并成功解析为设计值时，用 `designValue(id)` 取得设计值，再用 `asColor()`、`asDimension()`、`asDuration()` 或 `asCustom<T>(type)` 读取。自定义类型须与注册时的定义身份一致。此时 `contains(id)` 为真，原生类型和值查询均为空。

原始声明可能重复时改用 `prepareDeclarations()`，不要先去重。独立组合在合并失败时立即停止，准备操作则继续收集其他 Token 的独立合并错误。逐份检查或合并失败时，`definition()` 和 `snapshot()` 均为空。组合完成后，按 `DesignType::parseLiteral()` 解析已知类型的完整字面值，不改写有效定义。[完整解析失败](docs/design/diagnostics.md#完整设计值解析失败)时可查看有效定义，但没有部分快照。即使该项不是必需项，已知类型的非法值也会导致准备失败。

未注册类型的完整标识和原始字段留在有效定义中，不推断字段是否合法，也不把原始数据放入快照。除保留注册表的 `TypeDiagnostics::unknownType()` 原诊断外，[`ThemeDiagnostics::unavailableTypeDetails()`](docs/design/diagnostics.md#类型不可用与缺少必需项) 还可定位 Token、完整类型和查找失败原因。沿有效定义中的 `referenceTarget()` 可以从引用方追溯到该字面值。

例如 `panel.material → surface.material → window.material` 仅因末项缺少类型实现而不可用。只要求独立颜色时，`m_required` 为假，报告警告；快照排除这三项，仍收录其余全部解析值。契约或调用者要求链中任一项时，末项诊断的 `m_required` 为真，准备失败，无快照。换用注册了材质的 `TypeRegistry` 重新准备原输入，合法数据可恢复整条链，已知非法值则会导致失败。此前持有的快照和诊断不变。

直接和多级引用都跟随本次选层后的目标。例如 `button.radius → spacing.small`，目标声明为 `Dimension` 且值为 `8` 时，两项都能按尺寸读取；若上层把目标替换为未声明的整数 `8`，且两项均无类型要求，则两项都只能按原生整数读取。旧快照不变，`definition()` 仍保留直接引用。引用方的类型要求只检查目标的实际类型，不会把整数重新解析成尺寸。

目标缺失时准备失败，保留有效定义，不交付部分快照。用 `ThemeDiagnostics::missingReferenceTargetDetails(report)` 读取[直接断点](docs/design/diagnostics.md#缺失引用目标)。例如 `button.background` 和 `input.border` 都引用 `action.primary`，后者引用未定义的 `color.brand`。诊断中的 `m_tokenId` 是 `action.primary`，`m_referenceTarget` 是 `color.brand`。从两个起点分别在本次 `definition()` 中用 `find()` 查找定义、用 `referenceTarget()` 沿直接引用追溯，即可还原各自的路径。不同断点可能使用相同诊断标识，不能只按标识去重。

循环引用也会使准备失败，保留有效定义但不交付快照。用 [`ThemeDiagnostics::referenceCycleDetails(report)`](docs/design/diagnostics.md#循环引用) 读取环内直接引用。`m_tokenId` 与 `m_referenceTarget` 相同表示自引用。例如 `button.background → action.primary → color.brand → action.primary`，只有后两项相互引用，按钮背景可从本次有效定义追溯，但不是循环成员。

引用方可通过 `TokenDefinition::reference()` 的第二个参数或 `TokenContract::Item::m_type` 要求完整设计类型。目标是原生整数 `8` 时，要求尺寸的引用会失败；若契约为目标本身指定 `Dimension`，两项都能取得尺寸 `8`，有效定义仍保留原整数和引用。用 [`ThemeDiagnostics::referenceTypeMismatchDetails(report)`](docs/design/diagnostics.md#引用类型不匹配) 读取引用方、直接目标和要求的类型。已确认不满足契约类型要求时为 `Incompatible`；目标没有解析值时不推断类型不匹配。

用 `succeeded()` 判断成败，遍历 `diagnostics()` 查看[能独立确认的全部问题](docs/architecture/theme-model.md#多处诊断与重试隔离)。例如，组合完成后，即使只要求合法的 `accent`，两处缺失目标、另一处循环和 `Warn` 策略下的额外项警告仍可同时定位。组合失败时则不根据部分定义推断最终引用关系。见[独立验收](docs/validation/build.md#主题准备的独立验收)。

### 区分契约与本次要求

样式库用 `TokenContract` 按完整标识声明各项，应用可在准备时追加要求。例如，沿用上面的 `base` 和 `registry`，假定主题只有合法的 `accent`：

```cpp
const Result<TypeId> color = TypeId::create(QStringLiteral("x76c.style"), QStringLiteral("Color"));
const Result<TypeId> length = TypeId::create(QStringLiteral("x76c.style"), QStringLiteral("Dimension"));
const TokenId width = X76C_TOKEN_ID("border.width");
TokenContract contract;
contract.m_items = {{X76C_TOKEN_ID("accent"), {color.value(), true}}, {width, {length.value(), false}}};
ThemePreparationOptions request;
request.m_contract = contract;
request.m_requiredTokens.insert(width);
const ThemePreparationResult checked = ThemePreparation::prepare(base, {}, registry, request);
// checked.compatibility() == ContractCompatibility::Compatible，但 checked.succeeded() 为 false。
```

契约必需项与调用者本次要求取并集。省略可选项不会补默认值，未提出的消费者需求不会自动加入。上例去掉追加要求即可成功；若改由契约要求宽度，缺失时则为 `Incompatible`。未提供契约是 `NotProvided`，显式空契约仍参与判断。组合失败或其他错误阻止完成检查且没有已确认的违规时为 `Undetermined`。若已确认违反契约，即使其他项无法完成检查，仍为 `Incompatible`。

组合完成后，契约可为无声明字面值指定解析类型，不改变有效定义。双方显式类型不同即不兼容，不按契约类型转换。可选项一旦提供也要校验；非法值、契约缺项与类型冲突可用[结构化诊断](docs/design/diagnostics.md#类型不可用与缺少必需项)区分。

`contract.m_extraTokenPolicy` 默认是 `ExtraTokenPolicy::Allow`，允许未声明的项且不警告。改为 `Warn` 会逐项警告，仍保留可用值；`Reject` 则判定不兼容，不生成快照。可选项也是声明，调用者追加要求不是声明。无契约时不区分额外项。

例如设置 `contract.m_maxTokenSegments = 4;` 后，`navigation.sidebar.item.selected.background` 仍是合法的 `TokenId`，但与这份契约不兼容。上限默认不设，适用于有效定义中的所有项，包括额外项和类型暂不可用的项。见[独立验收](docs/validation/build.md#token-契约与本次要求)。

样式库还可以按 Token 或自定义设计分层限制表达方式。例如，要求按钮背景使用引用，让一组基础色只用字面值：

```cpp
contract.m_items[X76C_TOKEN_ID("button.background")].m_permissions.m_allowLiteral = false;
const QString swatches = QStringLiteral("swatches");
contract.m_items[X76C_TOKEN_ID("color.blue.500")].m_layer = swatches;
contract.m_items[X76C_TOKEN_ID("color.brand")].m_layer = swatches;
contract.m_layerPermissions[swatches].m_allowReference = false;
```

两种表达默认都允许。分层名由契约自定，精确匹配，与输入主题层无关。未分层或没有匹配规则时只看本项；同时设限时须两者都允许。只检查组合后每项实际采用的表达，包括引用链中间项。即使最终同色，禁止的表达仍为 `Incompatible`；上层修正表达也不能掩盖下层非法数据。用 `ThemeDiagnostics::literalForbiddenDetails()` 或 `referenceForbiddenDetails()` [读取违规项](docs/design/diagnostics.md#类型不可用与缺少必需项)。

还可以限定直接目标。例如，按钮只允许引用 `action.primary`，且目标必须属于 `roles` 层：

```cpp
const TokenId action = X76C_TOKEN_ID("action.primary");
const QString roles = QStringLiteral("roles");
contract.m_items[action].m_layer = roles;
TokenContract::Permissions &button = contract.m_items[X76C_TOKEN_ID("button.background")].m_permissions;
button.m_allowedTargets = std::set<TokenId>{action};
button.m_allowedTargetLayers = std::set<QString>{roles};
```

两个集合都可用于单项或分层，所有已设置的限制取交集。未设置不限制，显式空集禁止所有直接目标。限定目标层时，契约未声明或未分层的目标不匹配。契约声明不能替代主题定义。`action.primary` 仍可按自己的许可引用基础色，按钮可间接取得该颜色。按钮跳过它直接引用基础色时，用 [`ThemeDiagnostics::referenceTargetForbiddenDetails()`](docs/design/diagnostics.md#类型不可用与缺少必需项) 读取实际引用方和直接目标。

### 在编辑器中修正草稿并重试

[ThemePreparationHost](tests/integration/ThemePreparationHost/main.cpp) 用 `ThemePatch` 修改同一个草稿层，每次调用 `ThemePreparation::prepare()`，分别保留返回的 `ThemePreparationResult`。契约要求 `accent` 和 `button.background` 都是颜色，额外项只警告。

- A：背景指向 `missing.color`。从 `definition()` 和 `missingReferenceTargetDetails()` 定位断点，用 `extraTokenDetails()` 定位额外项 `preview.note`。没有快照，契约检查未完成（`Undetermined`）。
- B：只把背景的引用目标改为 `accent`。两项均为蓝色，契约兼容，快照仍含 `preview.note`，警告仍在。
- C：覆盖 `accent` 为紫色，移除 `preview.note`。两项均为紫色，契约兼容，无诊断。

历史结果由编辑器持有。即使释放输入，仍可读回 A 的原始断点和 B 的蓝色快照。按[源码与迁移安装包运行步骤](docs/validation/build.md#独立主题编辑器宿主)查看每步验证摘要，无需应用对象或 Widgets。

## 检查消费者局部要求

[ConsumerCheck](src/core/include/x76c/style/ConsumerCheck.h) 只需要快照和消费者选定的要求。假定 `color`、`dimension` 是样式作者持有的 `DesignType`，两个消费者可以对同一份快照提出不同要求：

```cpp
#include <x76c/style/ConsumerCheck.h>

const ConsumerRequirement accent{X76C_TOKEN_ID("color.accent"), color};
const ConsumerRequirement text{X76C_TOKEN_ID("color.text"), color};
const ConsumerRequirement width{X76C_TOKEN_ID("border.width"), dimension};
const ConsumerCheck fill = ConsumerCheck::evaluate(snapshot, {accent, text});
const ConsumerCheck outline = ConsumerCheck::evaluate(snapshot, {accent, text, width});
```

若快照只有两项所需颜色，`fill.satisfied()` 为真，`outline.satisfied()` 为假。`outline.diagnostics()` 可同时报告多处[缺值与类型不符](docs/design/diagnostics.md#消费者局部要求)。检查不改变契约、不推断缺值原因，也不替样式决定采用与否。见[独立消费验收](docs/validation/spec-07-runs.md)。

## 直接比较就绪快照

已有两份 `ThemeSnapshot` 时，直接指定起点和终点。候选快照无需提交或重新准备，比较不需要应用对象、Widgets 或主题运行时。

比较只看指定的两个端点，按区分大小写的完整标识匹配，不按声明或枚举位置匹配。中途改色又恢复、仅在中间出现的项都不计入差异。更名（包括 `accent` 改为 `Accent`）记为旧标识移除、新标识新增。反向或重复比较不会改写已取得的变更集。

补丁返回 `PatchChange::Changed` 不代表快照一定有差异。例如，`button.background` 引用蓝色的 `accent` 时，在用户层把背景固定为同样的蓝色，变更集为空。再将 `accent` 改成红色，只有 `accent` 记为 `Modified`。移除背景覆盖后，下层引用恢复，背景从蓝变红，记为 `Modified` 而非 `Removed`。只有某项从有可用值变成没有可用值时才记为 `Removed`。

例如，补齐材质实现后，`window.material`、`surface.material` 和 `panel.material` 从不可用变为可用，三项各记一次 `Added`，反向各记一次 `Removed`。两端都缺少实现时，仅改原始模糊半径不产生差异。仅改必需项或契约也一样，前提是两次准备都成功且可用项、类型和值不变。准备失败没有快照，不能当作空快照比较。

```cpp
#include <x76c/style/ThemeChangeSet.h>

using namespace x76c::style;

bool accentModified(const ThemeSnapshot &before, const ThemeSnapshot &after)
{
    const ThemeChangeSet changes = ThemeChangeSet::compare(before, after);
    return changes.kind(X76C_TOKEN_ID("accent")) == ThemeChangeSet::Kind::Modified;
}
```

用 `isEmpty()` 判空，`entries()` 取得全部 `(TokenId, Kind)` 记录的副本，每个变化标识只出现一次，顺序不保证。`kind(id)` 按完整标识查询，只有终点有值为 `Added`，只有起点有值为 `Removed`。两端都有值但[解析值不同或无法确认相等](docs/architecture/theme-model.md#设计值相等性)时为 `Modified`。例如 `accent` 改色，引用它的 `button.background` 也会单独列为修改。未变化或两端均无值时返回 `std::nullopt`。

同一份快照与自身或其副本比较始终为空。独立准备的快照之间，原生值只有存储类型相同且能确认值相等才算未变化。原生整数 `6` 改为浮点数 `6.0` 或设计值 `Dimension(6)` 都是 `Modified`。无法可靠判等的原生值也记为 `Modified`，不影响其他项的比较。

同一标识从 `Dimension(150)` 改为 `Duration(150)` 只记一条 `Modified`。同类型比较看解析值：颜色按 16 位 RGBA 分量逐一比较，完全透明的红色和蓝色也不同；尺寸和时长按解析后的数值精确比较，正负零相等，`150.1` 与 `150.2` 毫秒即使显示为同一整数也不同。

跨注册表比较自定义材质时，只有两端复用同一份 `DesignType` 定义才调用它的比较器。无法确认身份一致时，即使名称和字段内容相同，也记为 `Modified`，不调用任一方的比较器。应用换用新注册表不会改变旧快照的比较规则。

安全交接后，多个线程可以同时正向或反向比较同一对快照。扩展作者须保证比较器支持[并发只读调用](docs/architecture/token-system.md#设计类型的线程安全契约)。

变更集不持有快照、值、类型实现或历史。需要前后值时请自行保留两端快照。安全交接后，多个线程可同时对同一份变更集判空、枚举和查询。全部访问结束后，可在非创建线程释放最后一份变更集。见[快照比较验收](docs/validation/build.md#快照比较的独立验收)。

### 只凭快照生成对照表

[ThemeSnapshotHost](examples/ThemeSnapshotHost/) 将准备和检查分开。[检查方](examples/ThemeSnapshotHost/Inspector.cpp) 的 `inspector::inspect(before, after)` 只接收两份快照，合并两端的 `tokenIds()`，用 `actualType()` 识别类型，向各自的快照取值，再用变更集标出变化。两端各有四项时，表中可以有五行：两项颜色由蓝变紫，新增宽度 2，移除时长 150 毫秒，圆角 6 不变。未变化的圆角仍在表里，但不在变更集里。

[宿主驱动](examples/ThemeSnapshotHost/main.cpp) 另演示有序覆盖、固定与恢复引用、调整必需项和契约拒绝。按[源码与迁移安装包步骤](docs/validation/build.md#独立主题检查工具)运行，无需应用对象或显示服务。

## 预览调色板换色

只需链接 `X76C::StyleCore`，无需安装 Qt Widgets 开发组件。可直接运行[独立预览宿主](docs/validation/build.md#独立调色板预览宿主)。给定就绪的 `ThemeSnapshot snapshot` 和输入 `QPalette input`，无需提交快照、创建应用对象或指定明暗模式：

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

失败时将 `preview.failureReason()->id()` 与 `PaletteDiagnostics::missingValue()`、`typeMismatch()`、`invalidTarget()` 或 `sourceConflict()` 比较。按[公开参数约定](src/core/include/x76c/style/PaletteMapping.h)读取 `tokenId`、`group`、`role` 定位映射，异源冲突另含 `otherTokenId`。原生值即使是可解析的颜色文本也不满足内置 `Color` 要求。见[调色板预览验收](docs/validation/build.md#调色板预览验收)。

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

成功只交付去重后的映射，`diagnostics()` 提示全局设置可能的影响。失败通过 `failureReason()` 定位[拒绝原因和参数](src/widgets/include/x76c/style/widgets/PalettePreflight.h)。两者均不写外观、不提交主题；通过不代表已执行，不能把预检结果当作以后的授权。见[预检测试](docs/validation/build.md#widgets-换色预检)和[两种接入方式](docs/validation/build.md#独立业务样式宿主)。

## 单次应用调色板

在 GUI 线程调用 `applyPalette()`，无须创建主题上下文。沿用上例的快照和初始条件；`currentConditions()` 由应用提供，针对**原请求及其目标**重新确认有效性、权限、后端能力与隔离要求，不能只返回缓存的预检结论。

```cpp
#include <x76c/style/widgets/PaletteApplication.h>

const widgets::PaletteApplicationResult result = widgets::applyPalette(
    snapshot, {{X76C_TOKEN_ID("accent"), QPalette::Active, QPalette::Highlight}},
    conditions, currentConditions);
```

`m_status` 区分拒绝、空映射、目标已满足和写入后的完成情况。`wrotePalette()` 和 `m_submitted` 记录是否调用设置及传入的整份调色板；`m_targets` 对照目标与实际回读，`m_diagnostics` 提供[结构化诊断](src/widgets/include/x76c/style/widgets/PaletteApplication.h)。仅在复核通过且需要改色时，以最新应用配色生成并设置一次。不会提交主题、安装样式、设置字体或自动恢复；下次请求须重新授权。见[业务宿主](examples/BusinessStyleHost/main.cpp)的 `verifyApplication`。

在没有授权、隔离或证据异常时，写入后全部满足为 `Applied`，全部未满足为 `NotSatisfied`，两者都有为 `PartiallyApplied`。只要有一项无法可靠确认，就返回 `Unconfirmed`，保留其余目标的结论。重试或宿主改色不改写旧结果和诊断。

若业务环境限制回读，可在写前复核返回的 `PaletteConditions` 中设置 `m_readbackLimit`。设置调色板后，适配层对每个具体画刷（包括映射外画刷）传入 `PaletteTarget`；返回 `std::nullopt` 表示可正常回读，否则返回原因标识，例如 `InactiveSelectionPending`。先检查 `PaletteObservation::m_readbackLimit`：有值时该项为 `TargetUnconfirmed`，不能根据 `m_actual` 或 `satisfied()` 推断成败；无限制且未满足才报 `TargetNotSatisfied`。两种诊断都带完整来源标识、组和角色。见[写后复核验收](docs/validation/build.md#widgets-换色预检)。

**连带影响与隔离**：若业务样式必然调整正文，在预检与写前复核的 `m_effects` 中列出具体目标，例如 `{{{QPalette::Active, QPalette::WindowText}, false}}`。未接受返回 `EffectNotAccepted`；明确接受后改为 `true`，`ExpectedEffect` 只表示预期，不授权主动改正文。要求字体或指定的映射外画刷严格不变时，用 `m_preserveFont` 或 `m_preserveBrushes`，宿主须在两个时点分别用 `m_canPreserveFont`、`m_canPreserveBrushes` 确认当前能力；不能保证或与必然影响冲突则拒绝，不先写再恢复。

预检和写入前复核时，用 `m_fontEffect` 声明预见的必然字体变化。`PaletteFontEffect::NotAccepted` 拒绝执行，`Accepted` 只接受连带影响，不允许主动设置字体，也不能与字体隔离要求并存。缺省 `NotExpected` 不是不变保证。

写后查看 `m_impacts` 的前后画刷和来源。`PaletteImpact::m_readbackLimit` 有值时仅记录观测限制 `BrushUnconfirmed`，不推断该画刷是否改变；要求隔离时不能确认成功，否则给出警告。`m_submitted` 和写后记录独立保留纹理像素，与应用画刷比较时应检查像素和变换，不能依赖缓存标识或直接比较整份 `QPalette`。复核返回的 `m_evidence` 可同步提供本次 `PaletteEvidence`：只有样式处理记录能确认最终差异时才填 `m_styleChanges`；仅有事件、预期或色差时保留 `Unknown`。`m_adapterWrites`、`m_adapterWroteFont` 仅用于审计确认的适配层主动操作，不含业务自行设置。每项的 `m_unauthorizedWrite` 与 `m_origin` 分别记录主动越权和终态差异来源。两者可同时有证据，即使终态没有色差也保留越权记录。越权或隔离失败为 `ConstraintViolated`，优先于 `Unconfirmed`，仍可查 `m_targets`。字体无法可靠比较时填 `m_fontReadbackLimit` 原因，结果 `m_fontChanged` 为空；未要求字体隔离时仅警告，要求隔离时无法确认。证据回调抛异常不会抹去目标回读，也不报完整成功。

**按项恢复**：发现额外变化后不自动写回。宿主从 `result.m_impacts` 选出仍适用的项，用新的 `PaletteConditions` 单独授权，在 GUI 线程调用 `widgets::restorePalette(selected, conditions, recheck)`。预检及写前复核均要求授权覆盖全部目标、原影响可确认且当前画刷仍与 `m_after` 相同。即使颜色相同，宿主已改选也须在复核时报告失效。通过后只在最新配色上恢复所选 `m_before`，包括渐变和纹理。

原设置与恢复是两份独立记录。`PaletteRestorationResult::wrotePalette()` 为假时没有尝试；否则 `m_targets` 逐项报告 `Restored`、`NotRestored` 或 `Unconfirmed`，对照原画刷、实际回读和限制原因。整体状态另计隔离与越权。恢复不撤回 Qt 事件，不保证原子回滚，也不恢复旧主题。见[恢复验收](docs/validation/build.md#widgets-换色预检)。

宿主在预检后更换样式或配色，不等于撤销或授予权限。复核仍通过时，以新环境中的实际画刷判断是否需要写入。若上次映射了 `Highlight` 和 `Text`，这次只想改选区，应发起仅映射 `Highlight` 的新请求并重新授权；正文保留当前画刷，不恢复历史颜色。只缩小授权而保留原映射会导致整组拒绝。

写入前由宿主确认原请求仍是当前选择，不比较不同上下文的版本，也不按到达顺序决定。已知失效时，在复核返回的 `PaletteConditions::m_invalidation` 中指定 `PaletteInvalidation` 的 `RequestReplaced`（例如同版本改选映射）、`RequestExpired`、`WriteTargetInvalid` 或 `AuthorizationRevoked`。这些原因优先于 `m_current` 和授权，整组拒绝并报告同名诊断。无法确认时不要沿用旧条件；空回调或回调抛出异常会得到 `RequestNotCurrent`。见业务宿主 `verifyRequestChoice`。

预览不授予写入权限。用户确认时，传入快照和映射并重新授权，不要把旧候选整份写回。比如预览后应用改为白字深灰底，或两次换色之间替换了按钮纹理，只映射 `Active / Highlight` 时会保留最新的正文、背景和按钮画刷。参见业务宿主的 `verifyPreview`。

`Applied` 确认本次写入后应用调色板的目标画刷已满足要求，不保证控件采用该角色。[业务样式宿主](docs/validation/build.md#独立业务样式宿主) 中，`Active / Highlight` 的候选和回读都是紫色纯色，宿主安装的样式仍把列表选区画成绿色。适配层不会为此替换样式或调整其他配色。

多组、多角色直接传入与预览相同的映射列表，初始授权和写前复核都须覆盖全部具体目标，包括已满足项。扩大授权不会增加映射目标。任一项不合法就整组拒绝；只要一项仍需换色，就按完整映射执行并逐项复核。若全部已满足，即使未映射画刷已变化，也会保留现状并返回 `AlreadySatisfied`。参见[双目标对照](docs/validation/build.md#独立业务样式宿主) `verifySelectionPair`。

目标已满足要求画刷为 `Qt::SolidPattern`，且 RGBA 四个分量的 16 位等级逐一相同。即使 Alpha 为零也比较 RGB；同色渐变、纹理、图案或无填充都不能替代纯色。判断本次结果可用 `PaletteObservation::satisfied()`，不必折算成 8 位颜色或从控件显示效果推断。

## 协调主题提交与换色

若同步主题订阅者需要在通知时读到本次换色结果，不要先调用 `context.submit()` 再换色。让目标 `ThemeContext` 与 `QApplication` 同属 GUI 线程，由应用在该线程调用 [`widgets::switchPalette()`](src/widgets/include/x76c/style/widgets/PaletteSwitch.h)。无需管理器，也不改变独立上下文的线程要求。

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

见[业务宿主](examples/BusinessStyleHost/main.cpp)的 `verifySwitch`。如只需返回结果，省略末尾回调即可。

### 只重试换色

例如，上例中 Forest 已提交到版本 6，但活动组和非活动组的选区均未满足。若用户仍要这次换色，**重新授权完整映射，只调用 `applyPalette()`**。保留 `attempt`，另读本次结果，不再调用 `switchPalette()`：

```cpp
// retryConditions 由宿主提供，每次都针对原请求读取当前选择与本次授权。
const widgets::PaletteApplicationResult retry = widgets::applyPalette(
    forest, attempt.m_preflight.value(), retryConditions(), retryConditions);
```

宿主先确认仍选用原来源，再在该上下文内核对 `attempt.m_submission->confirmedRevision()`，并核对映射是否仍是原选择。即使同为版本 6，改选来源或映射也应填 `m_invalidation = widgets::PaletteInvalidation::RequestReplaced`。所依据状态已变用 `RequestExpired`，撤销授权用 `AuthorizationRevoked`；不确定时保持 `m_current = false`。用户明确选回原配色时按新请求检查和授权，不重放旧操作。见[重试验收](docs/validation/build.md#widgets-换色预检)。

## 创建独立主题上下文

在函数内用已就绪的 `ThemeSnapshot snapshot` 和明确的有效外观创建上下文（包含 `<x76c/style/ThemeContext.h>`，下例使用 `x76c::style` 命名空间）：

```cpp
ThemeContext context(ThemeState(snapshot, EffectiveAppearance::Light));
const ThemeState current = context.state();
const quint64 revision = context.revision(); // 本上下文从 0 开始
```

`current.snapshot()` 和 `current.appearance()` 分别返回快照和外观。合法空快照也必须显式提供；`Unspecified` 表示不声明明暗，不会自动检测或补入默认主题。可用同一快照创建多个上下文。调用方持有上下文并在其所属线程访问；状态副本可独立保留，相关设计类型实现须保持可用直至值清理完毕。见[初始状态验收](docs/validation/build.md#主题上下文的初始状态验收)。

## 提交配色和接收变更

在上述上下文所属线程提交另一份已就绪的 `ThemeSnapshot nextSnapshot`：

```cpp
const ThemeSubmissionResult result = context.submit(ThemeState(nextSnapshot, EffectiveAppearance::Light));
```

`result.status()` 区分 `Changed`、`Unchanged` 和 `Failed`。前两者通过 `confirmedRevision()` 给出本次确认的版本（包括 `0`）；失败时没有确认版本，`failure()` 给出原因。快照等值且外观相同时保留原快照和版本。消费者随后应用主题失败须另行报告，不会改写已确认的提交结果、回滚状态或再次发布变化。

准备失败时没有候选快照，不调用 `submit()`，也就没有提交结果。准备、枚举、查询或比较快照都不会改变已生效的状态。若提交时自定义类型的比较器抛出异常，`failure()` 返回 `ThemeSubmissionResult::Failure::InternalError`，原快照、外观和版本一起保留，不发出变更通知。

从开始比较到同步通知全部结束，再次向同一个上下文提交，即使提交的是当前状态，也会得到 `ThemeSubmissionResult::Failure::ReentrantSubmission`，没有确认版本。外层提交继续，内层请求不会自动重试；需要切换时请在外层返回后显式提交。同线程的回调仍可向空闲的其他上下文提交。

每次提交可使用按不同契约、无契约或在另一注册环境中准备的快照。上下文不沿用上次准备的必需项。同一 Token 的自定义类型即使完整类型标识相同，只要类型身份不同就记为 `Modified`，不调用双方比较器，也不转换为旧类型。

要清空所有项，请显式提交合法空快照，原有项全部记为 `Removed`。缺少快照无法构造候选状态，不能用来清空。再次提交等值空快照且外观不变时，不增版、不通知。

仅切换明暗时，可提交 `ThemeState(context.state().snapshot(), EffectiveAppearance::Dark)`。若同时传入另一份等值快照，外观变化也会让整份候选状态生效，Token 变更集为空。配色与外观同时改变也只增版、通知一次。`Unspecified` 不沿用原外观；背景色和普通 Token `system.appearance` 都不决定有效外观。

观察者可连接 `ThemeContext::sig_stateChanged`。仅真实变化在生效后发出一次 `ThemeStateChangePtr`，可直接或排队接收，无初始同步。用 `previousRevision()`、`currentRevision()` 核对版本，`state()`、`changes()` 和 `appearanceChanged()` 分别给出该次完整新状态、Token 变更集和外观变化标志。跨线程接收时只读通知，不回查上下文。见[提交与信号验收](docs/validation/build.md#主题提交与信号验收)。

若需要从一致的起点持续接收变化，在上下文所属线程调用 `subscribe()`。例如，`preview` 是一个 `QObject` 派生对象，`showState` 接收完整状态和版本，`applyChange` 接收不可变通知：

```cpp
ThemeSubscription subscription = context.subscribe(
    preview,
    [&preview](ThemeState state, quint64 revision) { preview.showState(state, revision); },
    [&preview](ThemeStateChangePtr change) { preview.applyChange(change); });
```

每份订阅先独立取得建立时的状态和版本，不增版、不广播，然后逐次接收真实变化。回调在 `preview` 所属线程执行，可能在 `subscribe()` 返回前进入，也可能排队；两者均须提供且不得抛出异常。接收方可按值保留数据。跨线程时由调用方保证建立期间双方存活、接收线程能处理事件。

订阅起点以已生效的版本为准。例如内部已提交到 `11`，无论在发布前还是在其他订阅处理 `10 → 11` 的同步回调中接入，新订阅都从 `11` 开始，首次变化是 `11 → 12`。不同订阅间没有固定的回调顺序。

如果在 `10` 发起请求、到 `11` 才执行 `subscribe()`，初始状态就是 `11`。若在 `10` 已建立订阅，接收线程到 `13` 才处理队列，即使首尾状态相同，也会依次进入初始 `10` 和三次变更的回调。保留的 `10 → 11` 通知仍描述 `11`，不是 `13`。顺序仅指同一份有效订阅进入回调的顺序，不约束回调启动的异步任务何时完成。

取消订阅、销毁句柄或上下文后，按值保留的初始状态及版本、完整通知和提交结果仍可按交付时的内容读取。完整通知持有新状态，须确保设计类型实现在相关值使用和清理期间可用。若只需 Token 差异，可单独保存 `change->changes()` 的返回值；它不延长快照、设计值或类型实现的生命周期。以上保证不延长只读借用的有效期。

接收通知不等于采用状态。例如，新快照移除了 `button.radius`，仍需要圆角的消费者可以保留先前的状态，另一方可以采用新状态。两者都收到这次变化，消费者的决定不影响已生效的上下文和提交结果。

句柄不拥有上下文或接收者，即使两者均已销毁，仍可安全取消或销毁句柄。上下文销毁时不会构造最终空状态、增版、发布主题变化或订阅终止事件，也不会替接收者选择回退主题。Qt 自身的 `QObject::destroyed` 通知不受影响。

保留可移动、不可复制的句柄。调用 `subscription.cancel()`、销毁句柄或任一端销毁后，这份订阅不再启动新回调。取消订阅或销毁句柄均可在任意线程执行，无须等待上下文所属线程处理清理任务。重复取消没有额外影响。即使初始同步或变更通知已入队，尚未开始的回调也会被拦截，其他订阅不受影响。同一接收者取消后改接另一个上下文或重新订阅原上下文，都从新订阅的初始状态开始，旧队列不会恢复交付。不同上下文的版本不能比较先后。回调可以取消自身；取消不打断也不等待已进入的回调，这些回调使用的资源仍须保持有效。直接连接的交接与断开仍遵循 Qt 语义。见[辅助订阅验收](docs/validation/build.md#主题辅助订阅验收)。

[ThemeRuntimeHost](tests/integration/ThemeRuntimeHost/) 演示应用如何自行调度：主线程准备蓝、绿两份快照，工作线程独立切换主界面与预览上下文。预览切回蓝色时已到版本 `2`，主界面仍为绿色、版本 `1`。主线程通过排队连接读取预览通知。

同一宿主还演示如何在预览切换期间取消慢速订阅。接收线程正在处理 `11 → 12` 时，预览已提交到 `13`。取消返回后，已进入的回调继续完成，不再启动 `12 → 13` 的回调。消费者须保持回调依赖有效，并自行管理已启动的异步任务。快端仍收到全部变化，慢端独立保留的 `10 → 11` 通知仍为绿色 `Light`。示例只用 `QCoreApplication`，不需要 Widgets 或主题管理器。见[源码与迁移包运行步骤](docs/validation/build.md#独立主题运行时宿主)。

已有 Widgets 应用可以自行安装业务样式、字体和配色。[BusinessStyleHost](docs/validation/build.md#独立业务样式宿主) 在未请求换色的分支只用核心准备、比较和提交快照。用户层把 `accent` 从蓝色改为紫色后，两份订阅各收到一次变更，应用选区仍为蓝色。提交不要求换色授权，也不产生后端结果。

## 提交一条诊断的参数

扩展可用同一核心目标提交一批参数，无需先创建 Token 标识或诊断。下例中的半径由材质扩展解释，通用工具只需知道参数的实际类型。

```cpp
#include <x76c/style/DiagnosticArguments.h>

const auto result = x76c::style::DiagnosticArguments::create({
    {QStringLiteral("material"), QStringLiteral("Acrylic")},
    {QStringLiteral("radius"), -0.5}
});
```

成功时从 `result.valueOrNull()` 借用集合，用范围 `for` 枚举，或先 `find(QStringLiteral("radius"))` 再 `getIf<double>()`。前者返回空指针表示缺少名称，后者返回空指针表示类型不符。失败时从 `result.errorOrNull()` 读取 `code()` 和从零开始的 `inputIndex()`，修正后重新提交。保留具名结果供借用，赋值、移动或销毁后不再使用旧借用。见[支持的类型和批量入口](docs/design/diagnostic-arguments.md)及[扩展验收](docs/validation/build.md#诊断参数验收)。

用 `<x76c/style/Diagnostic.h>` 将上例的参数与说明一起交付。诊断副本不依赖输入或报告环境：

```cpp
using namespace x76c::style;
const auto id = DiagnosticId::create(QStringLiteral("thirdparty.material"), QStringLiteral("InvalidRadius"));
std::optional<Diagnostic> report;
if (id && result.hasValue())
{
    report = Diagnostic::create(*id, DiagnosticSeverity::Error,
                                QStringLiteral("Radius must be nonnegative."), *result.valueOrNull());
}
```

若 `report` 有值，消费方用 `report->id()` 比较完整标识，从 `report->arguments()` 严格读取参数，不解析 `report->message()`。见[诊断验收](docs/validation/build.md#独立诊断验收)。

## 为什么需要它

应用只想改选区颜色时，不应该被换掉自己的 `QStyle`。StyleCore 不指定 Fusion，不要求共同基类，也不会因为加载了主题就接管 `QApplication`。样式库可以约定一套 Token 来共享同一份主题，也可以各用自己的契约。

## 从使用场景开始

| 如果你想…… | 首期已验证的行为 | 继续阅读 |
| --- | --- | --- |
| 在编辑器里检查一份主题 | 用内存定义生成、查询和比较快照，不需要运行时或 Widgets | [路径 A](docs/roadmap/first-milestone.md#a--独立处理主题数据) · [主题准备](docs/architecture/theme-model.md#从主题定义到主题快照) |
| 给已有应用换色 | 保留原样式和字体，按单次授权修改指定应用画刷；分类调色板可能受 Qt 传播影响 | [路径 B](docs/roadmap/first-milestone.md#b--保留应用自己的样式) · [迁移 EyTheme](docs/architecture/extension-boundaries.md#eytheme-兼容责任与写入移交) |
| 让两个样式共用主题 | `QCommonStyle` 与 `QProxyStyle` 共用示例契约和上下文，独立绘制、采用状态并跨版本恢复 | [路径 C](docs/roadmap/first-milestone.md#c--两个独立样式共享主题) · [共享契约](docs/architecture/token-system.md) |

首期使用 C++17，同一份源码分别面向 Qt 5.15 和 Qt 6.5 起的 Qt 6 系列。主题核心只依赖 Qt Core 和 Qt Gui，Widgets 集成可选。[首期交付与验收](docs/roadmap/first-milestone.md)说明哪些能力必须提供、哪些暂缓。

## 项目文档

-   首次了解项目：[定位与架构基线](docs/X76C-StyleCore.md) · [能力与依赖方向](docs/architecture/overview.md) · [领域术语](GLOSSARY.md)
-   复核设计取舍：[架构复盘清单](docs/architecture-review.md) · [ADR 分类索引](docs/adr/README.md)
-   复跑验收：[规格与测试](docs/validation/first-regression.md) · [安装包组合回归](tests/integration/FirstJoint/) · [Linux Qt 6.5 维护清单](tools/qt65-linux/)
-   准备开发：[构建与平台](docs/engineering/build-and-platforms.md) · [代码风格](docs/coding-style.md) · [工程与发布待办](docs/roadmap/open-questions.md) · [规格与工单](docs/agents/issue-tracker.md)

## 许可证

除另有声明外，本仓库的代码、示例和文档采用 [MIT 许可证](LICENSE)。第三方材料保留各自的版权与许可，见[第三方声明](THIRD_PARTY_NOTICES.md)。

X76C · Identity in Code.
