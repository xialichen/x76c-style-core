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
        Rejected,             ///< 未取得合格实例；原有实例不改变归属。
        Cancelled,            ///< 合格实例尚未被接管；仍由原持有者处置。
        InitializationFailed, ///< 代理已接管合格实例，初始化失败，未向外部交付候选。
        Delivered             ///< 已取得合格实例，代理已接管，调用者已取得候选。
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
        return m_stage == Stage::InitializationFailed || delivered();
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

inline DiagnosticId missingTransferAuthority()
{
    return identifier(QStringLiteral("MissingTransferAuthority"));
}

inline DiagnosticId borrowOnly()
{
    return identifier(QStringLiteral("BorrowOnly"));
}

inline DiagnosticId handoffCancelled()
{
    return identifier(QStringLiteral("HandoffCancelled"));
}

inline DiagnosticId initializationFailed()
{
    return identifier(QStringLiteral("InitializationFailed"));
}

inline DiagnosticId missingBadgeSource()
{
    return identifier(QStringLiteral("MissingBadgeSource"));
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

inline BaseDelivery rejectTransfer()
{
    return rejectBase(BaseDiagnostics::transferRejected(), QStringLiteral("Cannot take ownership of the base style."));
}

/** @brief 本次交接在全部条件通过后是否继续，不跳过先决检查。 */
enum class Handoff
{
    Proceed,
    Cancel
};

/** @brief GUI 线程中由有权转交者显式移交。拒绝时不消耗传入句柄，接管后不自动返还。 */
template <typename Base>
[[nodiscard]] BaseDelivery deliverBase(std::unique_ptr<Base> &&base, Handoff handoff = Handoff::Proceed)
{
    if (!base)
    {
        return rejectBase(BaseDiagnostics::missingBase(), QStringLiteral("An explicit base style is required."));
    }
    if (handoff == Handoff::Cancel)
    {
        if (!OutlineStyle::canAccept(base.get()))
        {
            return rejectTransfer();
        }
        return {DeliveryReport(DeliveryReport::Stage::Cancelled,
                               Diagnostic::create(BaseDiagnostics::handoffCancelled(),
                                                  DiagnosticSeverity::Error,
                                                  QStringLiteral("Handoff stopped before the proxy took ownership."))
                                   .value()),
                {}};
    }
    std::unique_ptr<OutlineStyle> candidate = OutlineStyle::create(std::move(base));
    if (!candidate)
    {
        return rejectTransfer();
    }
    return {DeliveryReport(DeliveryReport::Stage::Delivered), std::move(candidate)};
}

/** @brief 来源告知的访问约定，不替代真实的独占转交。 */
enum class TransferClaim
{
    Unspecified,
    BorrowOnly,
    Transferable
};

/** @brief 仅 GUI 线程。只有引用时可核对归属，但无论如何声明都不能凭引用接管。
 *  retained 是宿主确认仍由资源持有者处置的对象；不从借用指针构造所有权。
 */
[[nodiscard]] inline BaseDelivery offerReference(const QStyle &instance,
                                                 TransferClaim claim,
                                                 const QStyle *retained = nullptr)
{
    QString owner;
    switch (OutlineStyle::knownOwner(instance))
    {
        case OutlineStyle::Owner::Application:
            owner = QStringLiteral("application");
            break;
        case OutlineStyle::Owner::Proxy:
            owner = QStringLiteral("proxy");
            break;
        case OutlineStyle::Owner::Parent:
            owner = QStringLiteral("parent");
            break;
        case OutlineStyle::Owner::Unconfirmed:
            if (retained != &instance)
            {
                if (claim == TransferClaim::BorrowOnly)
                {
                    return rejectBase(BaseDiagnostics::borrowOnly(), QStringLiteral("The style may only be borrowed."));
                }
                return rejectBase(BaseDiagnostics::missingTransferAuthority(),
                                  QStringLiteral("A reference cannot transfer ownership."));
            }
            owner = QStringLiteral("resource");
            break;
    }
    const DiagnosticArgumentsCreationResult details = DiagnosticArguments::create(
        {{QStringLiteral("owner"), owner}, {QStringLiteral("claimed"), claim == TransferClaim::Transferable}});
    return rejectBase(BaseDiagnostics::ownershipConflict(),
                      QStringLiteral("The style already has an owner."),
                      *details.valueOrNull());
}

} // namespace x76c::style::examples
#endif // X76C_STYLE_EXAMPLES_BASEDELIVERY_H
