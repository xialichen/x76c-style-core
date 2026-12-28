#ifndef X76C_STYLE_THEMEDEFINITION_H
#define X76C_STYLE_THEMEDEFINITION_H

#include <x76c/style/Diagnostic.h>
#include <x76c/style/DiagnosticArguments.h>
#include <x76c/style/Result.h>
#include <x76c/style/StyleCoreExport.h>
#include <x76c/style/TokenId.h>
#include <x76c/style/TypeRegistry.h>

#include <QByteArray>
#include <QString>
#include <QStringView>
#include <QtGlobal>
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
#include <QAnyStringView>
#include <QByteArrayView>
#include <QUtf8StringView>
#endif

#include <any>
#include <functional>
#include <initializer_list>
#include <map>
#include <memory>
#include <optional>
#include <string_view>
#include <type_traits>
#include <typeindex>
#include <utility>
#include <variant>
#include <vector>

namespace x76c::style
{
namespace ThemeDiagnostics
{
/** 应用补丁时未提供目标。严重程度为错误，无公开参数。 */
[[nodiscard]] X76C_STYLECORE_EXPORT DiagnosticId invalidPatchTarget();

/** 同一补丁中标识重复。必需参数 tokenId（QString）是冲突的完整标识。 */
[[nodiscard]] X76C_STYLECORE_EXPORT DiagnosticId patchConflict();

/** 仅在诊断为补丁冲突且标识合法时返回完整标识。 */
[[nodiscard]] X76C_STYLECORE_EXPORT std::optional<TokenId> patchConflictDetails(const Diagnostic &report);

/** 操作标识非法。必需参数 tokenId（QString）为输入原文。 */
[[nodiscard]] X76C_STYLECORE_EXPORT DiagnosticId invalidPatchToken();

/** 设置未提供定义。必需参数 tokenId（QString）为完整标识。 */
[[nodiscard]] X76C_STYLECORE_EXPORT DiagnosticId missingPatchDefinition();

/** 引用目标非法。必需参数 tokenId、referenceTarget（QString）分别为发起标识和非法目标原文。 */
[[nodiscard]] X76C_STYLECORE_EXPORT DiagnosticId invalidPatchReference();

/** 补丁操作的结构错误位置。 */
struct PatchOperationDetails
{
    QString m_tokenId;                        ///< 操作标识原文，可能非法。
    std::optional<QString> m_referenceTarget; ///< 仅引用目标非法时提供，空文本也是原文。
};

/** 读取非法操作标识、缺少定义或非法引用目标的详情。诊断标识或参数不匹配时返回空。 */
[[nodiscard]] X76C_STYLECORE_EXPORT std::optional<PatchOperationDetails> patchOperationDetails(
    const Diagnostic &report);

/** 同一份输入重复声明 Token。必需参数 tokenId（QString）是冲突的完整标识。 */
[[nodiscard]] X76C_STYLECORE_EXPORT DiagnosticId duplicateToken();
/**
 * 已选输入的失败位置。必需参数 inputIndex（quint64）为基础定义 0 或从 1 开始的层序号，
 * causeDomain、causeCode（QString）标明原失败原因的诊断域和码。
 * 本次原诊断的各参数以 cause. 加原名提供，值和类型不变，可直接按输入位置区分同码问题。
 * 字面值检查或专用合并失败另含 tokenId、namespace、localName（QString），分别为完整 Token 标识和类型标识的两个字段。
 * 构造失败时仅在原失败原因提供合法的 QString 类型 tokenId 时附带该标识；非法原文仅保留在 cause.tokenId。
 */
[[nodiscard]] X76C_STYLECORE_EXPORT DiagnosticId invalidInput();

/** 仅在诊断为重复声明且完整标识合法时，返回冲突标识的独立副本。 */
[[nodiscard]] X76C_STYLECORE_EXPORT std::optional<TokenId> duplicateTokenDetails(const Diagnostic &report);

/** 已选输入的错误位置及其原诊断的公开参数。 */
struct InvalidInputDetails
{
    quint64 m_inputIndex;                 ///< 0 为基础定义，其余为从 1 开始的层序号。
    DiagnosticId m_cause;                 ///< 原始诊断标识。
    std::optional<TokenId> m_tokenId;     ///< 能定位时提供完整 Token 标识。
    std::optional<TypeId> m_type;         ///< 字面值检查或合并时的设计类型。
    DiagnosticArguments m_causeArguments; ///< 去掉 cause. 前缀的原始参数，由对应诊断域解释。
};

/** 检查完整诊断标识和参数契约，不转换值。缺项、类型错误或标识不合法时返回空。 */
[[nodiscard]] X76C_STYLECORE_EXPORT std::optional<InvalidInputDetails> invalidInputDetails(const Diagnostic &report);

/** @brief 有效定义中的完整设计值解析失败。
 * 必需参数 tokenId、namespace、localName（QString）分别为完整 Token 标识、类型命名空间和局部名称；
 * causeDomain、causeCode（QString）为原诊断的域和码。必需参数 primary（bool）表示是否为显式失败主因。
 * 主因及其他 Error 各自附带定位；cause. 加原参数名保留该诊断的参数值和类型。
 */
[[nodiscard]] X76C_STYLECORE_EXPORT DiagnosticId invalidDesignValue();

/** 完整值解析失败的位置、主因标记和原始诊断参数。 */
struct InvalidDesignValueDetails
{
    TokenId m_tokenId;                    ///< 有效定义中的完整标识。
    TypeId m_type;                        ///< 本次用于解析的设计类型。
    DiagnosticId m_cause;                 ///< 原诊断标识。
    bool m_primary;                       ///< 是否为解析失败的显式主因。
    DiagnosticArguments m_causeArguments; ///< 保留原始名称和参数类型。
};

/** 检查完整标识与参数契约。诊断不符、缺少参数或类型错误时返回空。 */
[[nodiscard]] X76C_STYLECORE_EXPORT std::optional<InvalidDesignValueDetails> invalidDesignValueDetails(
    const Diagnostic &report);

/** @brief 有效定义所需的类型实现不可用。
 * 必需参数 tokenId、namespace、localName（QString）定位 Token 和完整类型；causeDomain、causeCode
 * （QString）为注册表查找失败的域和码。required（bool，必需）表示该项是否为本次必需项或其直接、间接依赖。
 */
[[nodiscard]] X76C_STYLECORE_EXPORT DiagnosticId unavailableType();

/** @brief 缺少类型实现的位置、查找原因及本次要求。 */
struct UnavailableTypeDetails
{
    TokenId m_tokenId;    ///< 有效定义中的完整标识。
    TypeId m_type;        ///< 缺少实现的完整类型。
    DiagnosticId m_cause; ///< 注册表的未知类型诊断标识。
    bool m_required;      ///< 本次必需项包含或依赖该字面值时为真。
};

/** @brief 校验完整诊断标识和必需参数；不符合契约时返回空。 */
[[nodiscard]] X76C_STYLECORE_EXPORT std::optional<UnavailableTypeDetails> unavailableTypeDetails(
    const Diagnostic &report);

/** @brief 主题与契约显式指定不同类型。必需参数均为 QString：tokenId 为完整 Token 标识，
 *  declaredNamespace、declaredLocalName 为声明类型，expectedNamespace、expectedLocalName 为契约类型。
 */
[[nodiscard]] X76C_STYLECORE_EXPORT DiagnosticId contractTypeConflict();

/** @brief 未经转换的双方类型标识。 */
struct ContractTypeConflictDetails
{
    TokenId m_tokenId; ///< 冲突项。
    TypeId m_declared; ///< 有效定义显式声明的类型。
    TypeId m_expected; ///< 契约要求的类型。
};

/** @brief 完整诊断标识不符或必需参数无效时返回空。 */
[[nodiscard]] X76C_STYLECORE_EXPORT std::optional<ContractTypeConflictDetails> contractTypeConflictDetails(
    const Diagnostic &report);

/** @brief 契约未声明的额外项；必需参数 tokenId（QString）为完整 Token 标识。 */
[[nodiscard]] X76C_STYLECORE_EXPORT DiagnosticId extraToken();

/** @brief 从额外项诊断读取完整标识；诊断标识不符或参数无效时返回空。 */
[[nodiscard]] X76C_STYLECORE_EXPORT std::optional<TokenId> extraTokenDetails(const Diagnostic &report);

/** @brief 有效定义使用了契约禁止的字面值。 */
[[nodiscard]] X76C_STYLECORE_EXPORT DiagnosticId literalForbidden();

/** @brief 读取违规项；标识不符或 tokenId 缺失、类型错误或非法时返回空。 */
[[nodiscard]] X76C_STYLECORE_EXPORT std::optional<TokenId> literalForbiddenDetails(const Diagnostic &report);

/** @brief 有效定义使用了契约禁止的引用。 */
[[nodiscard]] X76C_STYLECORE_EXPORT DiagnosticId referenceForbidden();

/** @brief 读取违规项；标识不符或 tokenId 缺失、类型错误或非法时返回空。 */
[[nodiscard]] X76C_STYLECORE_EXPORT std::optional<TokenId> referenceForbiddenDetails(const Diagnostic &report);

/** @brief 契约禁止该直接目标。必需参数 tokenId、referenceTarget（QString）分别为引用方和目标的完整标识。 */
[[nodiscard]] X76C_STYLECORE_EXPORT DiagnosticId referenceTargetForbidden();

/** @brief 有效定义中违反目标许可的直接引用，不包含上游或间接依赖。 */
struct ReferenceTargetForbiddenDetails
{
    TokenId m_tokenId;         ///< 直接引用方。
    TokenId m_referenceTarget; ///< 契约不允许该项直接引用的目标。
};

/** @brief 按值读取违规关系；完整诊断标识不符或必需参数缺失、类型或语法错误时返回空。 */
[[nodiscard]] X76C_STYLECORE_EXPORT std::optional<ReferenceTargetForbiddenDetails> referenceTargetForbiddenDetails(
    const Diagnostic &report);

/** @brief 标识超出契约分段数上限；必需参数为 tokenId（QString）和 maxSegments（quint64）。 */
[[nodiscard]] X76C_STYLECORE_EXPORT DiagnosticId tokenSegmentLimitExceeded();

/** @brief 契约命名约束的违规位置与限制，不表示通用标识语法错误。 */
struct TokenSegmentLimitDetails
{
    TokenId m_tokenId;     ///< 有效定义中超限的完整标识。
    quint64 m_maxSegments; ///< 契约允许的最大分段数（含）。
};

/** @brief 校验完整诊断标识及参数，标识不符、参数无效或未超限时返回空。 */
[[nodiscard]] X76C_STYLECORE_EXPORT std::optional<TokenSegmentLimitDetails> tokenSegmentLimitExceededDetails(
    const Diagnostic &report);

/** @brief 契约必需项缺少定义。必需参数 tokenId（QString）为缺失的完整 Token 标识。 */
[[nodiscard]] X76C_STYLECORE_EXPORT DiagnosticId missingContractToken();

/** @brief 从契约缺项诊断读取完整标识；诊断标识不符或参数无效时返回空。 */
[[nodiscard]] X76C_STYLECORE_EXPORT std::optional<TokenId> missingContractTokenDetails(const Diagnostic &report);

/** @brief 调用者显式要求的项缺少定义。必需参数 tokenId（QString）为缺失的完整 Token 标识。 */
[[nodiscard]] X76C_STYLECORE_EXPORT DiagnosticId missingRequiredToken();

/** @brief 从本次缺项诊断读取完整 Token 标识；诊断标识不符或参数无效时返回空。 */
[[nodiscard]] X76C_STYLECORE_EXPORT std::optional<TokenId> missingRequiredTokenDetails(const Diagnostic &report);

/** @brief 有效定义缺少直接引用目标。必需参数 tokenId、referenceTarget（QString）分别为引用方和目标的完整标识。 */
[[nodiscard]] X76C_STYLECORE_EXPORT DiagnosticId missingReferenceTarget();

/** @brief 缺失目标所在的直接引用关系。上游路径可沿本次有效定义中的引用追溯。 */
struct MissingReferenceTargetDetails
{
    TokenId m_tokenId;         ///< 有效定义中直接引用缺失目标的项。
    TokenId m_referenceTarget; ///< 在有效定义中不存在的直接目标。
};

/** @brief 按值读取断点；完整诊断标识不符或任一必需参数缺失、类型或语法错误、引用方与目标相同时返回空。 */
[[nodiscard]] X76C_STYLECORE_EXPORT std::optional<MissingReferenceTargetDetails> missingReferenceTargetDetails(
    const Diagnostic &report);

/** @brief 有效定义中的循环引用。必需参数 tokenId、referenceTarget（QString）分别为环内引用方和直接目标的完整标识。 */
[[nodiscard]] X76C_STYLECORE_EXPORT DiagnosticId referenceCycle();

/** @brief 一条环内直接引用。两个标识相同表示自引用，指向环的外部项不是成员。 */
struct ReferenceCycleDetails
{
    TokenId m_tokenId;         ///< 循环成员。
    TokenId m_referenceTarget; ///< 该成员在环内的直接引用目标。
};

/** @brief 按值读取环内引用；完整诊断标识不符或任一必需参数缺失、类型或语法错误时返回空。 */
[[nodiscard]] X76C_STYLECORE_EXPORT std::optional<ReferenceCycleDetails> referenceCycleDetails(
    const Diagnostic &report);

/** @brief 直接目标已解析，但类型不满足引用方要求。必需参数均为 QString：tokenId、referenceTarget
 *  为引用方与直接目标的完整标识，expectedNamespace、expectedLocalName 为要求的类型命名空间和本地名。
 */
[[nodiscard]] X76C_STYLECORE_EXPORT DiagnosticId referenceTypeMismatch();

/** @brief 未满足的直接引用类型要求；上游路径可沿本次有效定义追溯。 */
struct ReferenceTypeMismatchDetails
{
    TokenId m_tokenId;         ///< 提出类型要求的引用方。
    TokenId m_referenceTarget; ///< 已解析的直接目标，不跳过中间引用。
    TypeId m_expected;         ///< 引用方声明或契约要求的完整设计类型。
};

/** @brief 按值读取详情；完整诊断标识不符、参数缺失、类型或标识无效、引用方与目标相同时返回空。 */
[[nodiscard]] X76C_STYLECORE_EXPORT std::optional<ReferenceTypeMismatchDetails> referenceTypeMismatchDetails(
    const Diagnostic &report);

/** @brief 仅用于识别早期准备结果中不支持的表达式。必需参数 tokenId（QString）为有效定义中的完整标识。 */
[[nodiscard]] X76C_STYLECORE_EXPORT DiagnosticId unsupportedExpression();

/** @brief 从准备阶段不支持的表达式诊断取得完整标识；标识不符或参数无效时返回空。 */
[[nodiscard]] X76C_STYLECORE_EXPORT std::optional<TokenId> unsupportedExpressionDetails(const Diagnostic &report);
} // namespace ThemeDiagnostics

namespace detail
{
template <typename T>
inline constexpr bool IS_BORROWED_LITERAL =
    std::is_pointer_v<T> || std::is_same_v<T, QStringView> || std::is_same_v<T, QLatin1String>
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    || std::is_same_v<T, QByteArrayView> || std::is_same_v<T, QAnyStringView> || std::is_same_v<T, QUtf8StringView>;
#else
    || std::is_same_v<T, QStringRef>;
#endif

template <typename Char, typename Traits>
inline constexpr bool IS_BORROWED_LITERAL<std::basic_string_view<Char, Traits>> = true;
template <typename T> inline constexpr bool IS_BORROWED_LITERAL<std::reference_wrapper<T>> = true;
template <typename T> inline constexpr bool IS_BORROWED_LITERAL<std::initializer_list<T>> = true;
} // namespace detail

/** 单项原始定义，不查注册表，不解析设计值。 */
class TokenDefinition final
{
public:
    /**
     * 按原生类型复制字面值，不要求注册 Qt 元类型。直接传入的 QString 和 QByteArray 按长度独立复制。
     * 请传入拥有数据的值，不传指针或视图。自定义类型须提供稳定的值复制，提供者负责嵌套数据的所有权，
     * 包括以 fromRawData 构造的成员；核心不递归复制外部缓冲区。复制异常原样传播。
     */
    template <typename T,
              std::enable_if_t<std::is_same_v<T, std::decay_t<T>> && std::is_copy_constructible_v<T> &&
                                   !detail::IS_BORROWED_LITERAL<T>,
                               int> = 0>
    [[nodiscard]] static TokenDefinition literal(const T &value, std::optional<TypeId> type = {})
    {
        return TokenDefinition(detail::copyLiteral(value), type);
    }

