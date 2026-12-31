# 主题准备、契约与快照

[开发者手册](README.md) · [快速接入](../engineering/source-quickstart.md) · [下一章：主题运行时与样式接入](runtime.md)

## 独立准备主题

[`ThemePreparation`](../../src/core/include/x76c/style/ThemePreparation.h) 接受内存定义、按顺序选中的层和类型注册表。它只生成候选产物，不切换主题。可以按需提供 Token 契约，不默认选择设计系统。以下示例假定 `base`、`user` 已创建成功，`registry` 为本次使用的注册表。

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

扁平主题无需分层。快照可独立保留，安全交接后可由多个线程并发枚举和查询。全部访问结束后，最后一份持有可在任意线程释放。只拿到一份 `ThemeSnapshot` 时，用 `snapshot.tokenIds()` 取得全部可用项的完整标识（`std::vector<TokenId>` 副本），再逐项查询。每个标识只出现一次，顺序不保证；引用方和目标分别列出。合法空快照返回空列表，准备失败则没有快照。见[枚举验收](../validation/build.md#快照标识枚举的独立验收)。

无需预设类型或提供强类型键，直接调用 `snapshot.actualType(id)`。返回 `std::optional<ThemeSnapshot::ActualType>`，其中 `ActualType` 是 `std::variant<std::type_index, TypeId>`：原生值报告存储类型，设计值报告含命名空间的完整类型标识。标识相同不保证设计类型身份相同。引用沿用目标的实际类型。未提供的可选项和不可用项都返回空，快照不区分缺值原因。见[实际值类型验收](../validation/build.md#快照中实际值类型的独立验收)。

已知预期类型时，调用 `snapshot.lookupNative<T>(id)` 或 `snapshot.lookupDesign(id, expected)`（`expected` 是 `DesignType`）。两者分别返回 `ThemeSnapshot::LookupResult<T>` 和 `ThemeSnapshot::LookupResult<DesignValue>`。若原生载荷 `T` 本身是 `ThemeSnapshot::Missing` 或 `ThemeSnapshot::TypeMismatch`，请用 `result.index()` 区分缺值（`0`）、类型不匹配（`1`）和匹配成功（`2`）。其他情况下可用 `std::holds_alternative` 区分：

- `ThemeSnapshot::Missing`：没有可用值，包括未定义和类型不可用。
- `ThemeSnapshot::TypeMismatch`：已有值，但原生存储类型不符或无法确认设计类型身份一致。查询不转换或重新解析。
- `T` 或 `DesignValue`：取得值副本。零尺寸、透明色和空字符串也属于成功值。

编辑草稿或重新准备主题不会改变旧快照。查询成功取得的值可在快照释放后继续使用，修改原生值副本或 `DesignValue::asCustom()` 返回的副本也不会写回快照。扩展作者须保证集合和嵌套数据同样具有值语义，并让类型实现保持可用。若用 `std::get` 借用查询结果中的引用，只能在结果仍有效且未改变时使用，不要从临时结果保留引用。见[快照与取值的独立性验收](../validation/build.md#快照与取值的独立性验收)。

跨注册表读取自定义值时，两表须复用同一份 `DesignType` 定义。即使完整标识和表示相同、两份定义都接受当前值，也不能据此确认身份一致。`TypeMismatch` 只表示未满足类型要求，不证明身份不同。切换注册表后，仍可用原定义读取旧快照。

查询不自动回退、补值或记录日志。见[按预期类型读取验收](../validation/build.md#快照按预期类型读取的独立验收)。只需区分有无时也可沿用以下接口：

- 对字面值，主题和契约均未指定类型时，`storageType(id)` 和 `nativeValue<T>(id)` 按实际原生类型读取，不把整数推断为尺寸，也不把 `#0000ff` 文本推断为颜色。
- 由主题或契约指定并成功解析为设计值时，用 `designValue(id)` 取得设计值，再用 `asColor()`、`asDimension()`、`asDuration()` 或 `asCustom<T>(type)` 读取。自定义类型须与注册时的定义身份一致。此时 `contains(id)` 为真，原生类型和值查询均为空。

原始声明可能重复时改用 `prepareDeclarations()`，不要先去重。独立组合在合并失败时立即停止，准备操作则继续收集其他 Token 的独立合并错误。逐份检查或合并失败时，`definition()` 和 `snapshot()` 均为空。组合完成后，按 `DesignType::parseLiteral()` 解析已知类型的完整字面值，不改写有效定义。[完整解析失败](../design/diagnostics.md#完整设计值解析失败)时可查看有效定义，但没有部分快照。即使该项不是必需项，已知类型的非法值也会导致准备失败。

未注册类型的完整标识和原始字段留在有效定义中，不推断字段是否合法，也不把原始数据放入快照。除保留注册表的 `TypeDiagnostics::unknownType()` 原诊断外，[`ThemeDiagnostics::unavailableTypeDetails()`](../design/diagnostics.md#类型不可用与缺少必需项) 还可定位 Token、完整类型和查找失败原因。沿有效定义中的 `referenceTarget()` 可以从引用方追溯到该字面值。

例如 `panel.material → surface.material → window.material` 仅因末项缺少类型实现而不可用。只要求独立颜色时，`m_required` 为假，报告警告；快照排除这三项，仍收录其余全部解析值。契约或调用者要求链中任一项时，末项诊断的 `m_required` 为真，准备失败，无快照。换用注册了材质的 `TypeRegistry` 重新准备原输入，合法数据可恢复整条链，已知非法值则会导致失败。此前持有的快照和诊断不变。

直接和多级引用都跟随本次选层后的目标。例如 `button.radius → spacing.small`，目标声明为 `Dimension` 且值为 `8` 时，两项都能按尺寸读取；若上层把目标替换为未声明的整数 `8`，且两项均无类型要求，则两项都只能按原生整数读取。旧快照不变，`definition()` 仍保留直接引用。引用方的类型要求只检查目标的实际类型，不会把整数重新解析成尺寸。

目标缺失时准备失败，保留有效定义，不交付部分快照。用 `ThemeDiagnostics::missingReferenceTargetDetails(report)` 读取[直接断点](../design/diagnostics.md#缺失引用目标)。例如 `button.background` 和 `input.border` 都引用 `action.primary`，后者引用未定义的 `color.brand`。诊断中的 `m_tokenId` 是 `action.primary`，`m_referenceTarget` 是 `color.brand`。从两个起点分别在本次 `definition()` 中用 `find()` 查找定义、用 `referenceTarget()` 沿直接引用追溯，即可还原各自的路径。不同断点可能使用相同诊断标识，不能只按标识去重。

循环引用也会使准备失败，保留有效定义但不交付快照。用 [`ThemeDiagnostics::referenceCycleDetails(report)`](../design/diagnostics.md#循环引用) 读取环内直接引用。`m_tokenId` 与 `m_referenceTarget` 相同表示自引用。例如 `button.background → action.primary → color.brand → action.primary`，只有后两项相互引用，按钮背景可从本次有效定义追溯，但不是循环成员。

引用方可通过 `TokenDefinition::reference()` 的第二个参数或 `TokenContract::Item::m_type` 要求完整设计类型。目标是原生整数 `8` 时，要求尺寸的引用会失败；若契约为目标本身指定 `Dimension`，两项都能取得尺寸 `8`，有效定义仍保留原整数和引用。用 [`ThemeDiagnostics::referenceTypeMismatchDetails(report)`](../design/diagnostics.md#引用类型不匹配) 读取引用方、直接目标和要求的类型。已确认不满足契约类型要求时为 `Incompatible`；目标没有解析值时不推断类型不匹配。

用 `succeeded()` 判断成败，遍历 `diagnostics()` 查看[能独立确认的全部问题](../architecture/theme-model.md#多处诊断与重试隔离)。例如，组合完成后，即使只要求合法的 `accent`，两处缺失目标、另一处循环和 `Warn` 策略下的额外项警告仍可同时定位。组合失败时则不根据部分定义推断最终引用关系。见[独立验收](../validation/build.md#主题准备的独立验收)。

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

组合完成后，契约可为无声明字面值指定解析类型，不改变有效定义。双方显式类型不同即不兼容，不按契约类型转换。可选项一旦提供也要校验；非法值、契约缺项与类型冲突可用[结构化诊断](../design/diagnostics.md#类型不可用与缺少必需项)区分。

`contract.m_extraTokenPolicy` 默认是 `ExtraTokenPolicy::Allow`，允许未声明的项且不警告。改为 `Warn` 会逐项警告，仍保留可用值；`Reject` 则判定不兼容，不生成快照。可选项也是声明，调用者追加要求不是声明。无契约时不区分额外项。

例如设置 `contract.m_maxTokenSegments = 4;` 后，`navigation.sidebar.item.selected.background` 仍是合法的 `TokenId`，但与这份契约不兼容。上限默认不设，适用于有效定义中的所有项，包括额外项和类型暂不可用的项。见[独立验收](../validation/build.md#token-契约与本次要求)。

样式库还可以按 Token 或自定义设计分层限制表达方式。例如，要求按钮背景使用引用，让一组基础色只用字面值：

```cpp
contract.m_items[X76C_TOKEN_ID("button.background")].m_permissions.m_allowLiteral = false;
const QString swatches = QStringLiteral("swatches");
contract.m_items[X76C_TOKEN_ID("color.blue.500")].m_layer = swatches;
contract.m_items[X76C_TOKEN_ID("color.brand")].m_layer = swatches;
contract.m_layerPermissions[swatches].m_allowReference = false;
```

两种表达默认都允许。分层名由契约自定，精确匹配，与输入主题层无关。未分层或没有匹配规则时只看本项；同时设限时须两者都允许。只检查组合后每项实际采用的表达，包括引用链中间项。即使最终同色，禁止的表达仍为 `Incompatible`；上层修正表达也不能掩盖下层非法数据。用 `ThemeDiagnostics::literalForbiddenDetails()` 或 `referenceForbiddenDetails()` [读取违规项](../design/diagnostics.md#类型不可用与缺少必需项)。

还可以限定直接目标。例如，按钮只允许引用 `action.primary`，且目标必须属于 `roles` 层：

```cpp
const TokenId action = X76C_TOKEN_ID("action.primary");
const QString roles = QStringLiteral("roles");
contract.m_items[action].m_layer = roles;
TokenContract::Permissions &button = contract.m_items[X76C_TOKEN_ID("button.background")].m_permissions;
button.m_allowedTargets = std::set<TokenId>{action};
button.m_allowedTargetLayers = std::set<QString>{roles};
```

两个集合都可用于单项或分层，所有已设置的限制取交集。未设置不限制，显式空集禁止所有直接目标。限定目标层时，契约未声明或未分层的目标不匹配。契约声明不能替代主题定义。`action.primary` 仍可按自己的许可引用基础色，按钮可间接取得该颜色。按钮跳过它直接引用基础色时，用 [`ThemeDiagnostics::referenceTargetForbiddenDetails()`](../design/diagnostics.md#类型不可用与缺少必需项) 读取实际引用方和直接目标。

### 在编辑器中修正草稿并重试

[ThemePreparationHost](../../tests/integration/ThemePreparationHost/main.cpp) 用 `ThemePatch` 修改同一个草稿层，每次调用 `ThemePreparation::prepare()`，分别保留返回的 `ThemePreparationResult`。契约要求 `accent` 和 `button.background` 都是颜色，额外项只警告。

- A：背景指向 `missing.color`。从 `definition()` 和 `missingReferenceTargetDetails()` 定位断点，用 `extraTokenDetails()` 定位额外项 `preview.note`。没有快照，契约检查未完成（`Undetermined`）。
- B：只把背景的引用目标改为 `accent`。两项均为蓝色，契约兼容，快照仍含 `preview.note`，警告仍在。
- C：覆盖 `accent` 为紫色，移除 `preview.note`。两项均为紫色，契约兼容，无诊断。

历史结果由编辑器持有。即使释放输入，仍可读回 A 的原始断点和 B 的蓝色快照。按[源码与迁移安装包运行步骤](../validation/build.md#独立主题编辑器宿主)查看每步验证摘要，无需应用对象或 Widgets。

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

用 `isEmpty()` 判空，`entries()` 取得全部 `(TokenId, Kind)` 记录的副本，每个变化标识只出现一次，顺序不保证。`kind(id)` 按完整标识查询，只有终点有值为 `Added`，只有起点有值为 `Removed`。两端都有值但[解析值不同或无法确认相等](../architecture/theme-model.md#设计值相等性)时为 `Modified`。例如 `accent` 改色，引用它的 `button.background` 也会单独列为修改。未变化或两端均无值时返回 `std::nullopt`。

同一份快照与自身或其副本比较始终为空。独立准备的快照之间，原生值只有存储类型相同且能确认值相等才算未变化。原生整数 `6` 改为浮点数 `6.0` 或设计值 `Dimension(6)` 都是 `Modified`。无法可靠判等的原生值也记为 `Modified`，不影响其他项的比较。

同一标识从 `Dimension(150)` 改为 `Duration(150)` 只记一条 `Modified`。同类型比较看解析值：颜色按 16 位 RGBA 分量逐一比较，完全透明的红色和蓝色也不同；尺寸和时长按解析后的数值精确比较，正负零相等，`150.1` 与 `150.2` 毫秒即使显示为同一整数也不同。

跨注册表比较自定义材质时，只有两端复用同一份 `DesignType` 定义才调用它的比较器。无法确认身份一致时，即使名称和字段内容相同，也记为 `Modified`，不调用任一方的比较器。应用换用新注册表不会改变旧快照的比较规则。

安全交接后，多个线程可以同时正向或反向比较同一对快照。扩展作者须保证比较器支持[并发只读调用](../architecture/token-system.md#设计类型的线程安全契约)。

变更集不持有快照、值、类型实现或历史。需要前后值时请自行保留两端快照。安全交接后，多个线程可同时对同一份变更集判空、枚举和查询。全部访问结束后，可在非创建线程释放最后一份变更集。见[快照比较验收](../validation/build.md#快照比较的独立验收)。

### 只凭快照生成对照表

[ThemeSnapshotHost](../../examples/ThemeSnapshotHost/) 将准备和检查分开。[检查方](../../examples/ThemeSnapshotHost/Inspector.cpp) 的 `inspector::inspect(before, after)` 只接收两份快照，合并两端的 `tokenIds()`，用 `actualType()` 识别类型，向各自的快照取值，再用变更集标出变化。两端各有四项时，表中可以有五行：两项颜色由蓝变紫，新增宽度 2，移除时长 150 毫秒，圆角 6 不变。未变化的圆角仍在表里，但不在变更集里。

[宿主驱动](../../examples/ThemeSnapshotHost/main.cpp) 另演示有序覆盖、固定与恢复引用、调整必需项和契约拒绝。按[源码与迁移安装包步骤](../validation/build.md#独立主题检查工具)运行，无需应用对象或显示服务。
