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

inline DiagnosticId creationEmpty()
{
    return identifier(QStringLiteral("CreationEmpty"));
}

inline DiagnosticId implementationUnavailable()
{
    return identifier(QStringLiteral("ImplementationUnavailable"));
}

inline DiagnosticId implementationMismatch()
{
    return identifier(QStringLiteral("ImplementationMismatch"));
}

inline DiagnosticId implementationUnconfirmed()
{
    return identifier(QStringLiteral("ImplementationUnconfirmed"));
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

enum class CreationFailure
{
    Unavailable,
    NoInstance
};

inline BaseDelivery rejectCreation(PreviewImplementation selected, CreationFailure failure)
{
    const bool attempted = failure == CreationFailure::NoInstance;
    const DiagnosticArgumentsCreationResult details = DiagnosticArguments::create(
        {{QStringLiteral("implementation"), implementationName(selected)}, {QStringLiteral("attempted"), attempted}});
    return rejectBase(attempted ? BaseDiagnostics::creationEmpty() : BaseDiagnostics::implementationUnavailable(),
                      attempted ? QStringLiteral("The selected creator returned no style.")
                                : QStringLiteral("The selected implementation is unavailable."),
                      *details.valueOrNull());
}

/** @brief Fusion 只能由实际执行 Qt Fusion 创建的宿主据实确认，不能照抄所请求的实现。 */
enum class CreationOrigin
{
    Unspecified,
    QtFusion
};

struct SuppliedBase final
{
    std::unique_ptr<QStyle> m_instance;
    CreationOrigin m_origin = CreationOrigin::Unspecified;
    DensityEvidence m_density = DensityEvidence::FromInstance;
};

using SelectedCreator = std::function<SuppliedBase(std::optional<MenuBase::Density>)>;
using PreviewSources = std::function<SelectedCreator(PreviewImplementation)>;

/** @brief 仅按明确要求向可信的宿主创建方申请一次，空途径表示不可用。
 *  新实例先由准备方临时持有。接管前拒绝或中止均由准备方清理，外部调用者不接手。
 */
[[nodiscard]] inline BaseDelivery supplySelected(const PreviewRequest &request,
                                                 const PreviewSources &sources,
                                                 Handoff handoff = Handoff::Proceed)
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
    if (!selected)
    {
        return rejectBase(BaseDiagnostics::missingBase(), QStringLiteral("An explicit implementation is required."));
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
    const SelectedCreator create = sources ? sources(*selected) : SelectedCreator{};
    if (!create)
    {
        return rejectCreation(*selected, CreationFailure::Unavailable);
    }
    SuppliedBase base = create(density);
    if (!base.m_instance)
    {
        return rejectCreation(*selected, CreationFailure::NoInstance);
    }
    // 自有的 final 类型可直接确认；外部实现只认实际创建途径，不猜测类名或 objectName。
    const MenuBase *business = dynamic_cast<MenuBase *>(base.m_instance.get());
    if (!business && base.m_origin != CreationOrigin::QtFusion)
    {
        const DiagnosticArgumentsCreationResult details =
            DiagnosticArguments::create({{QStringLiteral("required"), implementationName(*selected)}});
        return rejectBase(BaseDiagnostics::implementationUnconfirmed(),
                          QStringLiteral("The supplied implementation could not be confirmed."),
                          *details.valueOrNull());
    }
    const PreviewImplementation actual = business ? PreviewImplementation::Business : PreviewImplementation::Fusion;
    if (actual != *selected)
    {
        return rejectMismatch(BaseDiagnostics::implementationMismatch(),
                              QStringLiteral("The supplied implementation does not match."),
                              implementationName(*selected),
                              implementationName(actual));
    }
    if (business)
    {
        return deliverBusiness(std::move(base.m_instance), {density, {}}, base.m_density, handoff);
    }
    return deliverBase(std::move(base.m_instance), handoff);
}
} // namespace x76c::style::examples
#endif // X76C_STYLE_EXAMPLES_BASESELECTION_H
