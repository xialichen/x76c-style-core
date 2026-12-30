#ifndef X76C_STYLE_EXAMPLES_BASEDELIVERY_H
#define X76C_STYLE_EXAMPLES_BASEDELIVERY_H

#include "OutlineStyle.h"
#include <QStyle>
#include <x76c/style/DiagnosticArguments.h>

#include <QString>
#include <memory>
#include <optional>
#include <utility>
#include <x76c/style/Diagnostic.h>

namespace x76c::style::examples
{
/** @brief 一次交接结束时的事实。独立于候选的当前寿命、安装权限和首绘条件。 */
class DeliveryReport final
{
public:
    enum class Stage
    {
        Rejected, ///< 未取得合格实例；原有实例不改变归属。
        Delivered ///< 已取得合格实例，代理已接管，调用者已取得候选。
    };

    explicit DeliveryReport(Stage stage, std::optional<Diagnostic> diagnostic = {})
        : m_stage(stage), m_diagnostic(std::move(diagnostic))
    {
    }

    [[nodiscard]] bool qualified() const noexcept
    {
        return m_stage != Stage::Rejected;
    }

    [[nodiscard]] bool accepted() const noexcept
    {
        return delivered();
    }

    [[nodiscard]] bool delivered() const noexcept
    {
        return m_stage == Stage::Delivered;
    }

    [[nodiscard]] std::optional<Diagnostic> diagnostic() const
    {
        return m_diagnostic;
    }

private:
    Stage m_stage;
    std::optional<Diagnostic> m_diagnostic;
};

/** @brief 只有候选是独占资源。可以复制报告，在候选移动或销毁后核对交接事实。 */
struct BaseDelivery final
{
    DeliveryReport m_report;
    std::unique_ptr<OutlineStyle> m_candidate;
};

namespace BaseDiagnostics
{
inline DiagnosticId identifier(const QString &code)
{
    return DiagnosticId::create(QStringLiteral("x76c.example.outline"), code).value();
}

inline DiagnosticId missingBase()
{
    return identifier(QStringLiteral("MissingBase"));
}

inline DiagnosticId transferRejected()
{
    return identifier(QStringLiteral("TransferRejected"));
}

inline DiagnosticId ownershipConflict()
{
    return identifier(QStringLiteral("OwnershipConflict"));
}

} // namespace BaseDiagnostics

inline BaseDelivery rejectBase(const DiagnosticId &id,
                               const QString &message,
                               const DiagnosticArguments &arguments = {})
{
    return {DeliveryReport(DeliveryReport::Stage::Rejected,
                           Diagnostic::create(id, DiagnosticSeverity::Error, message, arguments).value()),
            {}};
}

/** @brief GUI 线程中由有权转交者显式移交。拒绝时不消耗传入句柄，接管后不自动返还。 */
template <typename Base> [[nodiscard]] BaseDelivery deliverBase(std::unique_ptr<Base> &&base)
{
    if (!base)
    {
        return rejectBase(BaseDiagnostics::missingBase(), QStringLiteral("An explicit base style is required."));
    }
    std::unique_ptr<OutlineStyle> candidate = OutlineStyle::create(std::move(base));
    if (!candidate)
    {
        return rejectBase(BaseDiagnostics::transferRejected(),
                          QStringLiteral("Cannot take ownership of the base style."));
    }
    return {DeliveryReport(DeliveryReport::Stage::Delivered), std::move(candidate)};
}
enum class TransferClaim
{
    Unspecified,
    Transferable
};

/** @brief 仅 GUI 线程。只有引用时可核对归属，但无论如何声明都不能凭引用接管。
 *  retained 是宿主确认仍由资源持有者处置的对象；不从借用指针构造所有权。
 */
[[nodiscard]] inline BaseDelivery offerReference(const QStyle &instance,
                                                 TransferClaim claim,
                                                 const QStyle *retained = nullptr)
{
    QString owner = OutlineStyle::knownOwner(instance);
    if (owner.isEmpty() && retained == &instance)
    {
        owner = QStringLiteral("resource");
    }
    if (!owner.isEmpty())
    {
        const DiagnosticArgumentsCreationResult details = DiagnosticArguments::create(
            {{QStringLiteral("owner"), owner}, {QStringLiteral("claimed"), claim == TransferClaim::Transferable}});
        return rejectBase(BaseDiagnostics::ownershipConflict(),
                          QStringLiteral("The style already has an owner."),
                          *details.valueOrNull());
    }
    return rejectBase(BaseDiagnostics::transferRejected(), QStringLiteral("A reference cannot transfer ownership."));
}

} // namespace x76c::style::examples
#endif // X76C_STYLE_EXAMPLES_BASEDELIVERY_H
