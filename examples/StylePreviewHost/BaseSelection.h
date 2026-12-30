#ifndef X76C_STYLE_EXAMPLES_BASESELECTION_H
#define X76C_STYLE_EXAMPLES_BASESELECTION_H

#include "BaseDelivery.h"
#include "BusinessSupply.h"
#include "MenuBase.h"
#include <QString>
#include <QStyle>
#include <functional>
#include <memory>
#include <optional>
#include <utility>
#include <x76c/style/Diagnostic.h>
#include <x76c/style/DiagnosticArguments.h>

namespace x76c::style::examples
{
/** @brief 仅表示路径 C 宿主理解的两种选择，不是通用样式标识。 */
enum class PreviewImplementation
{
    Fusion,
    Business
};

struct PreviewRequirement final
{
    std::optional<PreviewImplementation> m_implementation;
    std::optional<MenuBase::Density> m_density;
};

struct PreviewRequest final
{
    PreviewRequirement m_proxy;
    PreviewRequirement m_application;
    std::optional<PreviewImplementation> m_recommendation;
};

namespace BaseDiagnostics
{
inline DiagnosticId implementationConflict()
{
    return identifier(QStringLiteral("ImplementationConflict"));
}

inline DiagnosticId densityConflict()
{
    return identifier(QStringLiteral("DensityConflict"));
}

inline DiagnosticId incompatibleDensity()
{
    return identifier(QStringLiteral("IncompatibleDensity"));
}

} // namespace BaseDiagnostics

inline QString implementationName(PreviewImplementation value)
{
    return value == PreviewImplementation::Fusion ? QStringLiteral("Fusion") : QStringLiteral("BusinessStyle");
}

inline BaseDelivery rejectConflict(const DiagnosticId &reason, const QString &proxy, const QString &application)
{
    const DiagnosticArgumentsCreationResult details =
        DiagnosticArguments::create({{QStringLiteral("proxy"), proxy}, {QStringLiteral("application"), application}});
    return rejectBase(
        reason, QStringLiteral("The style and application requirements are incompatible."), *details.valueOrNull());
}

using SelectedCreator = std::function<std::unique_ptr<QStyle>(PreviewImplementation, std::optional<MenuBase::Density>)>;

/** @brief 仅按明确要求向可信的宿主创建方申请一次，不把建议提升为选择。 */
[[nodiscard]] inline BaseDelivery supplySelected(const PreviewRequest &request, const SelectedCreator &create)
{
    const PreviewRequirement &proxy = request.m_proxy;
    const PreviewRequirement &application = request.m_application;
    if (proxy.m_implementation && application.m_implementation &&
        proxy.m_implementation != application.m_implementation)
    {
        return rejectConflict(BaseDiagnostics::implementationConflict(),
                              implementationName(*proxy.m_implementation),
                              implementationName(*application.m_implementation));
    }
    if (proxy.m_density && application.m_density && proxy.m_density != application.m_density)
    {
        return rejectConflict(
            BaseDiagnostics::densityConflict(), densityName(*proxy.m_density), densityName(*application.m_density));
    }
    const std::optional<PreviewImplementation> selected =
        proxy.m_implementation ? proxy.m_implementation : application.m_implementation;
    if (!selected || !create)
    {
        return rejectBase(BaseDiagnostics::missingBase(),
                          QStringLiteral("An explicit implementation and creator are required."));
    }
    const std::optional<MenuBase::Density> density = proxy.m_density ? proxy.m_density : application.m_density;
    if (*selected == PreviewImplementation::Fusion && density)
    {
        // 密度是 MenuBase 的业务约定，不能让 Qt 的 Fusion 创建途径悄悄忽略。
        const DiagnosticArgumentsCreationResult details = DiagnosticArguments::create(
            {{QStringLiteral("implementation"), implementationName(*selected)},
             {QStringLiteral("density"), densityName(*density)},
             {QStringLiteral("proxyRequiresImplementation"), proxy.m_implementation.has_value()},
             {QStringLiteral("proxyRequiresDensity"), proxy.m_density.has_value()},
             {QStringLiteral("applicationRequiresImplementation"), application.m_implementation.has_value()},
             {QStringLiteral("applicationRequiresDensity"), application.m_density.has_value()}});
        return rejectBase(BaseDiagnostics::incompatibleDensity(),
                          QStringLiteral("The selected implementation does not support business menu density."),
                          *details.valueOrNull());
    }
    return deliverBase(create(*selected, density));
}
} // namespace x76c::style::examples
#endif // X76C_STYLE_EXAMPLES_BASESELECTION_H