    /** 保留直接引用目标，不要求目标已存在，也不检查引用链。 */
    [[nodiscard]] static TokenDefinition reference(const TokenId &target, std::optional<TypeId> type = {})
    {
        return TokenDefinition(target, type);
    }

    /** 返回引用的完整目标标识；字面值返回空，即使其原生类型是 TokenId。 */
    [[nodiscard]] std::optional<TokenId> referenceTarget() const
    {
        if (const TokenId *target = std::get_if<TokenId>(&m_expression))
        {
            return *target;
        }
        return std::nullopt;
    }

    /** 只返回该项自身的显式设计类型标识。 */
    [[nodiscard]] std::optional<TypeId> declaredType() const
    {
        return m_type;
    }

    /** 返回字面值的原生 C++ 存储类型；引用返回空。 */
    [[nodiscard]] std::optional<std::type_index> storageType() const noexcept
    {
        if (const Literal *literal = literalPayload())
        {
            return (*literal)->type();
        }
        return std::nullopt;
    }

    /** 仅在原生存储类型匹配时复制原始数据，不进行转换。复制异常原样传播。 */
    template <typename T> [[nodiscard]] std::optional<T> literalValue() const
    {
        const Literal *literal = literalPayload();
        if (!literal)
        {
            return std::nullopt;
        }
        // 扩展的复制构造可能重入并替换当前定义。
        const Literal owner = *literal;
        if (const T *value = std::any_cast<T>(owner.get()))
        {
            return std::optional<T>(std::in_place, *value);
        }
        return std::nullopt;
    }

