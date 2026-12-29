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
using Mapping = std::vector<PaletteMappingEntry>;

Diagnostic diagnostic(const QString &code,
                      DiagnosticSeverity severity,
                      const QString &message,
                      const DiagnosticArguments &arguments = {})
{
    const DiagnosticId id = DiagnosticId::create(QStringLiteral("x76c.style.widgets.palette"), code).value();
    return Diagnostic::create(id, severity, message, arguments).value();
}

Result<Mapping> reject(const QString &code, const QString &message, const DiagnosticArguments &arguments = {})
{
    return Result<Mapping>::failure(diagnostic(code, DiagnosticSeverity::Error, message, arguments));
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
    return reject(QStringLiteral("InvalidConstraintTarget"),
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
        return reject(QStringLiteral("ApplicationRequired"), QStringLiteral("A QApplication instance is required."));
    }
    if (app->thread() != QThread::currentThread())
    {
        return reject(QStringLiteral("GuiThreadRequired"), QStringLiteral("Check the palette on the GUI thread."));
    }
    if (!conditions.m_authorization)
    {
        return reject(QStringLiteral("PaletteAuthorizationRequired"),
                      QStringLiteral("Explicit palette authorization is required."));
    }
    if (conditions.m_authorization->m_application != app)
    {
        return reject(QStringLiteral("ApplicationNotAuthorized"),
                      QStringLiteral("Authorization must cover the current application."));
    }
    if (!conditions.m_current)
    {
        return reject(QStringLiteral("RequestNotCurrent"), QStringLiteral("The request must still be current."));
    }
    if (conditions.m_scope != PaletteScope::Application)
    {
        return reject(QStringLiteral("ApplicationScopeOnly"),
                      QStringLiteral("Only application-wide palette changes are supported."));
    }
    if (conditions.m_requireIsolation)
    {
        return reject(QStringLiteral("IsolationUnavailable"),
                      QStringLiteral("Application palette changes can affect other widgets and style defaults."));
    }
    if (conditions.m_requiredAdditionalWrite)
    {
        const DiagnosticArgumentsCreationResult arguments =
            DiagnosticArguments::create({{QStringLiteral("requiredWrite"), *conditions.m_requiredAdditionalWrite}});
        return reject(QStringLiteral("AdditionalWriteRequired"),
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
                return reject(QStringLiteral("TargetNotAuthorized"),
                              QStringLiteral("Authorization must cover every mapped brush."),
                              location(entry));
            }
            if (contains(conditions.m_preserveGradients, entry))
            {
                return reject(QStringLiteral("GradientNotPreservable"),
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
            diagnostic(QStringLiteral("ApplicationPalettePropagation"),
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
                return reject(QStringLiteral("EffectNotAccepted"),
                              QStringLiteral("An unavoidable palette effect requires acceptance."),
                              arguments);
            }
            impacts.append(diagnostic(QStringLiteral("ExpectedEffect"),
                                      DiagnosticSeverity::Info,
                                      QStringLiteral("A palette side effect is expected."),
                                      arguments));
        }
    }
    return Result<Mapping>::success(targets, impacts);
}
} // namespace x76c::style::widgets
