#ifndef X76C_STYLE_THEMEPREPARATION_H
#define X76C_STYLE_THEMEPREPARATION_H

#include <x76c/style/Diagnostic.h>
#include <x76c/style/Result.h>
#include <x76c/style/StyleCoreExport.h>
#include <x76c/style/ThemeDefinition.h>
#include <x76c/style/ThemeSnapshot.h>
#include <x76c/style/TokenId.h>
#include <x76c/style/TypeRegistry.h>

#include <QString>
#include <QVector>
#include <QtGlobal>

#include <functional>
#include <map>
#include <optional>
#include <set>
#include <vector>

namespace x76c::style
{
/** @brief 按有效定义中契约未声明的项执行，不受调用者追加要求影响。 */
enum class ExtraTokenPolicy
{
    Allow, ///< 允许且不警告。
    Warn,  ///< 允许并逐项警告。
    Reject ///< 存在额外项即不兼容。
};

/** @brief 按完整 Token 标识声明契约要求；未列出的项默认允许提供。 */
struct TokenContract
{
    /** @brief 有效定义的表达许可，默认不限制。仅检查当前直接引用，不限制间接依赖。
     *  各许可集与本项及所属层的其他许可取交集。未设置的集合不限，显式空集拒绝所有直接目标。
     */
    struct Permissions
    {
        bool m_allowLiteral = true;   ///< 是否允许字面值。
        bool m_allowReference = true; ///< 是否允许引用。
        /** @brief 允许直接引用的完整 Token 标识。 */
        std::optional<std::set<TokenId>> m_allowedTargets = {};

        /** @brief 允许直接引用的契约分层名；设置后，未声明或未分层的目标不匹配。 */
        std::optional<std::set<QString>> m_allowedTargetLayers = {};
    };

    /** @brief 未指定类型时沿用主题声明或原生值；可选只允许省略，不豁免校验。 */
    struct Item
    {
        std::optional<TypeId> m_type;        ///< 要求的完整设计类型标识。
        bool m_required = false;             ///< 是否必须提供可用值。
        Permissions m_permissions = {};      ///< 本项的表达许可。
        std::optional<QString> m_layer = {}; ///< 自定义设计分层名称，与主题层覆盖顺序无关。
    };

    std::map<TokenId, Item> m_items;                               ///< 独立持有的各项声明。
    ExtraTokenPolicy m_extraTokenPolicy = ExtraTokenPolicy::Allow; ///< 额外 Token 策略。

    /** @brief 有效定义中每个标识的分段数上限（含）；缺省不限，零仅允许空定义。 */
    std::optional<quint64> m_maxTokenSegments = {};

    /** @brief 按层名精确匹配，未分层或未匹配时不追加限制；本项与所属层都允许才可使用。 */
    std::map<QString, Permissions> m_layerPermissions = {};
};

/** @brief 仅反映指定契约，不包含调用者追加的要求。 */
enum class ContractCompatibility
{
    NotProvided,  ///< 未提供契约。
    Compatible,   ///< 契约要求均满足。
    Incompatible, ///< 已确认违反契约。
    Undetermined  ///< 其他错误阻止完成检查，且未确认违规。
};

/** @brief 一次准备的独立结果，产物和诊断均可按值保留。 */
class ThemePreparationResult final
{
public:
    /** @brief 仅在已生成候选快照时成功，不依据诊断判断。 */
    [[nodiscard]] bool succeeded() const noexcept
    {
        return m_snapshot.has_value();
    }

    /** @brief 与准备成败独立读取；兼容时仍可能没有快照。 */
    [[nodiscard]] ContractCompatibility compatibility() const noexcept
    {
        return m_compatibility;
    }

    /** @brief 仅在组合完整时提供有效主题定义。 */
    [[nodiscard]] std::optional<EffectiveThemeDefinition> definition() const
    {
        return m_definition;
    }

    /** @brief 失败时无快照，区别于成功的空快照。 */
    [[nodiscard]] std::optional<ThemeSnapshot> snapshot() const
    {
        return m_snapshot;
    }

    /** @brief 本次各阶段能独立确认的错误和警告，不保证顺序。
     *  同一诊断标识可能对应多个问题，应逐条读取详情，不按标识去重。
     *  组合未完成时不根据部分定义推断最终引用关系。
     */
    [[nodiscard]] QVector<Diagnostic> diagnostics() const
    {
        return m_diagnostics;
    }

private:
    friend class ThemePreparation;
    ThemePreparationResult() = default;
    ContractCompatibility m_compatibility = ContractCompatibility::NotProvided;
    std::optional<EffectiveThemeDefinition> m_definition;
    std::optional<ThemeSnapshot> m_snapshot;
    QVector<Diagnostic> m_diagnostics;
};

/** @brief 仅作用于本次准备的选项，不改变输入或后续准备。 */
struct ThemePreparationOptions
{
    std::set<TokenId> m_requiredTokens;           ///< 显式要求取得可用值的 Token，默认无要求，不裁剪快照。
    std::optional<TokenContract> m_contract = {}; ///< 可选契约，显式空契约仍参与判断。
};

/** @brief 独立准备内存主题，按本次契约和追加要求检查，不改变输入或生效状态。
 *  仅在完整组合后按契约补足字面值的解析类型，不改写声明。显式类型冲突时不作转换。
 *  契约必需项与本次显式要求取并集。调用者单独要求的项不可用不代表契约不兼容。
 *  直接和多级引用沿用目标已解析的原生值或设计值，保留实际类型和有效定义中的原引用。
 *  违反直接目标许可时不兼容，用 ThemeDiagnostics::referenceTargetForbiddenDetails() 读取双方。
 *  引用方的类型要求只检查结果，不重新解析目标。目标缺失、存在环或类型不符时不交付快照。
 *  目标已解析但不满足引用方类型要求时，用 ThemeDiagnostics::referenceTypeMismatchDetails() 读取详情。
 *  已确认违反契约类型要求时为不兼容；目标没有解析值时不推断类型不匹配。
 *  循环诊断标出环内各直接引用；外部依赖路径可沿本次有效定义追溯。
 *  注册类型回调抛出的异常原样传播。
 *  仅缺少类型实现时保留原定义并报告不可用，快照排除该项及其全部引用方。
 *  本次必需项包含或依赖该项、必需项缺失、已知类型的值非法均导致准备失败。
 */
class ThemePreparation final
{
public:
    /** @brief 仅按给定顺序组合所选层，使用本次注册环境。 */
    [[nodiscard]] static X76C_STYLECORE_EXPORT ThemePreparationResult
    prepare(const ThemeDefinition &base,
            const std::vector<std::reference_wrapper<const ThemeLayer>> &layers = {},
            TypeRegistry registry = {},
            ThemePreparationOptions options = {});

    /** @brief 从尚未去重的原始声明准备；即使某份输入失败，仍检查其他独立输入。 */
    [[nodiscard]] static X76C_STYLECORE_EXPORT ThemePreparationResult
    prepareDeclarations(std::vector<ThemeDefinition::Entry> base,
                        std::vector<std::vector<ThemeLayer::Entry>> layers = {},
                        TypeRegistry registry = {},
                        ThemePreparationOptions options = {});

private:
    struct Resolution;
    static ThemePreparationResult finish(const Result<EffectiveThemeDefinition> &composed,
                                         const TypeRegistry &registry,
                                         const ThemePreparationOptions &options);
    ThemePreparation() = delete;
};
} // namespace x76c::style
#endif // X76C_STYLE_THEMEPREPARATION_H