    /** 共享只读数据，移动也保留源定义。 */
    TokenDefinition(const TokenDefinition &) = default;
    /** 整体替换定义。 */
    TokenDefinition &operator=(const TokenDefinition &) = default;

private:
    friend class ThemePreparation;
    friend class DesignType;
    friend class ThemeDefinition;

    bool sameRawDefinition(const TokenDefinition &other) const;

    using Literal = std::shared_ptr<const std::any>;
    using Expression = std::variant<Literal, TokenId>;

    const Literal *literalPayload() const noexcept
    {
        return std::get_if<Literal>(&m_expression);
    }

    TokenDefinition(const Expression &expression, const std::optional<TypeId> &type)
        : m_type(type), m_expression(expression)
    {
    }

    std::optional<TypeId> m_type;
    Expression m_expression;
};

/** 补丁成功应用后，指定目标的修改情况。 */
enum class PatchChange
{
    Changed,  ///< 已新增、替换或移除定义，包括无法确认相等时的替换。
    Unchanged ///< 目标无修改。
};

/** 内存中的主题定义，可以为空或仅包含部分 Token。 */
class ThemeDefinition final
{
public:
    /** 一条完整标识及其原始定义。 */
    using Entry = std::pair<TokenId, TokenDefinition>;

    /** 从原始声明序列创建，不添加默认项。重复标识拒绝整份输入并报告 ThemeDiagnostics::duplicateToken()。 */
    [[nodiscard]] static X76C_STYLECORE_EXPORT Result<ThemeDefinition> create(const std::vector<Entry> &entries);

