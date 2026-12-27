# 诊断参数集合与参数值

[架构基线](../X76C-StyleCore.md) · [诊断模型](diagnostics.md) · [参数的扩展边界](../architecture/extension-boundaries.md#诊断参数的扩展边界) · [配套验收](../validation/api.md) · [原型记录](../validation/experiments.md)

按使用顺序查阅：[参数值类型](#诊断参数值与支持的类型) → [创建集合](#诊断参数集合的创建与校验) → [检查结果](#诊断参数集合的专用创建结果) → [查找与遍历](#诊断参数集合的查找与遍历)。[集合存储](#诊断参数集合的首期存储)只描述首期实现。

## 诊断参数集合与严格读取

`x76c::style::DiagnosticArguments` 是独立的只读值类型，可以复制和整体替换。替换副本不会修改原诊断。调用者可以按名称查询，或枚举全部公开参数，取得各自的名称、类型和值；无需知道底层容器，也不能通过查询或枚举修改集合（[ADR 0135](../adr/0135-strict-diagnostic-arguments.md)）。

-   参数名称不能为空，按完整文本区分大小写。`offset` 和 `Offset` 是两个名称。同一集合不能出现两个 `offset`，创建时不得静默覆盖。相同名称可以在不同诊断中重复使用。
-   集合可以为空，具体诊断仍须满足其参数契约。枚举顺序不属于契约，按名称读取不依赖插入顺序。辅助诊断上下文不参与公开参数枚举，不能填补缺失的必需参数。
-   按类型读取只接受精确匹配。不进行整数提升、字符串解析或枚举到整数的转换，不用默认值表示失败。下表描述调用者能区分的结果，不指定返回类型或状态枚举名。

| 集合中名为 `offset` 的参数 | 请求 `quint64` 时的结果 |
| --- | --- |
| `quint64{0}` | 成功，取得原值 0 |
| `quint64{42}` | 成功，取得原值 42 |
| 没有此名称 | 参数缺失，且查询不会新增参数 |
| `quint32{42}` | 类型不符，即使数值可无损提升 |
| 文本 `"42"` | 类型不符，即使文本可解析为整数 |

通用诊断查看器无需认识某个诊断域就能枚举参数。处理已知内置诊断的代码还可以强类型读取对应参数，无须手写参数名和类型。例如，编辑器可读取 `InvalidCharacter` 的 `inputUnit`、`offset` 和 `offendingUnit`，结果与[公开参数契约](token-id.md#tokenid-解析诊断的公开参数)一致。另一诊断域的同名码不能被当成该内置诊断。`TokenDiagnostics` 提供以 `Details` 结尾的具名函数，接收 `const Diagnostic &`，检查完整标识和参数契约后按值返回 `std::optional` 包装的详情。读取失败返回 `std::nullopt`，不会伪造默认参数。不要求第三方提供强类型辅助接口。

## 诊断参数值与支持的类型

`x76c::style::DiagnosticArgumentValue` 表达一个有确定类型的参数值。它负责单个值的类型和读取规则，`DiagnosticArguments` 负责名称、唯一性、查找与枚举。公共接口不直接把 `QVariant` 或 `std::variant` 当作参数值类型。缺少可选参数时，集合里没有该名称；已经提供的参数不能再处于通用的 `Null` 或 `Invalid` 状态（[ADR 0137](../adr/0137-exact-diagnostic-argument-values.md)）。

首期仅支持以下六种基础类型和一种枚举，各类型在构造、读取和枚举时都保持独立身份（[ADR 0138](../adr/0138-diagnostic-argument-type-set.md)）。

| C++ 类型 | `DiagnosticArgumentType` 成员 | 可表达的参数示例 |
| --- | --- | --- |
| `bool` | `Boolean` | 某个选项是否启用，`false` 也是有效值 |
| `quint32` | `UInt32` | 首个非法输入单元的原始数值 `offendingUnit` |
| `quint64` | `UInt64` | 输入偏移 `offset`、输入长度 `inputLength` |
| `qint64` | `Int64` | 可为负数的实际配置值或下限 |
| `double` | `Double` | 实际半径、透明度等浮点数 |
| `QString` | `String` | Token 完整名称、类型名称或资源名称 |
| `DiagnosticInputUnit` | `InputUnit` | [Token 标识解析诊断](token-id.md#tokenid-解析诊断的公开参数)的 `inputUnit` |

```cpp
namespace x76c::style {

enum class DiagnosticInputUnit
{
    Byte,
    Utf16CodeUnit
};

enum class DiagnosticArgumentType
{
    Boolean,
    UInt32,
    UInt64,
    Int64,
    Double,
    String,
    InputUnit
};

}
```

`DiagnosticInputUnit::Byte`、`quint32{0}` 和 `QStringLiteral("Byte")` 不能互相替代。第三方可以把业务枚举显式映射为契约公布的稳定文本，例如把某种材质模式表示为 `QStringLiteral("Acrylic")`。若已有公开且稳定的数值协议，也可以由该域选择一种受支持的整数类型并明确映射；不直接接收第三方枚举或依赖其声明顺序。

`quint64{0}`、`false`、空 `QString` 都是已提供的值。集合不能根据数值真假、文本是否为空或 `QString::isNull()` 推断名称缺失。某个参数是否允许空文本由对应的诊断参数契约决定。参数值不承载任意业务对象、指针、递归容器或二进制数据；这不限制设计类型的注册，也不替代诊断中涉及的领域对象。

## 诊断参数值的构造边界

`DiagnosticArgumentValue` 不可默认构造。从七种受支持的类型创建参数值时必须显式构造；即使实参类型正确，也不能隐式转换为参数值。首期私有存储使用 `std::variant`，但不采用它的默认构造或隐式类型选择规则（[ADR 0139](../adr/0139-explicit-variant-diagnostic-argument-values.md)）。

```cpp
const DiagnosticArgumentValue offset(quint64{42});
const DiagnosticArgumentValue unit(DiagnosticInputUnit::Byte);
DiagnosticArgumentValue missing;                        // 编译失败：没有默认值
DiagnosticArgumentValue implicit = quint64{42};         // 编译失败：需要显式构造
DiagnosticArgumentValue wrongType(42);                  // 编译失败：不接受 int
```

按实参的实际 C++ 类型判断。调用方需要转换时，在构造参数值之前明确完成。可静态识别的不支持类型在编译期拒绝。

| 构造实参 | 行为 |
| --- | --- |
| `quint32{42}`、`quint64{42}`、`qint64{42}` | 保留三种不同的整数类型 |
| `42`、`1.5f` | 拒绝普通 `int` 和 `float`，不猜测整数类型或自动提升到 `double` |
| `QStringLiteral("42")`、`DiagnosticInputUnit::Byte` | 分别保留文本和枚举类型 |
| `"42"`、裸指针、`nullptr` | 拒绝，不隐式转成文本或布尔值 |
| 可隐式转换为 `quint32` 的业务对象、未支持的枚举 | 拒绝，应先显式取得契约规定的值 |

类型别名与它所指的类型相同。若当前 Qt 构建中 `qreal` 就是 `double`，则按 `double` 接受；若它是 `float`，就不能直接传入。不能仅凭两个类型宽度相同推断它们是同一类型。

## 诊断参数值的复制与整体替换

`DiagnosticArgumentValue` 支持复制构造和整体赋值。移动构造或移动赋值时，目标取得源的类型和值，仍存活的源也保留原类型和内容，自移动赋值不改变任何内容。将文本 `"source"` 移动赋给一个整数值后，两者都表示该文本，源不能变为空文本或原目标的整数（[ADR 0140](../adr/0140-preserve-diagnostic-argument-values.md)）。

赋值提供强异常安全保证：成功时完整替换类型和值；抛出异常时保留目标原有的类型和值。任何路径都不得交付 `std::variant` 的 `valueless_by_exception` 状态。实现可以共享数据，不要求深拷贝或独立的移动重载，也不承诺所有复制操作都是 `noexcept`。更改 `std::variant` 的候选类型列表时要重新验证替换操作的异常保证。

## 诊断参数值的类型查询与只读借用

`type()` 返回[类型表](#诊断参数值与支持的类型)中的独立枚举，`getIf<T>()` 检查精确类型并借用已有值（[ADR 0141](../adr/0141-diagnostic-argument-type-and-borrow.md)）。以下为成员声明，省略限制 `T` 为受支持类型的 C++17 模板约束。

```cpp
[[nodiscard]] DiagnosticArgumentType type() const noexcept;

template<typename T>
[[nodiscard]] const T *getIf() const & noexcept;

template<typename T>
const T *getIf() const && = delete;
```

-   `type()` 按值返回，临时对象也可调用。类型标识不使用 `std::variant::index()` 或 Qt 元类型编号，枚举底层整数不作为持久化协议。已有参数值没有 `Null`、`Invalid` 或 `Unknown` 类型。
-   `getIf<T>()` 不复制、不转换。匹配时返回 `const T *`，即使参数值对象可写也不能通过它改写内容。请求另一种受支持的类型得到 `nullptr`，请求不受支持的类型在编译期拒绝。指针为空只表示类型不匹配；名称缺失由[诊断参数集合](#诊断参数集合与严格读取)表达。
-   普通右值和 `const` 右值都不能借用。与[单值结果的借用期限](operation-results.md#单值结果的只读访问与借用期限)一致，不跨原对象的赋值、移动或销毁保存借用。即使移动保留源值或副本仍然存在，也要重新取得指针。
-   通用工具可以按 `type()` 分派，再使用 `getIf<T>()`。首期不提供公共 Visitor；内部可使用 `std::visit`。消费方应为尚未处理的类型保留回退路径，例如显示参数名称并注明暂不支持其类型。未来增加类型仍要评估源代码及 ABI 兼容性，不保证对象布局不变。

## 诊断参数集合的创建与校验

`DiagnosticArguments` 默认构造得到合法的空集合，`isEmpty()` 为 `true`，`size()` 为 0。给创建入口传入空列表同样成功。集合本身合法，不代表它满足任意诊断的[参数契约](diagnostics.md#诊断参数的兼容性)；例如 `EmptySegment` 仍须提供 `inputUnit` 和 `offset`（[ADR 0142](../adr/0142-diagnostic-arguments-creation.md)）。

公开输入项 `x76c::style::DiagnosticArgumentEntry` 是独立值类型，而不是 `DiagnosticArguments` 的嵌套类型。它独立持有名称和有效的 `DiagnosticArgumentValue`，支持复制、整体替换，通过 `name()` 和 `value()` 只读访问。空名称可以构造输入项，名称的非空性和唯一性在创建集合时统一检查（[ADR 0145](../adr/0145-diagnostic-argument-entry-batch.md)）。

`DiagnosticArguments` 首期提供两个 `[[nodiscard]]` 静态重载。已知全部参数时直接写初始化列表，运行时按条件收集参数时提交 `QVector`。公开输入形式与成品的存储、遍历形式分别约定（[ADR 0148](../adr/0148-diagnostic-arguments-batch-and-iteration.md)）。

```cpp
[[nodiscard]] static DiagnosticArgumentsCreationResult create(
    std::initializer_list<DiagnosticArgumentEntry> entries);
[[nodiscard]] static DiagnosticArgumentsCreationResult create(
    const QVector<DiagnosticArgumentEntry> &entries);
```

以下示例对应字节输入中首个字节为零的 `InvalidCharacter`：

```cpp
const auto result = DiagnosticArguments::create({
    {QStringLiteral("inputUnit"), DiagnosticInputUnit::Byte},
    {QStringLiteral("offset"), quint64{0}},
    {QStringLiteral("offendingUnit"), quint32{0}}
});
```

-   每个输入项包含名称和参数值。可直接传入[七种受支持类型](#诊断参数值与支持的类型)之一，或已构造的 `DiagnosticArgumentValue`。输入项在内部显式包装原始值，不放宽[实参类型约束](#诊断参数值的构造边界)，也不要求调用者先创建某种容器。
-   动态批次通过常量引用一次提交，创建后调用方可修改或销毁输入，不能影响已交付的成品。首期不另设 `std::vector` 或迭代器范围重载，不提供独立 Builder，不在成品上追加、覆盖或删除参数。
-   输入项和成品均能脱离调用方的原始缓冲区独立存活。输入项不借用外部名称或文本，成品也不依赖输入项、初始化列表或动态批次继续存活。这里不要求深拷贝。
-   两条路径先检查能根据已有信息确定的表示边界。若项数确定无法表示，优先报告 `UnrepresentableCount`，索引指向首个超出已知上限的输入项；不通过试分配推测上限。否则按提交顺序校验名称，只报告首个确定的名称错误，提供错误种类和从零开始的输入项索引。空名称指向该项，重复名称指向该名称第二次出现的位置，不能先放入会覆盖重名项的映射再校验。
-   上述输入错误可恢复，不终止进程，不交付部分集合，也不把失败伪装成成功的空集合。实际内存分配失败不属于输入错误，不转换成创建错误；`create()` 不承诺 `noexcept`，也不保证资源耗尽时可以恢复。可在编译期判定的非法值类型仍在编译期拒绝。

| 输入名称（按提交顺序） | 结果 |
| --- | --- |
| `offset`、`Offset` | 成功，两个独立参数 |
| `offset`、`inputUnit`、`offset` | 重名，索引 2 |
| `offset`、`""`、`offset` | 空名称，索引 1 |
| `offset`、`offset`、`""` | 重名，索引 1 |


## 诊断参数集合的专用创建结果

两个创建入口都返回 `x76c::style::DiagnosticArgumentsCreationResult`，不返回 `Result<DiagnosticArguments>`。诊断本身需要使用参数集合，输入校验只需告诉调用方哪一项出了什么问题，不需要再构造完整诊断或另一个参数集合（[ADR 0144](../adr/0144-diagnostic-arguments-creation-result.md)）。

只有 `DiagnosticArguments` 的创建实现能产生初始结果。`DiagnosticArgumentsCreationResult` 禁止默认构造，不提供公共成功或失败工厂，也不能由调用方直接拿集合或错误拼装。可以复制或整体替换已有结果，不能单独改写分支或破坏性提取内容（[ADR 0147](../adr/0147-diagnostic-arguments-creation-branches.md)）。

```cpp
[[nodiscard]] bool hasValue() const noexcept;
[[nodiscard]] const DiagnosticArguments *valueOrNull() const & noexcept;
[[nodiscard]] const DiagnosticArgumentsCreationError *errorOrNull() const & noexcept;

const DiagnosticArguments *valueOrNull() const && = delete;
const DiagnosticArgumentsCreationError *errorOrNull() const && = delete;
```

| 创建结果 | `hasValue()` | `valueOrNull()` | `errorOrNull()` |
| --- | --- | --- | --- |
| 成功，包括空集合 | `true` | 指向完整集合 | `nullptr` |
| 失败 | `false` | `nullptr`，不交付已校验的前缀 | 指向本次创建错误 |

两个只读指针恰有一个非空。检查任一分支无需先调用 `hasValue()`，不复制集合或错误，访问未取得的分支不会终止进程。普通和 `const` 右值都只能按值查询成败，不能借出指针。指针及从中继续取得的借用不得跨原结果的赋值、移动或销毁保留。

```cpp
const auto result = DiagnosticArguments::create(entries);
if (const auto *arguments = result.valueOrNull()) {
    inspect(*arguments);
} else if (const auto *error = result.errorOrNull()) {
    report(error->code(), error->inputIndex());
}
```

`x76c::style::DiagnosticArgumentsCreationError` 只提供以下两项信息：

| 只读入口 | 返回类型 | 含义 |
| --- | --- | --- |
| `code() const noexcept` | `DiagnosticArgumentsErrorCode` | `EmptyName` 表示名称为空，`DuplicateName` 表示重名，`UnrepresentableCount` 表示项数无法完整表示 |
| `inputIndex() const noexcept` | `quint64` | 从零开始。空名指向该项，重名指向第二次出现的位置，超量指向首个超出已知表示上限的位置 |

```cpp
namespace x76c::style {

enum class DiagnosticArgumentsErrorCode
{
    EmptyName,
    DuplicateName,
    UnrepresentableCount
};

}
```

例如，依次提交 `offset`、`inputUnit`、`offset`，失败信息为 `DuplicateName` 和 `2`。不保存原始输入、名称、参数值、首次出现的索引或独立说明文本。若需要展示原文，调用方可用索引定位自己保留的输入项。该错误码不是域内诊断码，不要求 `DiagnosticId`、严重程度或诊断集合。`TokenId::parse()` 等需要结构化诊断的单值操作仍遵循[单值结果契约](operation-results.md#单值结果与适用边界)。

## 诊断参数集合的查找与遍历

首期把名称查找和类型读取分成两步，不另设同时指定名称与类型的查询入口（[ADR 0143](../adr/0143-diagnostic-arguments-read-only-lookup.md)）。`find()` 是只读借用，成员声明如下：

```cpp
[[nodiscard]] const DiagnosticArgumentValue *find(const QString &name) const & noexcept;
const DiagnosticArgumentValue *find(const QString &name) const && = delete;
```

```cpp
const auto *value = arguments.find(QStringLiteral("offset"));
if (!value) {
    // 参数缺失。
} else if (const auto *offset = value->getIf<quint64>()) {
    // 已得到偏移，*offset 可以是 0。
} else {
    // 名称存在，类型不符。
}
```

`find()` 按完整名称区分大小写，缺失时不插入任何内容。命中时返回集合内已有值的只读指针，不复制、不转换。普通和 `const` 右值均不能调用它。借用及后续 `getIf<T>()` 的结果不能跨原集合的赋值、移动或销毁保留（见[参数值的借用期限](#诊断参数值的类型查询与只读借用)）。

`isEmpty()` 和 `size()` 按值查询空状态和参数数量，也可用于临时集合。`size()` 固定返回 `quint64`，不随 Qt 主版本变化，也不保证能创建任意 `quint64` 规模的集合。以下为 `DiagnosticArguments` 的计数与遍历接口（[ADR 0148](../adr/0148-diagnostic-arguments-batch-and-iteration.md)）：

```cpp
class const_iterator;

[[nodiscard]] bool isEmpty() const noexcept;
[[nodiscard]] quint64 size() const noexcept;
[[nodiscard]] const_iterator begin() const & noexcept;
[[nodiscard]] const_iterator end() const & noexcept;
[[nodiscard]] const_iterator cbegin() const & noexcept;
[[nodiscard]] const_iterator cend() const & noexcept;

const_iterator begin() const && = delete;
const_iterator end() const && = delete;
const_iterator cbegin() const && = delete;
const_iterator cend() const && = delete;
```

`DiagnosticArguments::const_iterator` 是独立的 C++17 只读前向迭代器。解引用得到 `const DiagnosticArgumentEntry &`，`operator->()` 只读访问同一项。遍历元素与输入项复用一种类型，但集合中的每个名称已经通过非空和唯一性校验。普通和 `const` 左值只提供同一种只读遍历；支持默认构造、复制、相等与不等比较、前置及后置递增、多遍遍历和 `std::distance()`。

```cpp
for (const auto &argument : arguments) {
    inspect(argument.name(), argument.value());
}
```

每遍覆盖全部公开参数，每项一次。创建失败时的索引只对应原始输入，不是成品集合的下标。不承诺名称排序或插入顺序，不提供整数下标、反向迭代、随机访问或依赖连续存储的运算。

不能从普通或 `const` 右值直接调用这四个迭代器成员。迭代器及其借出的项、名称或值都受原集合的借用期限约束；若集合本身借自创建结果，还受该结果的期限约束。通过接受常量引用的通用函数间接借用临时集合时，不能在该完整表达式结束后继续使用迭代器。

## 诊断参数集合及创建结果的值语义

以下四种类型都支持复制构造和整体赋值。移动构造及移动赋值与复制具有相同的可观察值语义，自移动赋值保持原内容（[ADR 0149](../adr/0149-diagnostic-arguments-preserving-replacement.md)）。

| 类型 | 移动后源对象保留、目标获得的内容 |
| --- | --- |
| `DiagnosticArgumentEntry` | 完整名称、参数类型和值，包括尚未校验的空名称 |
| `DiagnosticArguments` | 全部名称及其对应的类型和值，包括空集合 |
| `DiagnosticArgumentsCreationError` | 错误码与原输入索引 |
| `DiagnosticArgumentsCreationResult` | 原成败状态及对应的完整集合或错误 |

整体赋值提供强异常安全保证：成功则完整替换，抛出异常则目标保持原值，不能留下新名称配旧值、部分集合或无有效分支的结果。这不要求深拷贝、存储地址不变或所有复制操作都为 `noexcept`。源值保留不延长已有借用期限，移动后如需继续读取，应从仍存活的对象重新取得借用。

## 诊断参数集合的首期存储

首期用 `QVector` 在内部连续保存参数，按完整名称线性查找和逐项查重。典型的两三项诊断不需要额外索引。读取、查找与遍历均走只读路径，避免副本在读取时发生写时分离。已校验的集合可相互共享不可变数据，但不能让批次中先前取得的可写引用改动成品。读取接口不公开底层容器或 Qt 迭代器，也不承诺地址、共享状态或遍历顺序（[ADR 0146](../adr/0146-diagnostic-arguments-vector-storage.md)）。

创建时检查项数和底层容器表示边界，禁止未经检查的长度窄化、静默截断和部分交付。不能把表示能力问题误报为空名称或重名。小型集合是实现依据，不是对第三方参数数量的业务上限。

查找最坏需比较全部名称，创建含 `n` 个不同名称的集合时逐项查重最多比较 `n × (n - 1) / 2` 对名称。首期不设容器切换阈值，不维护辅助哈希索引。正式实现后分别在 Qt 5 和 Qt 6 上记录实际参数数量分布、创建及查重耗时、查询频率、复制和析构成本，确认大型第三方集合是否构成瓶颈，再评估优化。
