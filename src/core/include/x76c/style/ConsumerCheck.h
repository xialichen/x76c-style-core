#ifndef X76C_STYLE_CONSUMERCHECK_H
#define X76C_STYLE_CONSUMERCHECK_H

#include <x76c/style/Diagnostic.h>
#include <x76c/style/StyleCoreExport.h>
#include <x76c/style/TokenId.h>
#include <x76c/style/TypeRegistry.h>

#include <QVector>

#include <map>
#include <optional>
#include <typeindex>
#include <variant>
#include <vector>

namespace x76c::style
{
class ThemeSnapshot;

/** @brief 消费者本次要求可用的 Token 及其预期设计类型，不修改共享契约。 */
struct ConsumerRequirement final
{
    TokenId m_token;       ///< 完整标识。
    DesignType m_expected; ///< 按类型身份严格匹配，不按名称推断。
};

/** @brief x76c.style.consumer 域。必含 QString 参数 tokenId（完整标识）、
 * expectedNamespace 和 expectedLocalName（预期设计类型的命名空间及局部名称）。
 */
namespace ConsumerDiagnostics
{
/** @brief MissingValue：快照没有可用值，不推测原因或实际类型。 */
[[nodiscard]] X76C_STYLECORE_EXPORT DiagnosticId missingValue();

/** @brief TypeMismatch：有值但类型身份不匹配。实际为设计值时必含 QString 参数
 * actualNamespace 和 actualLocalName；即使与预期同名也不代表身份相同。
 * 原生值改含 QString 参数 actualNativeType：int、double 或 other（其他原生类型）。
 * 用 ConsumerCheck::actualNativeType() 核对精确身份，不以编译器的类型名作为契约。
 */
[[nodiscard]] X76C_STYLECORE_EXPORT DiagnosticId typeMismatch();

/** @brief 无可用值的局部要求，不推断原始定义或实际类型。 */
struct MissingValueDetails
{
    TokenId m_token;
    TypeId m_expected;
};

/** @brief 校验完整标识和参数契约，读取缺值详情。契约不符时返回空。 */
[[nodiscard]] X76C_STYLECORE_EXPORT std::optional<MissingValueDetails> missingValueDetails(const Diagnostic &report);

/** @brief 原生类型的稳定诊断分类，精确身份见 ConsumerCheck::actualNativeType()。 */
enum class NativeType
{
    Int,
    Double,
    Other
};

/** @brief 设计类型不符，实际值按设计类型标识或原生类型分类报告。 */
struct TypeMismatchDetails
{
    TokenId m_token;
    TypeId m_expected;
    std::variant<TypeId, NativeType> m_actual;
};

/** @brief 校验完整标识和参数契约。实际类型分支缺失、冲突或参数无效时返回空。 */
[[nodiscard]] X76C_STYLECORE_EXPORT std::optional<TypeMismatchDetails> typeMismatchDetails(const Diagnostic &report);
} // namespace ConsumerDiagnostics

/** @brief 一次消费者局部要求检查的只读结论，不代表消费者已采用此状态。 */
class ConsumerCheck final
{
public:
    /** @brief 逐项检查全部显式要求，报告每个可独立确认的问题。不解释其他值，不改变快照或运行时。 */
    [[nodiscard]] static X76C_STYLECORE_EXPORT ConsumerCheck
    evaluate(const ThemeSnapshot &snapshot, const std::vector<ConsumerRequirement> &requirements);

    /** @brief 是否满足全部要求，空要求始终满足。 */
    [[nodiscard]] bool satisfied() const noexcept
    {
        return m_diagnostics.isEmpty();
    }

    /** @brief 按诊断中的完整标识查询发生错型的原生类型。无此问题时返回空。
     *  不保留原生值或快照；调用者须确保相关类型实现至少在使用类型身份期间有效。
     */
    [[nodiscard]] std::optional<std::type_index> actualNativeType(const TokenId &token) const
    {
        const auto position = m_nativeTypes.find(token);
        if (position == m_nativeTypes.end())
        {
            return std::nullopt;
        }
        return position->second;
    }

    /** @brief 返回独立的诊断集合，顺序不保证。 */
    [[nodiscard]] QVector<Diagnostic> diagnostics() const
    {
        return m_diagnostics;
    }

private:
    ConsumerCheck() = default;
    void reportProblem(const ThemeSnapshot &snapshot, const ConsumerRequirement &requirement);

    QVector<Diagnostic> m_diagnostics;
    std::map<TokenId, std::type_index> m_nativeTypes;
};
} // namespace x76c::style
#endif // X76C_STYLE_CONSUMERCHECK_H