    /** 按区分大小写的完整标识读取独立副本，缺项时返回空。 */
    [[nodiscard]] X76C_STYLECORE_EXPORT std::optional<TokenDefinition> find(const TokenId &id) const;

private:
    friend class EffectiveThemeDefinition;
    friend class ThemePatch;

    using PatchOperations = std::map<TokenId, std::optional<TokenDefinition>>;

    ThemeDefinition() = default;
    Result<PatchChange> applyPatch(const PatchOperations &operations);
    std::map<TokenId, TokenDefinition> m_entries;
};

/** 主题层与主题定义使用同一种原始数据模型，每份输入独立创建。 */
using ThemeLayer = ThemeDefinition;

/** 不绑定目标的主题补丁，可复制并重复应用。 */
class ThemePatch final
{
public:
    /**
     * 合为一份补丁，空序列表示显式空补丁。按完整标识检查冲突，不按先后覆盖。
     * 保留各输入的结构错误或冲突，统一由 apply() 报告，不交付部分修改。
     */
    [[nodiscard]] static X76C_STYLECORE_EXPORT ThemePatch batch(const std::vector<ThemePatch> &patches);

    /** 复制或移动均保留源补丁。 */
    ThemePatch(const ThemePatch &) = default;
    /** 整体替换补丁。 */
    ThemePatch &operator=(const ThemePatch &) = default;

