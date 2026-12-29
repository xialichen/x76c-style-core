# 诊断标识、说明与参数契约

[架构基线](../X76C-StyleCore.md) · [诊断职责](../architecture/extension-boundaries.md#操作结果与诊断责任) · [参数集合](diagnostic-arguments.md) · [配套验收](../validation/api.md) · [原型记录](../validation/experiments.md)

## 诊断的值语义与生命周期

核心库的 `x76c::style::Diagnostic` 创建时必须同时具备诊断标识、严重程度和英文开发者说明。它不提供默认构造或逐字段的 setter，允许复制和整体替换。不能通过改写副本影响已交付的诊断，也不能靠尚未填完的诊断满足失败工厂对主要原因的要求（[ADR 0127](../adr/0127-self-contained-diagnostic-values.md)）。

诊断自身须保有读取所需的全部数据，包括已提供的参数、涉及对象的标识和来源位置。不得依赖调用方继续保留输入缓冲区、文件、解析器或管理器；可以共享具有独立生命周期的不可变数据，不要求复制整份输入。`Result<T>::failureReason()` 返回的指针仍是借用：若要在结果销毁后使用该诊断，应在借用有效时复制诊断值。

## 创建与只读访问

[工单 #13](https://github.com/xialichen/x76c-style-core/issues/13) 的公共入口见 [`<x76c/style/Diagnostic.h>`](../../src/core/include/x76c/style/Diagnostic.h)。仅链接 `X76C::StyleCore` 即可使用。两个 `create()` 均一次提交，结构不合法返回 `std::nullopt`，不递归创建失败诊断，也不把分配异常当成输入错误。

-   `DiagnosticId::create(domain, code)` 返回 `std::optional<DiagnosticId>`。两个 `QString` 各自非空，不含空白（`QChar::isSpace()`）或控制字符（`QChar::Other_Control`，包括内嵌零）。允许非 ASCII，不裁剪、不规范化、不拆分或推断。`domain()`、`code()` 按值取回原文；用 `==`、`!=` 比较完整标识。
-   `Diagnostic::create(id, severity, message, arguments, context)` 返回 `std::optional<Diagnostic>`。前三项必填，分别是完整标识、下述三级严重程度之一和非空白英文说明。后两项默认是空的 `DiagnosticArguments` 和 `DiagnosticContext`。通用入口不检查语种或领域参数契约。
-   `severity()` 按值返回。`id()`、`message()`、`arguments()`、`context()` 从左值只读借用，借用不跨赋值、移动或销毁。标识和诊断均无默认构造，复制和移动保留源内容。诊断副本可共享不可变数据，整体替换不抛出，不影响其他副本。

`DiagnosticContext` 的三个 `QString` 字段彼此独立，`isNull()` 表示未提供。`m_subject` 是涉及对象的标识，如 `panel.surface`；`m_location` 是供人定位的来源文本，如 `theme.json:3:7` 或 `memory:offset=12`；`m_additional` 是可变的排查信息，如 `depth=2`。不要求有文件或保存整份输入。需要程序稳定读取的坐标应作为领域参数公布，不解析位置文本。创建返回后，扩展即可改写或释放原始缓冲区，包括 `QString::fromRawData()` 引用的存储。

例如，[测试材质扩展](../../tests/core/DiagnosticTest.cpp) 为 `thirdparty.material` 域的 `InvalidRadius` 约定两个必需参数：`material`（非空 `QString`，材质名称）和 `radius`（`double`，本次提供的半径）。展示层核对完整标识，按名称查找并严格读取参数，再选择中英文模板。该约定不成为核心的材质规则。

## 诊断标识与扩展边界

核心库提供独立的 `x76c::style::DiagnosticId` 值类型，按“诊断域 + 域内诊断码”判等。调用者直接比较完整标识，无须自行拼接字符串，不单独匹配域内码，也不解析说明文字。`DiagnosticId` 标识问题种类，不能用 `TokenId` 代替（[ADR 0128](../adr/0128-diagnostic-id-value.md)）。严重程度描述本次报告的轻重，说明文本供人阅读，二者都不参与标识比较。操作是否成功仍由操作结果表达（[ADR 0096](../adr/0096-domain-scoped-diagnostic-identifiers.md)）。

诊断域和域内诊断码都是稳定文本。两个字段分别区分大小写、精确比较，只有两者都相等时标识才相等。拼接后的字符串、枚举的整数值或声明顺序都不定义问题身份（[ADR 0130](../adr/0130-textual-diagnostic-ids.md)）。

`X76C::StyleCore` 维护自身的 Token、主题等诊断域，为内置诊断提供具名、类型安全的标识访问入口。调用者不必手写域名和码名。`X76C::StyleWidgets` 和第三方扩展可以独立定义自己的域内码并创建 `DiagnosticId`，无须由核心库维护全局枚举。

| 诊断域示例 | 域内诊断码示例 | 对应问题 |
| --- | --- | --- |
| `x76c.style.token` | `InvalidValue` | Token 的值不符合设计类型要求 |
| `thirdparty.material` | `InvalidValue` | 材质参数不符合扩展库的约束 |
| `x76c.style.token` | `CircularReference` | Token 引用成环 |

前两项同码不同域，第一项与第三项同域不同码，三者均为不同标识。这里的码名只用于举例，不是[已公布的 TokenId 解析诊断码](token-id.md#tokenid-动态解析的诊断分类)，也不规定其他域的命名规则。

## 内置诊断标识的具名函数

内置诊断按域组织在命名空间中，具名函数按值返回完整的 `DiagnosticId`。不公开需要调用者借用的全局对象，也不要求先取得整数或枚举再转换为标识（[ADR 0134](../adr/0134-named-diagnostic-id-functions.md)）。

```cpp
namespace x76c::style::TokenDiagnostics {

[[nodiscard]] DiagnosticId emptyIdentifier();
[[nodiscard]] DiagnosticId emptySegment();
[[nodiscard]] DiagnosticId invalidCharacter();
[[nodiscard]] DiagnosticId unrepresentableIdentifier();

}
```

四个函数按顺序分别返回 `x76c.style.token` 域的 `EmptyIdentifier`、`EmptySegment`、`InvalidCharacter` 和 `UnrepresentableIdentifier`。取得的是问题种类，不是某次解析产生的 `Diagnostic`；严重程度和[诊断参数](token-id.md#tokenid-解析诊断的公开参数)取自该次报告。

## 诊断严重程度与日志

首期使用独立的强类型枚举 `x76c::style::DiagnosticSeverity`，只接受下表三级，不复用 `QtMsgType`，也不把枚举整数值作为持久化协议。整体成败由相应操作的契约决定，不由诊断集合中的最高等级决定（[ADR 0097](../adr/0097-diagnostic-severity-and-logging.md)）。

| 严重程度 | 含义 | 示例 |
| --- | --- | --- |
| `Info`（提示） | 值得调用者了解的正常情况 | 未启用可选能力，采用明确约定的替代方案 |
| `Warning`（警告） | 存在需要关注的问题，但相关处理仍可继续 | `Warn` 策略保留额外 Token 并报告警告 |
| `Error`（错误） | 某项要求无法满足或某个处理步骤失败 | 某个样式来源的元数据无效，其他来源的描述仍可用 |

例如，循环引用会阻止生成有效快照，而单个来源的发现错误不应使其他来源的描述失效。两者都可报告 `Error`，调用者应分别读取解析结果和样式发现结果。`Error` 也不要求终止宿主进程。

日志记录运行过程，诊断供调用者分析和处理。解析耗时可以只写调试日志；主题编辑器可以将实时校验诊断显示在问题列表中而不逐条写日志。调用者可按需将诊断映射到日志，调整日志级别或关闭日志输出不改变返回的诊断和操作结果。

## 诊断内容与本地化

产生诊断的模块负责提供无需翻译资源即可阅读的英文开发者说明。通用模型要求说明为非空且不全为空白的 `QString`，保留原文，包括首尾空白、换行和非 ASCII 资源名，不做自然语言识别。应用或可选适配层使用诊断标识选择本地化消息模板，按需填入结构化参数。核心库不负责决定最终展示文案，首期不要求全局消息目录或翻译框架（[ADR 0098](../adr/0098-diagnostic-messages-and-localization.md)）。

| 逻辑信息 | 要求 | 用途 |
| --- | --- | --- |
| 诊断标识 | 必需 | 以诊断域和域内码识别问题种类 |
| 诊断严重程度 | 必需 | 表达本次具体情况的轻重 |
| 开发者说明 | 必需 | 提供可独立阅读的英文说明，不是待替换参数的模板 |
| 诊断参数 | 可选 | 通用模型允许无参数；具体诊断标识可规定必需和可选参数 |
| 涉及的对象 | 可选 | 标明问题涉及的 Token、样式来源等领域对象 |
| 来源位置 | 可选 | 在可定位时指明原始输入资源、行列或其他位置 |

例如，内存主题中的 `button.background` 引用了不存在的 `color.primary`。解析器可以报告 `x76c.style.token` 域的 `MissingReference`，严重程度为 `Error`，涉及的对象是 `button.background`。没有对应文件时可省略来源位置。

-   开发者说明：`Token 'button.background' references missing token 'color.primary'.`
-   诊断参数：`sourceToken = button.background`、`targetToken = color.primary`。
-   主题编辑器可将 `sourceToken` 映射为控件名称，显示“按钮背景色引用的颜色「color.primary」不存在。”

编辑器切换语言时可以复用同一条诊断，无须重新解析主题。示例中的字段名和参数名不规定公开 API 或参数容器。

## 诊断参数的兼容性

诊断域的维护者按完整诊断标识公布诊断参数契约。在兼容版本之间，调用者可以依赖已公开的诊断域、域内码，以及各参数的名称、类型、含义和必需性。每次产生该诊断都要提供必需参数；可选参数可以缺省，提供时仍须符合约定（[ADR 0099](../adr/0099-public-diagnostic-argument-contracts.md)）。

[通用模型](../architecture/extension-boundaries.md#操作结果与诊断责任)只检查标识、严重程度、说明和参数集合各自的有效性，不判断特定标识需要哪些参数。例如，空参数集合本身有效，但不能满足 `EmptySegment` 的契约。Token 诊断的产生方必须提供 `inputUnit` 和 `offset`，强类型读取方也要核对完整标识和参数契约，不能仅凭同名诊断码认定数据可信。第三方对自己的诊断负同样的责任。

以上面的 `MissingReference` 为例，假设将 `sourceToken` 和 `targetToken` 声明为必需字符串，分别表示引用方和缺失目标。即使诊断码未变，把 `sourceToken` 改名为 `tokenName`、省略 `targetToken` 或对调两个字符串的含义，都会破坏已有契约。

解析深度、内部类型名称等辅助诊断上下文可以增删或调整。稳定的程序判断和消息模板不能依赖这些信息，也不能依赖英文说明的具体措辞。首期通过公开文档和自动化测试维护诊断参数契约，不要求独立的诊断 Schema、注册中心或特定的底层容器。

## 颜色输入诊断

[`Color`](../../src/core/include/x76c/style/Color.h) 的创建入口按下列顺序校验。失败时 `Result<Color>` 无值，携带一条 `Error`，域为 `x76c.style.color`，无公开参数。用 `ColorDiagnostics` 的具名函数取得完整标识。

| 入口 | 域内码 | 条件 |
| --- | --- | --- |
| `unsupportedSpace()` | `UnsupportedSpace` | 输入空间不是 sRGB，须由调用者先行适配。 |
| `missingRgb()` | `MissingRgb` | 红、绿、蓝至少缺一项，包括只提供 Alpha。 |
| `invalidComponent()` | `InvalidComponent` | 分量越界、非有限或分数不合法。归一化范围在量化前检查。 |

## 尺寸输入诊断

[`Dimension::fromPixels()`](../../src/core/include/x76c/style/Dimension.h) 失败时 `Result<Dimension>` 无值，携带一条 `Error`，域为 `x76c.style.dimension`，无公开参数。用 `DimensionDiagnostics` 的具名函数取得完整标识。

| 入口 | 域内码 | 条件 |
| --- | --- | --- |
| `nonFinite()` | `NonFinite` | 输入为 NaN 或正负无穷大。 |
| `outOfRange()` | `OutOfRange` | 原值的绝对值超过 binary64 最大有限值，即使舍入后可能回到边界。 |
| `roundsToZero()` | `RoundsToZero` | 非零输入就近舍入、中点取偶后将变成零。显式零不触发此诊断。 |

## 时长输入诊断

[`Duration::fromMilliseconds()`](../../src/core/include/x76c/style/Duration.h) 失败时 `Result<Duration>` 无值，携带一条 `Error`，无公开参数。`DurationDiagnostics` 中的 `nonFinite()`、`outOfRange()` 和 `roundsToZero()` 与[尺寸输入诊断](#尺寸输入诊断)的域内码和触发条件相同，但完整标识使用独立域 `x76c.style.duration`。

## 设计类型注册冲突

[`TypeRegistryBuilder::registerType()`](../../src/core/include/x76c/style/TypeRegistry.h) 拒绝重复注册时，失败原因为 `TypeDiagnostics::duplicateId()`（域 `x76c.style.type`，码 `DuplicateId`，严重程度 `Error`）。无论原定义是内置还是自定义，均提供两个必需的非空 `QString` 参数：`namespace` 是命名空间，`localName` 是局部名称。两者保留原文，不拼接或按点号拆分。

## 主题声明冲突

[`ThemeDefinition::create()` 和 `ThemeLayer::create()`](../../src/core/include/x76c/style/ThemeDefinition.h) 拒绝同一份输入内的重复声明时，失败原因为 `ThemeDiagnostics::duplicateToken()`（域 `x76c.style.theme`，码 `DuplicateToken`，严重程度 `Error`）。必需参数 `tokenId`（`QString`）是冲突的完整标识，如 `button.background`，不依赖文件名或行号。

## 完整设计值解析失败

组合完成后，准备操作保留 `DesignType::parseLiteral()` 的全部原诊断。完整解析失败时，为显式失败主因（不论严重程度）及其他每条 `Error` 分别补充 `ThemeDiagnostics::invalidDesignValue()`（域 `x76c.style.theme`，码 `InvalidDesignValue`，严重程度 `Error`），不将合并后的问题归于某一输入层。`ThemeDiagnostics::invalidDesignValueDetails()` 校验标识和参数，返回位置、主因标记及还原名称的原始参数；不匹配时返回空。定位诊断的参数契约：

- 必需 `tokenId`、`namespace`、`localName`（`QString`）：有效定义中的完整 Token 标识、设计类型命名空间及局部名称。
- 必需 `causeDomain`、`causeCode`（`QString`）：原诊断的域及码；必需 `primary`（`bool`）：是否为显式失败主因。
- 原诊断的每个参数均以 `cause.` 加原名提供，值和类型不变，含义及必需性随原诊断契约。

## 类型不可用与缺少必需项

组合完成后，`x76c.style.theme` 域区分以下原因。各自对应的同名 `Details` 读取函数校验完整诊断标识和必需参数，不符时返回空。

- `ThemeDiagnostics::unavailableType()`（`UnavailableType`）：保留注册表的原诊断，另用此诊断定位缺少实现的字面值。必需 `tokenId`、`namespace`、`localName`（`QString`）为完整 Token 标识、类型命名空间及局部名称；必需 `causeDomain`、`causeCode`（`QString`）为 `TypeDiagnostics::unknownType()` 的域和码。必需 `required`（`bool`）表示该字面值是否为本次必需项或被本次必需项直接、间接依赖，为真时定位诊断为 `Error`，否则为 `Warning`。从各引用方沿本次有效定义中的 `referenceTarget()` 追溯到 `tokenId`，不依赖诊断顺序。原查找失败的严重程度不决定准备成败。
- `ThemeDiagnostics::missingRequiredToken()`（`MissingRequiredToken`，`Error`）：必需 `tokenId`（`QString`）为调用者本次显式要求但有效定义中不存在的完整 Token 标识。不用于已定义但无法解析的项。
- `ThemeDiagnostics::missingContractToken()`（`MissingContractToken`，`Error`）：必需 `tokenId`（`QString`）为有效定义中缺少的契约必需项。两处均要求时可分别定位，不把调用者的要求写入契约。
- `ThemeDiagnostics::extraToken()`（`ExtraToken`）：必需 `tokenId`（`QString`）为有效定义中契约未声明的完整 Token 标识。`Warn` 时为 `Warning`，`Reject` 时为 `Error`，`Allow` 或无契约时不产生。`extraTokenDetails()` 返回该 `TokenId`。
- `ThemeDiagnostics::literalForbidden()`（`LiteralForbidden`，`Error`）：必需 `tokenId`（`QString`）为使用了契约禁止的字面值的完整 Token 标识。`literalForbiddenDetails()` 返回该 `TokenId`，不表示值本身非法。
- `ThemeDiagnostics::referenceForbidden()`（`ReferenceForbidden`，`Error`）：必需 `tokenId`（`QString`）为使用了契约禁止的引用的完整 Token 标识。`referenceForbiddenDetails()` 返回引用方的 `TokenId`，而非目标。
- `ThemeDiagnostics::referenceTargetForbidden()`（`ReferenceTargetForbidden`，`Error`）：有效定义中的直接关系违反契约的目标标识或目标分层许可。必需参数 `tokenId`、`referenceTarget`（均为 `QString`）分别为直接引用方和实际直接目标的完整标识。`referenceTargetForbiddenDetails()` 按值返回对应的两个 `TokenId`；域或码不符、任一参数缺失、类型或标识语法错误时返回空。自引用时两者可相同。该诊断不表示目标缺失，也不追究间接依赖。
- `ThemeDiagnostics::tokenSegmentLimitExceeded()`（`TokenSegmentLimitExceeded`，`Error`）：必需 `tokenId`（`QString`）为超限的完整 Token 标识，必需 `maxSegments`（`quint64`）为契约允许的分段数上限（含）。`tokenSegmentLimitExceededDetails()` 仅在标识合法且分段数确实超限时返回标识和上限。
- `ThemeDiagnostics::contractTypeConflict()`（`ContractTypeConflict`，`Error`）：五个必需参数均为 `QString`。`tokenId` 为完整 Token 标识；`declaredNamespace`、`declaredLocalName` 为有效定义显式声明的类型命名空间和局部名称；`expectedNamespace`、`expectedLocalName` 为契约要求的类型命名空间和局部名称。`contractTypeConflictDetails()` 返回两份不同的 `TypeId` 及对应的 `TokenId`，不把同一类型读成冲突。

## 缺失引用目标

`ThemeDiagnostics::missingReferenceTarget()`（域 `x76c.style.theme`，码 `MissingReferenceTarget`，严重程度 `Error`）表示组合完成后，直接引用目标在有效定义中不存在。两个必需参数均为 `QString`：`tokenId` 为直接引用方的完整 Token 标识，`referenceTarget` 为缺失目标的完整 Token 标识。已定义但无法解析的项不算缺失。

`ThemeDiagnostics::missingReferenceTargetDetails()` 按值返回这两个 `TokenId`。域或码不符、参数缺失、类型或标识语法错误、两个标识相同时均返回空。共享断点的上游路径由本次有效定义中的直接引用关系区分，不要求逐条路径重复报告。

## 循环引用

`ThemeDiagnostics::referenceCycle()`（域 `x76c.style.theme`，码 `ReferenceCycle`，严重程度 `Error`）标出有效定义中循环的每条直接引用。两个必需参数均为 `QString`：`tokenId` 是循环成员的完整 Token 标识，`referenceTarget` 是它在环内直接引用的完整 Token 标识。两者相同表示自引用。

`ThemeDiagnostics::referenceCycleDetails()` 按值返回这两个 `TokenId`。域或码不符、任一必需参数缺失、类型或标识语法错误时返回空。按直接目标连接各边即可区分不同的环，不依赖诊断顺序或起点。环外引用方不标为成员，可沿同次有效定义追溯到环。

## 引用类型不匹配

`ThemeDiagnostics::referenceTypeMismatch()`（域 `x76c.style.theme`，码 `ReferenceTypeMismatch`，严重程度 `Error`）表示直接目标已解析，但仅有原生值或设计类型不同。四个必需参数均为 `QString`：`tokenId`、`referenceTarget` 分别是引用方与直接目标的完整 Token 标识，`expectedNamespace`、`expectedLocalName` 是引用方要求的设计类型的命名空间与本地名。

`ThemeDiagnostics::referenceTypeMismatchDetails()` 按值返回两个 `TokenId` 和要求的 `TypeId`。域或码不符、参数缺失、类型不符、标识无效或两个 Token 标识相同时返回空。目标未解析时不能据原始数据报告类型不匹配。契约对引用方有类型要求且已确认违规时，兼容性为 `Incompatible`。主题声明与契约提供的类型要求都用 `ReferenceTypeMismatch` 定位；引用本身受支持，不因类型不匹配报告 `UnsupportedExpression`。

## 准备阶段不支持的表达式

仅为读取早期结果保留，当前准备操作不再产生此诊断。目标不可用时，沿有效定义追溯具体原因，不据此推断引用类型错误。

`ThemeDiagnostics::unsupportedExpression()`（域 `x76c.style.theme`，码 `UnsupportedExpression`，严重程度 `Error`）表示组合已完成，但当时的准备能力不支持该项的表达方式，不表示引用目标缺失或类型非法。必需参数 `tokenId`（`QString`）为有效定义中该项的完整标识。`ThemeDiagnostics::unsupportedExpressionDetails()` 核对诊断标识并解析参数，不符时返回空。

## 无效补丁目标

[`ThemePatch::apply(nullptr)`](../../src/core/include/x76c/style/ThemeDefinition.h) 的失败原因为 `ThemeDiagnostics::invalidPatchTarget()`（域 `x76c.style.theme`，码 `InvalidPatchTarget`，严重程度 `Error`）。问题在于未提供编辑目标，不是 Token 标识有误，无公开参数。

## 补丁操作错误

`ThemePatch::apply()` 对合法目标报告整份补丁的错误。下列诊断均属 `x76c.style.theme` 域，严重程度为 `Error`，必需参数 `tokenId`（`QString`）为操作标识原文。非法标识或引用目标另保留 `TokenId::parse()` 的诊断。

| `ThemeDiagnostics` 入口 | 域内码 | 含义及其他必需参数 |
| --- | --- | --- |
| `patchConflict()` | `PatchConflict` | 同一完整标识有多项操作。 |
| `invalidPatchToken()` | `InvalidPatchToken` | 操作标识非法。 |
| `missingPatchDefinition()` | `MissingPatchDefinition` | 设置时未提供定义。 |
| `invalidPatchReference()` | `InvalidPatchReference` | `referenceTarget`（`QString`）是非法目标原文，`tokenId` 是发起引用的标识。 |

用 `patchConflictDetails()` 读取冲突的完整标识，用 `patchOperationDetails()` 读取其余三类错误的原文。诊断标识或参数契约不匹配时返回空。

## 消费者局部要求

[ConsumerDiagnostics](../../src/core/include/x76c/style/ConsumerCheck.h) 的诊断域为 `x76c.style.consumer`。两种错误都必含 `tokenId`（完整标识）、`expectedNamespace`、`expectedLocalName`（预期设计类型标识）。本节全部参数都是 `QString`。

| 具名入口 | 诊断码 | 其他参数 |
| --- | --- | --- |
| `missingValue()` | `MissingValue` | 无。只表示快照中没有可用值，不说明原始定义是否存在。 |
| `typeMismatch()` | `TypeMismatch` | 设计值必含 `actualNamespace`、`actualLocalName`。原生值改为必含 `actualNativeType`，值为 `int`、`double` 或 `other`（其他原生存储类型）。 |

`missingValueDetails()` 和 `typeMismatchDetails()` 分别读取缺值和错型详情，返回完整的 `TokenId`、预期的 `TypeId`，以及错型时的实际 `TypeId` 或 `NativeType` 分类。域、码或必需参数不符时返回空。缺值不可附实际类型，错型须恰有一种有效的实际类型表达。

要求按设计类型身份核对。即使两个定义的命名空间和局部名称完全相同，也可能因身份不同而拒绝。判断检查结论用 `satisfied()`，定位问题用诊断标识和参数，不依赖数量、排列或英文说明。按完整标识调用 `ConsumerCheck::actualNativeType()` 可取得错型原生值精确的 `std::type_index`，包括分类为 `other` 的第三方类型。此查询不再需要快照，使用该身份时须保持类型实现有效。独立诊断不持有原生值和类型身份。
