# TokenId 接口与值语义

[架构基线](../X76C-StyleCore.md) · [标识规则](../architecture/token-system.md#tokenid-的字符与匹配规则) · [单值结果](operation-results.md#单值结果与适用边界) · [配套验收](../validation/api.md) · [原型记录](../validation/experiments.md)

本页记录已讨论的接口契约。标识的领域含义、合法语法和规模约束见 [Token 体系](../architecture/token-system.md#token-标识与强类型键)。[内部存储](#tokenid-的内部存储边界)是首期实现选择。

## 创建时校验 TokenId

成功取得的 `TokenId` 始终表示合法的完整标识。校验发生在文本进入领域模型时，定义、引用、覆盖与查询不再重复校验已取得的标识（[ADR 0104](../adr/0104-validate-token-ids-at-creation.md)）。标识合法不代表对应的 Token 已定义、能够解析或满足某份契约。

| 输入 | 行为 |
| --- | --- |
| 用户输入、主题文件等动态文本 | 通过 `TokenId::parse()` 显式创建。非法或无法完整表示时返回失败及结构化诊断，不生成可用标识，不以抛出异常作为常规失败路径。 |
| 源码中的静态字面量 | 使用 `X76C_TOKEN_ID("...")`，在 C++17 编译期拒绝非法标识。与动态输入遵循相同语法和表示边界。 |
| 可选标识未提供 | 用缺省语义单独表达，例如 `std::optional<TokenId>` 无值。显式传入空文本仍是输入错误。 |

## TokenId 字面量的编译期校验

首期公开入口是 `X76C_TOKEN_ID("...")`（[ADR 0111](../adr/0111-token-id-literal-macro.md)）。它只接受字符串字面量，表达式的结果是普通的 `x76c::style::TokenId` 值，不是引用、可选值或解析结果对象。

```cpp
const x76c::style::TokenId primary = X76C_TOKEN_ID("color.primary");
```

宏只负责在调用点保留字面量的完整长度并强制编译期检查。语法判断集中在标准 C++17 的 `constexpr` 函数中，不在宏中重复实现规则，也不依赖编译器扩展。命名字符数组（即使是 `constexpr`）、字符指针、`QString` 和 `QByteArray` 变量均不是字面量，不能作为宏的输入。动态创建不需要调用该宏。

专用字面量入口将非法名称视为编程错误，必须在 Debug 和 Release 下都使编译失败（[ADR 0110](../adr/0110-compile-time-token-id-literals.md)）。校验覆盖字面量中除末尾终止符以外的全部内容，包括显式写入的 `\0`。不能先按 C 字符串截断再校验，也不能仅依赖 `Q_ASSERT`。检查的是标识语法与可表示性，不要求 `TokenId` 或其 `QByteArray` 存储能在编译期构造，更不在此判定引用目标是否存在。

同一段文本经 `QString` 或 `QByteArray` 传入动态入口时，仍按可失败的运行时操作处理。两种入口的区别在于失败的报告时机和方式，而不是各自允许的名称。


## TokenId 的默认构造与 Qt 5 互操作

`TokenId` 不提供默认构造函数。既不引入无效状态，也不把 `default` 等合法名称保留作占位符。首期不将 `TokenId` 单独注册为 Qt 5 元类型。需要通过 Qt 队列传递标识时，注册并投递满足元类型要求的变更事件或其他数据载体，由载体保存已构造的标识（[ADR 0105](../adr/0105-token-id-qt5-metatype-boundary.md)）。

这项限制不禁止普通值传递或直接连接。使用 Qt 容器时按具体操作判断构造要求：以 `TokenId` 作键和用它作映射值是不同的场景。需要查询映射值时，避免使用会为缺失键默认构造 `TokenId` 的接口。


## TokenId 的复制与移动

`TokenId` 在整个生命周期内保持合法。用 `color.primary` 构造或赋值给另一对象时，无论复制还是移动，目标都得到 `color.primary`，仍然存活的源对象也继续表示 `color.primary`。即使目标原先表示 `color.secondary`，源对象也不能变成 `color.secondary`；自移动赋值保持原值（[ADR 0106](../adr/0106-token-id-source-preserving-moves.md)）。

这是标识值的保证，不要求深拷贝、特定字符串类型或独立的移动重载，也不延长容器元素的生命周期。容器扩容后应通过新位置读取元素，不能继续使用已失效的引用。


## TokenId 的比较与哈希

`TokenId` 可直接用作 `QMap`、`std::map`、`QHash` 和 `std::unordered_map` 的键（[ADR 0107](../adr/0107-token-id-comparison-and-hashing.md)）。

- **判等**：`==` 和 `!=` 比较区分大小写的完整名称。创建入口、所属主题、设计类型和底层存储地址不参与比较。
- **排序**：`<` 按整个名称逐字符比较 ASCII 码，公共前缀相同时短者在前。点号也参与比较，不按分段或局部数字的大小排序。例如 `button.border` 排在 `button.border.radius` 之前，`color.blue.100` 排在 `color.blue.50` 之前。界面需要自然排序时另选比较器。
- **哈希**：`qHash` 接受 Qt 提供的种子，在相同种子下相等的标识必须得到相同结果。`std::hash<TokenId>` 也须对等值标识产生相同结果，但不要求与 `qHash` 的数值一致。不同标识允许发生哈希碰撞，不能仅凭哈希值判断相等。

持久化和跨模块交换标识时以完整名称为准。哈希值不保证跨进程、平台、Qt 版本或构建保持不变。是否缓存哈希值留待性能验证，不属于公共契约。

## TokenId 的动态解析入口

`TokenId::parse()` 提供两个公开静态重载，分别接受 `const QString &` 和 `const QByteArray &`。两者均标注 `[[nodiscard]]`，提醒调用者处理解析结果，不替宿主工程将警告升级为错误。两者均返回 `Result<TokenId>`，成功时提供合法标识，失败时不提供标识并返回结构化诊断（动态入口见 [ADR 0112](../adr/0112-token-id-dynamic-parse.md)）。

```cpp
// text 和 bytes 分别是调用者持有的 QString 和 QByteArray。
const x76c::style::Result<x76c::style::TokenId> textResult = x76c::style::TokenId::parse(text);
const auto byteResult = x76c::style::TokenId::parse(bytes);
```

显式删除 `parse(const char *)` 重载。不要直接传入裸字符指针、字符数组、字符串字面量或 `nullptr`。源码标识使用 `X76C_TOKEN_ID("color.primary")`。对于动态缓冲区，先确认 `length` 非负、未超过缓冲区可读范围且可由目标 Qt 版本的长度类型表示，再调用 `TokenId::parse(QByteArray(data, length))`。不能依赖隐式扫描终止符来确定输入长度。


## TokenId 动态解析的诊断分类

`TokenId::parse()` 的 `QString` 和 `QByteArray` 重载按相同的四类原因报告失败（[ADR 0129](../adr/0129-token-id-parse-diagnostic-categories.md)）。下表是正式公开的域内诊断码，诊断域均为 `x76c.style.token`，严重程度均为 `Error`。调用者通过[完整诊断标识](diagnostics.md#诊断标识与扩展边界)判断原因，无须解析英文说明。

| 域内诊断码 | 输入示例或条件 | 含义 |
| --- | --- | --- |
| `EmptyIdentifier` | `""` | 整个输入为空 |
| `EmptySegment` | `".color"`、`"color."`、`"color..primary"` | 非空输入中出现空分段，首段、末段和中间段共用一码 |
| `InvalidCharacter` | `"color primary"`、`"a\0b"`、`"颜色.主色"` | 包含不允许的字符，如空白、内嵌零、其他控制字符或非 ASCII 内容 |
| `UnrepresentableIdentifier` | 例如底层长度类型无法无损表示所需长度 | 无法完整表示输入。不能截断，也不把加载器的资源预算限制归入此类 |

若仅凭已有的输入长度和表示边界就能安全确定输入无法完整表示，优先报告 `UnrepresentableIdentifier`，即使首个单元也违反语法。不能为了预检先复制、转换或扫描整份输入，不为此设置固定的长度上限（[ADR 0133](../adr/0133-token-id-representation-precheck.md)）。

静态和动态入口共用容量计算和语法检查。首期 x64 按 Qt 5.15 的 `int` 或 Qt 6.5 的 `qsizetype` 可表示的最大块字节数计算，分别预留 24 或 16 字节管理空间，再按 `QChar` 大小换算并扣除终止符。这样既能保存 ASCII 字节，也能完整导出占用更大的 `QString`。这是针对目标版本的存储估算，不使用 Qt 私有接口；升级时需复核。通过预检不保证实际有足够内存。

未被预检拒绝时，先判断整个输入是否为空，再从左向右检查语法，发现首个确定的错误就停止。例如，`color..pri mary.` 只报告 `EmptySegment`，而 `color pri..mary.` 只报告 `InvalidCharacter`。单次解析失败时，`failureReason()` 指向该次失败的唯一诊断，`diagnostics()` 只收录这一条。主题解析器仍可汇总不同标识的问题（[ADR 0131](../adr/0131-token-id-first-error.md)）。

诊断默认只保存解释和定位问题所需的信息，不附上整段非法输入，不要求先取得有效的 `TokenId`，也不伪造占位标识。需要展示原文的编辑器可自行保留输入。`X76C_TOKEN_ID` 仍在编译期拒绝非法字面量。


## TokenId 解析诊断的公开参数

下表是 `x76c.style.token` 域中四条[解析诊断](#tokenid-动态解析的诊断分类)的[公开参数契约](diagnostics.md#诊断参数的兼容性)。每行列出的参数全部必需；未列出的参数不提供，不能用 `0` 代替缺失。

| 域内诊断码 | 必需参数 | 定位语义 |
| --- | --- | --- |
| `EmptyIdentifier` | `inputUnit`、`offset` | 在输入起点插入完整标识，偏移为 0 |
| `EmptySegment` | `inputUnit`、`offset` | 在缺失分段的位置插入内容，可以位于输入末尾 |
| `InvalidCharacter` | `inputUnit`、`offset`、`offendingUnit` | 指向首个非法输入单元，保留该单元的原始数值 |
| `UnrepresentableIdentifier` | `inputUnit`、`inputLength` | 报告整个输入的长度，不指定某个位置或字符，也不要求公开实现的容量上限 |

按本次传入的原始输入计量，不先解码字节或合并代理项，也不把输入偏移当作文件绝对位置或界面列号。原文与文件、界面之间的坐标换算由上层负责（[ADR 0132](../adr/0132-token-id-input-coordinates.md)）。

| 参数 | 类型 | 取值约定 |
| --- | --- | --- |
| `inputUnit` | [`DiagnosticInputUnit`](diagnostic-arguments.md#诊断参数值与支持的类型) | `QString` 对应 `Utf16CodeUnit`，`QByteArray` 对应 `Byte`，即使输入为空也按重载区分 |
| `offset` | `quint64` | 从零开始，表示问题位置之前的输入单元数。插入位置允许等于输入长度，不能据此直接读取元素 |
| `offendingUnit` | `quint32` | 非法单元的无符号数值：字节为 `0x00` 至 `0xFF`，UTF-16 代码单元为 `0x0000` 至 `0xFFFF`。不保证是完整的 Unicode 码点 |
| `inputLength` | `quint64` | 按 `inputUnit` 计量的完整输入长度，不是已检查的前缀长度或底层存储的最大容量 |

例如，`color..primary` 和 `color.` 都在偏移 6 缺少分段。前者可在第二个点之前补入内容，后者只能在末尾追加。`a\0b` 的偏移为 1，`offendingUnit` 是数值 0，不能省略。


在 `<x76c/style/Diagnostic.h>` 中，`x76c::style::TokenDiagnostics` 提供以下[强类型读取函数](diagnostic-arguments.md#诊断参数集合与严格读取)。传入 `const Diagnostic &`，成功时 `std::optional` 内的详情不借用诊断。完整标识、参数集合、精确类型、单位或可判定的取值范围不匹配时返回空，不按严重程度或说明文字匹配。

| 函数 | 详情类型 | 成员 |
| --- | --- | --- |
| `emptyIdentifierDetails`、`emptySegmentDetails` | `InsertionDetails` | `m_inputUnit`、`m_offset` |
| `invalidCharacterDetails` | `InvalidCharacterDetails` | `m_inputUnit`、`m_offset`、`m_offendingUnit` |
| `unrepresentableIdentifierDetails` | `UnrepresentableIdentifierDetails` | `m_inputUnit`、`m_inputLength` |

空标识偏移必须为零。插入位置可达表示边界，非法单元位置必须在边界内，单元不能是合法分段字符或点号。无法表示时长度须非零；读取方不靠本机容量倒推产生方的限制，也无法在没有原文时验证实际位置。

## TokenId 的显式文本转换

普通文本与 `TokenId` 之间不提供隐式转换。两种动态输入都遵循相同的创建规则，失败时返回结构化诊断。输出表示完整标识的内容，不暴露内部存储（[ADR 0109](../adr/0109-explicit-token-id-text-conversions.md)）。

| 方向 | 公共边界 | 约定 |
|---|---|---|
| 输入 | `QString` | 检查完整文本，拒绝非 ASCII 字符、内嵌零字符及其他非法输入，不做有损替换。 |
| 输入 | `QByteArray` | 按实际字节数检查完整输入，拒绝内嵌零字节和非 ASCII 字节，不按 C 字符串截断。 |
| 输出 | `toString()` | 按值返回 `QString`，保留大小写和全部分段。 |
| 输出 | `toByteArray()` | 按值返回 `QByteArray`，内容是完整名称的 ASCII 字节序列，不附加属于名称的终止符。 |

两种输出重新经对应入口创建后，都应得到与原标识相等的值。调用者可以修改返回值，或在原标识销毁后继续使用返回值。首期不提供内部引用、裸指针或借用视图；按值返回不要求深拷贝。

## TokenId 的内部存储边界

首期用 `QByteArray` 保存校验后的完整 ASCII 名称，每个合法字符占一个字节。复制标识可以共享存储，但标识的有效性不能依赖调用者保留原始输入。`QByteArray` 是实现选择，不要求调用者使用字节数组，也不以内部缓冲区的地址、容量或共享状态作为公共契约（[ADR 0108](../adr/0108-token-id-private-byte-array-storage.md)）。

- 按输入的完整长度校验，遇到内嵌零字节或非 ASCII 内容必须拒绝，不能把截断或有损转换后的文本当成合法标识。
- 若输入借用了外部缓冲区，例如 `QByteArray::fromRawData()`，创建结果必须能脱离该缓冲区独立使用。普通隐式共享和借用外部内存不能等同处理。
- 不直接沿用底层字节数组转移或交换源内容的移动行为。对外名称转换遵循[显式文本转换](#tokenid-的显式文本转换)约定，调用者不能通过转换结果改写标识。隐藏存储细节也不意味着更换成员类型后必然保持 ABI 兼容。