    /** 保存完整的新定义，不解析引用或校验字面值。 */
    [[nodiscard]] static ThemePatch set(const TokenId &id, const TokenDefinition &definition)
    {
        return ThemePatch(id, definition);
    }

    /** 按完整文本检查操作标识，缺少定义也视为错误而非移除。失败原因由 apply() 报告。 */
    [[nodiscard]] static X76C_STYLECORE_EXPORT ThemePatch set(const QString &id,
                                                              const std::optional<TokenDefinition> &definition);
    static ThemePatch set(const char *, const std::optional<TokenDefinition> &) = delete;

    /** 设置直接引用，按完整文本检查引用目标标识，不要求已有对应定义。 */
    [[nodiscard]] static X76C_STYLECORE_EXPORT ThemePatch setReference(const TokenId &id,
                                                                       const QString &target,
                                                                       std::optional<TypeId> type = {});
    static ThemePatch setReference(const TokenId &, const char *, std::optional<TypeId> = {}) = delete;

    /** 按完整文本检查待移除的标识，非法时不能按缺项处理。 */
    [[nodiscard]] static X76C_STYLECORE_EXPORT ThemePatch remove(const QString &id);
    static ThemePatch remove(const char *) = delete;

    /** 仅移除目标中的指定项，缺项时成功且无修改。 */
    [[nodiscard]] static ThemePatch remove(const TokenId &id)
    {
        return ThemePatch(id, std::nullopt);
    }

