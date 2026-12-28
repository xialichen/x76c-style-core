#ifndef X76C_STYLE_THEMEPREPARATION_H
#define X76C_STYLE_THEMEPREPARATION_H

#include <x76c/style/Diagnostic.h>
#include <x76c/style/Result.h>
#include <x76c/style/StyleCoreExport.h>
#include <x76c/style/ThemeDefinition.h>
#include <x76c/style/ThemeSnapshot.h>
#include <x76c/style/TokenId.h>
#include <x76c/style/TypeRegistry.h>

#include <QVector>

#include <functional>
#include <optional>
#include <set>
#include <vector>

namespace x76c::style
{
/** @brief 一次准备的独立结果，产物和诊断均可按值保留。 */
class ThemePreparationResult final
{
public:
    /** @brief 仅在已生成候选快照时成功，不依据诊断判断。 */
    [[nodiscard]] bool succeeded() const noexcept
    {
        return m_snapshot.has_value();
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

    /** @brief 本次各阶段的诊断，不保证顺序。 */
    [[nodiscard]] QVector<Diagnostic> diagnostics() const
    {
        return m_diagnostics;
    }

private:
    friend class ThemePreparation;
    ThemePreparationResult() = default;
    std::optional<EffectiveThemeDefinition> m_definition;
    std::optional<ThemeSnapshot> m_snapshot;
    QVector<Diagnostic> m_diagnostics;
};

/** @brief 仅作用于本次准备的选项，不改变输入或后续准备。 */
struct ThemePreparationOptions
{
    std::set<TokenId> m_requiredTokens; ///< 显式要求取得可用值的 Token，默认无要求，不裁剪快照。
};

/** @brief 独立准备内存主题，不检查契约兼容性，不改变输入或生效状态。
 *  支持原生字面值和已注册类型的完整字面值，不解析引用。注册类型回调抛出的异常原样传播。
 *  未知类型保留原定义并报告不可用，不进入快照。必需项缺失或不可用、已知类型的值非法均导致准备失败。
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
    static ThemePreparationResult finish(const Result<EffectiveThemeDefinition> &composed,
                                         const TypeRegistry &registry,
                                         const ThemePreparationOptions &options);
    ThemePreparation() = delete;
};
} // namespace x76c::style
#endif // X76C_STYLE_THEMEPREPARATION_H
