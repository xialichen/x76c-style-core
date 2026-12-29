#include <x76c/style/widgets/PalettePreflight.h>

#include <x76c/style/Diagnostic.h>
#include <x76c/style/DiagnosticArguments.h>

#include <QApplication>
#include <QCoreApplication>
#include <QString>
#include <QThread>
#include <QVector>

#include <algorithm>
#include <set>
#include <utility>

namespace x76c::style::widgets
{
namespace
{
DiagnosticId diagnosticId(const QString &code)
{
    return DiagnosticId::create(QStringLiteral("x76c.style.widgets.palette"), code).value();
}
} // namespace

namespace WidgetPaletteDiagnostics
{
DiagnosticId applicationRequired()
{
    return diagnosticId(QStringLiteral("ApplicationRequired"));
}

DiagnosticId guiThreadRequired()
{
    return diagnosticId(QStringLiteral("GuiThreadRequired"));
}

DiagnosticId paletteAuthorizationRequired()
{
    return diagnosticId(QStringLiteral("PaletteAuthorizationRequired"));
}

DiagnosticId applicationNotAuthorized()
{
    return diagnosticId(QStringLiteral("ApplicationNotAuthorized"));
}

DiagnosticId requestNotCurrent()
{
    return diagnosticId(QStringLiteral("RequestNotCurrent"));
}

DiagnosticId applicationScopeOnly()
{
    return diagnosticId(QStringLiteral("ApplicationScopeOnly"));
}

DiagnosticId isolationUnavailable()
{
    return diagnosticId(QStringLiteral("IsolationUnavailable"));
}

DiagnosticId additionalWriteRequired()
{
    return diagnosticId(QStringLiteral("AdditionalWriteRequired"));
}

DiagnosticId invalidConstraintTarget()
{
    return diagnosticId(QStringLiteral("InvalidConstraintTarget"));
}

DiagnosticId targetNotAuthorized()
{
    return diagnosticId(QStringLiteral("TargetNotAuthorized"));
}

DiagnosticId gradientNotPreservable()
{
    return diagnosticId(QStringLiteral("GradientNotPreservable"));
}

DiagnosticId applicationPalettePropagation()
{
    return diagnosticId(QStringLiteral("ApplicationPalettePropagation"));
}

DiagnosticId effectNotAccepted()
{
    return diagnosticId(QStringLiteral("EffectNotAccepted"));
}

DiagnosticId expectedEffect()
{
    return diagnosticId(QStringLiteral("ExpectedEffect"));
}
} // namespace WidgetPaletteDiagnostics

namespace
{
using Mapping = std::vector<PaletteMappingEntry>;

Diagnostic diagnostic(const DiagnosticId &id,
                      DiagnosticSeverity severity,
                      const QString &message,
                      const DiagnosticArguments &arguments = {})
{
    return Diagnostic::create(id, severity, message, arguments).value();
}

Result<Mapping> reject(const DiagnosticId &id, const QString &message, const DiagnosticArguments &arguments = {})
{
    return Result<Mapping>::failure(diagnostic(id, DiagnosticSeverity::Error, message, arguments));
}

bool contains(const std::vector<PaletteTarget> &targets, const PaletteMappingEntry &entry)
{
    return std::any_of(targets.begin(),
                       targets.end(),
                       [&entry](const PaletteTarget &target)
                       { return target.m_group == entry.m_group && target.m_role == entry.m_role; });
}

bool concrete(const PaletteTarget &target)
{
    return target.m_group >= QPalette::Active && target.m_group < QPalette::NColorGroups &&
           target.m_role >= QPalette::WindowText && target.m_role < QPalette::NColorRoles &&
           target.m_role != QPalette::NoRole;
}

DiagnosticArguments location(const PaletteTarget &target)
{
    const DiagnosticArgumentsCreationResult result =
        DiagnosticArguments::create({{QStringLiteral("group"), static_cast<qint64>(target.m_group)},
                                     {QStringLiteral("role"), static_cast<qint64>(target.m_role)}});
    return *result.valueOrNull();
}

Result<Mapping> invalidConstraint(const PaletteTarget &target)
{
    return reject(WidgetPaletteDiagnostics::invalidConstraintTarget(),
                  QStringLiteral("A palette constraint requires a concrete group and role."),
                  location(target));
}

DiagnosticArguments location(const PaletteMappingEntry &entry)
{
    const DiagnosticArgumentsCreationResult result =
        DiagnosticArguments::create({{QStringLiteral("tokenId"), entry.m_source.toString()},
                                     {QStringLiteral("group"), static_cast<qint64>(entry.m_group)},
                                     {QStringLiteral("role"), static_cast<qint64>(entry.m_role)}});
    return *result.valueOrNull();
}
} // namespace

Result<Mapping> preflightPalette(const ThemeSnapshot &snapshot,
                                 const Mapping &mapping,
                                 const PaletteConditions &conditions)
{
    const QApplication *app = qobject_cast<QApplication *>(QCoreApplication::instance());
    if (!app)
    {
        return reject(WidgetPaletteDiagnostics::applicationRequired(),
                      QStringLiteral("A QApplication instance is required."));
    }
    if (app->thread() != QThread::currentThread())
    {
        return reject(WidgetPaletteDiagnostics::guiThreadRequired(),
                      QStringLiteral("Check the palette on the GUI thread."));
    }
    if (!conditions.m_authorization)
    {
        return reject(WidgetPaletteDiagnostics::paletteAuthorizationRequired(),
                      QStringLiteral("Explicit palette authorization is required."));
    }
    if (conditions.m_authorization->m_application != app)
    {
        return reject(WidgetPaletteDiagnostics::applicationNotAuthorized(),
                      QStringLiteral("Authorization must cover the current application."));
    }
    if (!conditions.m_current)
    {
        return reject(WidgetPaletteDiagnostics::requestNotCurrent(),
                      QStringLiteral("The request must still be current."));
    }
    if (conditions.m_scope != PaletteScope::Application)
    {
        return reject(WidgetPaletteDiagnostics::applicationScopeOnly(),
                      QStringLiteral("Only application-wide palette changes are supported."));
    }
    if (conditions.m_requireIsolation)
    {
        return reject(WidgetPaletteDiagnostics::isolationUnavailable(),
                      QStringLiteral("Application palette changes can affect other widgets and style defaults."));
    }
    if (conditions.m_requiredAdditionalWrite)
    {
        const DiagnosticArgumentsCreationResult arguments =
            DiagnosticArguments::create({{QStringLiteral("requiredWrite"), *conditions.m_requiredAdditionalWrite}});
        return reject(WidgetPaletteDiagnostics::additionalWriteRequired(),
                      QStringLiteral("An extra write outside the mapping requires separate authorization."),
                      *arguments.valueOrNull());
    }
    const Result<QPalette> candidate = generatePalette(snapshot, mapping, QApplication::palette());
    if (const Diagnostic *reason = candidate.failureReason())
    {
        return Result<Mapping>::failure(*reason);
    }
    for (const PaletteTarget &target : conditions.m_preserveGradients)
    {
        if (!concrete(target))
        {
            return invalidConstraint(target);
        }
    }
    // 核心已拒绝异源冲突，以下仅按目标去重，不按颜色推断授权范围。
    Mapping targets;
    std::set<std::pair<QPalette::ColorGroup, QPalette::ColorRole>> seen;
    for (const PaletteMappingEntry &entry : mapping)
    {
        if (seen.emplace(entry.m_group, entry.m_role).second)
        {
            if (!contains(conditions.m_authorization->m_targets, entry))
            {
                return reject(WidgetPaletteDiagnostics::targetNotAuthorized(),
                              QStringLiteral("Authorization must cover every mapped brush."),
                              location(entry));
            }
            if (contains(conditions.m_preserveGradients, entry))
            {
                return reject(WidgetPaletteDiagnostics::gradientNotPreservable(),
                              QStringLiteral("Solid replacement cannot preserve a gradient."),
                              location(entry));
            }
            targets.push_back(entry);
        }
    }
    QVector<Diagnostic> impacts;
    if (!targets.empty())
    {
        impacts.append(
            diagnostic(WidgetPaletteDiagnostics::applicationPalettePropagation(),
                       DiagnosticSeverity::Info,
                       QStringLiteral("Setting the application palette may reset class palettes and notify widgets.")));
        for (const PaletteEffect &effect : conditions.m_effects)
        {
            if (!concrete(effect.m_target))
            {
                return invalidConstraint(effect.m_target);
            }
            const DiagnosticArguments arguments = location(effect.m_target);
            if (!effect.m_accepted)
            {
                return reject(WidgetPaletteDiagnostics::effectNotAccepted(),
                              QStringLiteral("An unavoidable palette effect requires acceptance."),
                              arguments);
            }
            impacts.append(diagnostic(WidgetPaletteDiagnostics::expectedEffect(),
                                      DiagnosticSeverity::Info,
                                      QStringLiteral("A palette side effect is expected."),
                                      arguments));
        }
    }
    return Result<Mapping>::success(targets, impacts);
}
} // namespace x76c::style::widgets
