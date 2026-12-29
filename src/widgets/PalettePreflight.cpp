#include <x76c/style/widgets/PaletteApplication.h>
#include <x76c/style/widgets/PalettePreflight.h>

#include <x76c/style/Diagnostic.h>
#include <x76c/style/DiagnosticArguments.h>
#include <x76c/style/PaletteMapping.h>
#include <x76c/style/Result.h>
#include <x76c/style/ThemeSnapshot.h>

#include <QApplication>
#include <QCoreApplication>
#include <QPalette>
#include <QString>
#include <QThread>
#include <QVector>

#include <algorithm>
#include <functional>
#include <optional>
#include <set>
#include <utility>
#include <vector>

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
DiagnosticId targetUnconfirmed()
{
    return diagnosticId(QStringLiteral("TargetUnconfirmed"));
}

DiagnosticId targetNotSatisfied()
{
    return diagnosticId(QStringLiteral("TargetNotSatisfied"));
}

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

DiagnosticId writeTargetInvalid()
{
    return diagnosticId(QStringLiteral("WriteTargetInvalid"));
}

DiagnosticId requestReplaced()
{
    return diagnosticId(QStringLiteral("RequestReplaced"));
}

DiagnosticId requestExpired()
{
    return diagnosticId(QStringLiteral("RequestExpired"));
}

DiagnosticId authorizationRevoked()
{
    return diagnosticId(QStringLiteral("AuthorizationRevoked"));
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

DiagnosticArguments location(const PaletteMappingEntry &entry, const std::optional<QString> &reason = std::nullopt)
{
    QVector<DiagnosticArgumentEntry> arguments{{QStringLiteral("tokenId"), entry.m_source.toString()},
                                               {QStringLiteral("group"), static_cast<qint64>(entry.m_group)},
                                               {QStringLiteral("role"), static_cast<qint64>(entry.m_role)}};
    if (reason)
    {
        arguments.append(DiagnosticArgumentEntry{QStringLiteral("reason"), *reason});
    }
    const DiagnosticArgumentsCreationResult result = DiagnosticArguments::create(arguments);
    return *result.valueOrNull();
}

std::optional<QString> readbackLimit(const PaletteConditions &conditions, const PaletteMappingEntry &entry)
{
    if (!conditions.m_readbackLimit)
    {
        return std::nullopt;
    }
    try
    {
        const std::optional<QString> reason = conditions.m_readbackLimit({entry.m_group, entry.m_role});
        if (!reason)
        {
            return std::nullopt;
        }
        if (!reason->isEmpty())
        {
            // 宿主允许返回 fromRawData 视图，结果不能借用回调的存储。
            return QString(reason->constData(), reason->size());
        }
    }
    catch (...)
    {
        // 写入已发生，只将当前项标为无法确认，继续复核其余目标。
    }
    return QStringLiteral("ReadbackCheckFailed");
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
    if (conditions.m_invalidation)
    {
        switch (*conditions.m_invalidation)
        {
            case PaletteInvalidation::WriteTargetInvalid:
                return reject(WidgetPaletteDiagnostics::writeTargetInvalid(),
                              QStringLiteral("The palette write target is invalid."));
            case PaletteInvalidation::RequestReplaced:
                return reject(WidgetPaletteDiagnostics::requestReplaced(),
                              QStringLiteral("The host selected another palette request."));
            case PaletteInvalidation::RequestExpired:
                return reject(WidgetPaletteDiagnostics::requestExpired(),
                              QStringLiteral("The palette request expired."));
            case PaletteInvalidation::AuthorizationRevoked:
                return reject(WidgetPaletteDiagnostics::authorizationRevoked(),
                              QStringLiteral("Palette authorization was revoked."));
        }
        return reject(WidgetPaletteDiagnostics::requestNotCurrent(), QStringLiteral("Unknown invalidation reason."));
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

PaletteApplicationResult applyPalette(ThemeSnapshot snapshot,
                                      Mapping mapping,
                                      const PaletteConditions &conditions,
                                      std::function<PaletteConditions()> recheck)
{
    using Status = PaletteApplicationResult::Status;
    const Result<Mapping> initial = preflightPalette(snapshot, mapping, conditions);
    if (!initial.hasValue())
    {
        return {Status::Rejected, {}, initial.diagnostics()};
    }
    std::optional<PaletteConditions> latest;
    try
    {
        if (recheck)
        {
            latest = recheck();
        }
    }
    catch (...)
    {
        // 宿主未能确认本次条件，不能退回到预检时的授权。
        latest.reset();
    }
    if (!latest)
    {
        return {Status::Rejected,
                {},
                {diagnostic(WidgetPaletteDiagnostics::requestNotCurrent(),
                            DiagnosticSeverity::Error,
                            QStringLiteral("Cannot confirm the current palette request."))}};
    }
    const Result<Mapping> current = preflightPalette(snapshot, mapping, *latest);
    if (!current.hasValue())
    {
        return {Status::Rejected, {}, current.diagnostics()};
    }
    const Mapping &targets = current.value();
    if (targets.empty())
    {
        return {Status::NoTargets, {}, current.diagnostics()};
    }
    const QPalette input = QApplication::palette();
    const Result<QPalette> candidate = generatePalette(snapshot, targets, input);
    if (!candidate.hasValue())
    {
        return {Status::Rejected, {}, candidate.diagnostics()};
    }
    PaletteApplicationResult result{Status::AlreadySatisfied, {}, current.diagnostics()};
    for (const PaletteMappingEntry &entry : targets)
    {
        result.m_targets.push_back(
            {entry, candidate.value().brush(entry.m_group, entry.m_role), input.brush(entry.m_group, entry.m_role)});
    }
    if (std::all_of(result.m_targets.begin(),
                    result.m_targets.end(),
                    [](const PaletteObservation &target) { return target.satisfied(); }))
    {
        return result;
    }
    result.m_submitted = candidate.value();
    QApplication::setPalette(*result.m_submitted);
    const QPalette actual = QApplication::palette();
    bool satisfied = false;
    bool unmet = false;
    bool unconfirmed = false;
    for (PaletteObservation &target : result.m_targets)
    {
        target.m_actual = actual.brush(target.m_mapping.m_group, target.m_mapping.m_role);
        target.m_readbackLimit = readbackLimit(*latest, target.m_mapping);
        if (target.m_readbackLimit)
        {
            unconfirmed = true;
            result.m_diagnostics.append(diagnostic(WidgetPaletteDiagnostics::targetUnconfirmed(),
                                                   DiagnosticSeverity::Error,
                                                   QStringLiteral("Cannot reliably confirm the application brush."),
                                                   location(target.m_mapping, target.m_readbackLimit)));
        }
        else if (target.satisfied())
        {
            satisfied = true;
        }
        else
        {
            unmet = true;
            result.m_diagnostics.append(
                diagnostic(WidgetPaletteDiagnostics::targetNotSatisfied(),
                           DiagnosticSeverity::Error,
                           QStringLiteral("The application brush does not match the requested solid color."),
                           location(target.m_mapping)));
        }
    }
    result.m_status = satisfied ? Status::Applied : Status::NotSatisfied;
    if (unconfirmed)
    {
        result.m_status = Status::Unconfirmed;
    }
    else if (satisfied && unmet)
    {
        result.m_status = Status::PartiallyApplied;
    }
    return result;
}
} // namespace x76c::style::widgets