    /**
     * 仅在调用期间借用可独占修改的主题定义或层。空指针返回 ThemeDiagnostics::invalidPatchTarget()。
     * 结构错误或重复操作使整份补丁失败。成功时若任一项新增、替换或移除则返回 Changed；
     * 空补丁、全部移除缺项或设置能确认相同的原始定义均返回 Unchanged。
     * 按完整标识比较表达方式、可选的完整类型声明和引用目标或字面值的原生类型及内容。
     * 不解析引用，不校验设计值，不继承旧字段或调用合并策略。不能确认相等时保留新定义。
     * 支持原生整数、浮点数、QString、QByteArray（区分 null 与非 null 空值）、TokenId、
     * Color、Dimension、Duration、BinaryInput 和内置颜色输入。浮点数区分正负零，NaN 不判相等。
     * QJsonObject、QJsonArray 和 QJsonValue 按字段名、数组顺序及 Qt 保留的值类型和内容逐项比较，不依赖设计类型实现。
     * 不调用扩展载荷的相等运算符或设计值比较器；未支持的原生类型按 Changed 处理。
     * 失败或异常时目标不变，异常原样传播。
     */
    [[nodiscard]] X76C_STYLECORE_EXPORT Result<PatchChange> apply(ThemeDefinition *target) const;

private:
    using Operations = ThemeDefinition::PatchOperations;

    ThemePatch(const TokenId &id, const std::optional<TokenDefinition> &definition)
        : m_operations(Result<Operations>::success({{id, definition}}))
    {
    }

    static ThemePatch invalidToken(const QString &id, const Result<TokenId> &parsed);

    explicit ThemePatch(const Result<Operations> &operations) : m_operations(operations) {}

    Result<Operations> m_operations;
};

/** 组合后实际采用的只读定义，保留原始表达，不代表已通过解析和契约校验。 */
class EffectiveThemeDefinition final
{
public:
    /**
     * 在显式基础定义上按顺序叠加所选层，同名项以后层的完整定义为准。允许空输入，不添加默认项。
     * 采用内置注册表。先逐份检查显式声明已知类型的字面值，全部通过才组合；未知类型、引用和
     * 未声明类型的值按原样保留。不求值引用，不检查契约。内置类型均无专用合并策略。
     * 失败不返回部分定义。保留原诊断，每处失败另报 ThemeDiagnostics::invalidInput()。
     */
    [[nodiscard]] static X76C_STYLECORE_EXPORT Result<EffectiveThemeDefinition> compose(
        const ThemeDefinition &base, const std::vector<std::reference_wrapper<const ThemeLayer>> &layers = {});

    /**
     * 使用指定注册表，先按 DesignType::validateLiteral() 逐份检查。覆盖默认整体替换；仅当当前下层和
     * 新上层均为字面值、各自显式声明同一身份的已知类型且该类型有专用策略时，才调用 mergeCustom()。
     * 策略产物按原始字面值保留声明并参与后续覆盖，不要求已是完整设计值。契约不参与组合。
     * 保留成功及失败诊断；策略失败立即停止，按新上层索引报告 ThemeDiagnostics::invalidInput()，
     * 不回退、不交付部分定义。调用扩展前保留本次输入与注册表，不改写原输入，回调异常原样传播。
     */
    [[nodiscard]] static X76C_STYLECORE_EXPORT Result<EffectiveThemeDefinition> compose(
        const ThemeDefinition &base,
        const std::vector<std::reference_wrapper<const ThemeLayer>> &layers,
        TypeRegistry registry);

    /** 直接传入各份创建结果，默认使用内置注册表。保留构造诊断；构造失败仍检查其余输入，但不组合。成功时沿用上述合并规则。 */
    [[nodiscard]] static X76C_STYLECORE_EXPORT Result<EffectiveThemeDefinition> compose(
        const Result<ThemeDefinition> &base,
        const std::vector<Result<ThemeLayer>> &layers = {},
        TypeRegistry registry = {});

    /**
     * 直接提交声明批次。即使某层声明重复，仍用原始输入检查该层内可独立判断的字面值。
     * 不交付部分定义；其余规则与 compose() 相同。
     */
    [[nodiscard]] static X76C_STYLECORE_EXPORT Result<EffectiveThemeDefinition> composeDeclarations(
        std::vector<ThemeDefinition::Entry> base,
        std::vector<std::vector<ThemeLayer::Entry>> layers = {},
        TypeRegistry registry = {});

    /** 按区分大小写的完整标识读取原始定义副本，缺项时返回空，不求值引用。 */
    [[nodiscard]] std::optional<TokenDefinition> find(const TokenId &id) const
    {
        return m_definition->find(id);
    }

    /** 共享只读结果，移动也保留源值。 */
    EffectiveThemeDefinition(const EffectiveThemeDefinition &) = default;
    /** 整体替换为另一份组合结果。 */
    EffectiveThemeDefinition &operator=(const EffectiveThemeDefinition &) = default;

private:
    friend class ThemePreparation;
    enum class MergeFailure
    {
        Stop,
        CollectIndependent
    };
    static Result<EffectiveThemeDefinition> composeSelected(
        const ThemeDefinition &base,
        const std::vector<std::reference_wrapper<const ThemeLayer>> &layers,
        const TypeRegistry &registry,
        MergeFailure policy);
    static Result<EffectiveThemeDefinition> composeEntries(const std::vector<ThemeDefinition::Entry> &base,
                                                           const std::vector<std::vector<ThemeLayer::Entry>> &layers,
                                                           const TypeRegistry &registry,
                                                           MergeFailure policy);
    static Result<EffectiveThemeDefinition> composeInputs(const Result<ThemeDefinition> &base,
                                                          const std::vector<Result<ThemeLayer>> &layers,
                                                          const TypeRegistry &registry,
                                                          MergeFailure policy);

    const std::map<TokenId, TokenDefinition> &entries() const
    {
        return m_definition->m_entries;
    }

    explicit EffectiveThemeDefinition(std::shared_ptr<const ThemeDefinition> definition)
        : m_definition(std::move(definition))
    {
    }

    std::shared_ptr<const ThemeDefinition> m_definition;
};
} // namespace x76c::style
#endif // X76C_STYLE_THEMEDEFINITION_H
