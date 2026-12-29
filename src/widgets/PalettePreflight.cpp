#include <x76c/style/widgets/PaletteApplication.h>
#include <x76c/style/widgets/PalettePreflight.h>

#include <x76c/style/Diagnostic.h>
#include <x76c/style/DiagnosticArguments.h>
#include <x76c/style/PaletteMapping.h>
#include <x76c/style/Result.h>
#include <x76c/style/ThemeSnapshot.h>

#include <QApplication>
#include <QBrush>
#include <QColor>
#include <QColorSpace>
#include <QCoreApplication>
#include <QFont>
#include <QImage>
#include <QPalette>
#include <QSize>
#include <QString>
#include <QThread>
#include <QTransform>
#include <QVector>
#include <QtGlobal>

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
DiagnosticId unauthorizedBrushWrite()
{
    return diagnosticId(QStringLiteral("UnauthorizedBrushWrite"));
}

DiagnosticId fontIsolationViolated()
{
    return diagnosticId(QStringLiteral("FontIsolationViolated"));
}

DiagnosticId unauthorizedFontWrite()
{
    return diagnosticId(QStringLiteral("UnauthorizedFontWrite"));
}

DiagnosticId brushIsolationViolated()
{
    return diagnosticId(QStringLiteral("BrushIsolationViolated"));
}

DiagnosticId brushUnconfirmed()
{
    return diagnosticId(QStringLiteral("BrushUnconfirmed"));
}

DiagnosticId fontUnconfirmed()
{
    return diagnosticId(QStringLiteral("FontUnconfirmed"));
}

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

DiagnosticId fontEffectNotAccepted()
{
    return diagnosticId(QStringLiteral("FontEffectNotAccepted"));
}

DiagnosticId expectedFontEffect()
{
    return diagnosticId(QStringLiteral("ExpectedFontEffect"));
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

template <typename Target, typename Entry> bool contains(const std::vector<Target> &targets, const Entry &entry)
{
    return std::any_of(targets.begin(),
                       targets.end(),
                       [&entry](const Target &target)
                       { return target.m_group == entry.m_group && target.m_role == entry.m_role; });
}

bool concrete(const PaletteTarget &target)
{
    return target.m_group >= QPalette::Active && target.m_group < QPalette::NColorGroups &&
           target.m_role >= QPalette::WindowText && target.m_role < QPalette::NColorRoles &&
           target.m_role != QPalette::NoRole;
}

DiagnosticArguments location(const PaletteTarget &target, const std::optional<QString> &reason = std::nullopt)
{
    QVector<DiagnosticArgumentEntry> arguments{{QStringLiteral("group"), static_cast<qint64>(target.m_group)},
                                               {QStringLiteral("role"), static_cast<qint64>(target.m_role)}};
    if (reason)
    {
        arguments.append(DiagnosticArgumentEntry{QStringLiteral("reason"), *reason});
    }
    const DiagnosticArgumentsCreationResult result = DiagnosticArguments::create(arguments);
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

QString recordedReason(const QString &reason)
{
    // 宿主允许返回 fromRawData 视图，结果不能借用回调的存储。
    return reason.isEmpty() ? QStringLiteral("ReadbackCheckFailed") : QString(reason.constData(), reason.size());
}

std::optional<QString> readbackLimit(const PaletteConditions &conditions, const PaletteTarget &target)
{
    if (!conditions.m_readbackLimit)
    {
        return std::nullopt;
    }
    try
    {
        const std::optional<QString> reason = conditions.m_readbackLimit(target);
        if (!reason)
        {
            return std::nullopt;
        }
        return recordedReason(*reason);
    }
    catch (...)
    {
        // 写入已发生，只将当前项标为无法确认，继续复核其余目标。
    }
    return QStringLiteral("ReadbackCheckFailed");
}

// QImage 纹理可能借用宿主的可写内存。只冻结报告，不用重建的画刷覆盖应用中的资源。
QPalette paletteRecord(const QPalette &source)
{
    QPalette record = source;
    for (int group = QPalette::Active; group < QPalette::NColorGroups; ++group)
    {
        const QPalette::ColorGroup colorGroup = static_cast<QPalette::ColorGroup>(group);
        for (int role = QPalette::WindowText; role < QPalette::NColorRoles; ++role)
        {
            const QPalette::ColorRole colorRole = static_cast<QPalette::ColorRole>(role);
            const QBrush &brush = source.brush(colorGroup, colorRole);
            if (brush.style() != Qt::TexturePattern)
            {
                continue;
            }
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
            // 防止 Qt 5 在复制文字纹理时隐式派生占位文字画刷。
            if (colorRole == QPalette::Text || colorRole == QPalette::WindowText || colorRole == QPalette::ButtonText)
            {
                record.setBrush(
                    colorGroup, QPalette::PlaceholderText, source.brush(colorGroup, QPalette::PlaceholderText));
            }
#endif
            QBrush copy = brush;
            copy.setTextureImage(brush.textureImage().copy());
            record.setBrush(colorGroup, colorRole, copy);
        }
    }
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
    record.resolve(source.resolve());
#else
    record.setResolveMask(source.resolveMask());
#endif
    return record;
}

bool sameBrush(const QBrush &left, const QBrush &right)
{
    if (left == right)
    {
        return true;
    }
    // Qt 可能仅因纹理缓存标识不同就判为不等，隔离约束比较实际内容。
    if (left.style() != Qt::TexturePattern || right.style() != Qt::TexturePattern ||
        left.transform() != right.transform() || left.color() != right.color())
    {
        return false;
    }
    const QImage leftImage = left.textureImage();
    const QImage rightImage = right.textureImage();
    if (leftImage.devicePixelRatio() != rightImage.devicePixelRatio() ||
        leftImage.colorSpace() != rightImage.colorSpace() || leftImage.size() != rightImage.size())
    {
        return false;
    }
    if (leftImage.format() == rightImage.format())
    {
        return leftImage == rightImage;
    }
    // 单色位图是可着色蒙版，同样的黑白像素存成彩色纹理后不再使用画刷颜色。
    if (leftImage.depth() == 1 || rightImage.depth() == 1)
    {
        return leftImage.depth() == rightImage.depth() && leftImage.convertToFormat(rightImage.format()) == rightImage;
    }
    // 存储格式本身不是外观差异；不能降到 8 位或先预乘 Alpha。
#if QT_VERSION >= QT_VERSION_CHECK(6, 2, 0)
    // 浮点纹理不能经 16 位整数通道中转，否则会丢失微小差异或超出 [0, 1] 的颜色。
    const auto floatingPoint = [](QImage::Format format)
    {
        return format == QImage::Format_RGBX16FPx4 || format == QImage::Format_RGBA16FPx4 ||
               format == QImage::Format_RGBA16FPx4_Premultiplied || format == QImage::Format_RGBX32FPx4 ||
               format == QImage::Format_RGBA32FPx4 || format == QImage::Format_RGBA32FPx4_Premultiplied;
    };
    const QImage::Format comparisonFormat = floatingPoint(leftImage.format()) || floatingPoint(rightImage.format())
                                                ? QImage::Format_RGBA32FPx4
                                                : QImage::Format_RGBA64;
#else
    constexpr QImage::Format comparisonFormat = QImage::Format_RGBA64;
#endif
    const QImage leftPixels = leftImage.convertToFormat(comparisonFormat);
    const QImage rightPixels = rightImage.convertToFormat(comparisonFormat);
    return !leftPixels.isNull() && leftPixels == rightPixels;
}

void observeImpacts(PaletteApplicationResult &result,
                    const Mapping &targets,
                    const QPalette &input,
                    const QPalette &actual,
                    const PaletteEvidence &evidence,
                    const PaletteConditions &conditions)
{
    for (int group = QPalette::Active; group < QPalette::NColorGroups; ++group)
    {
        for (int role = QPalette::WindowText; role < QPalette::NColorRoles; ++role)
        {
            const PaletteTarget target{static_cast<QPalette::ColorGroup>(group),
                                       static_cast<QPalette::ColorRole>(role)};
            if (!concrete(target) || contains(targets, target))
            {
                continue;
            }
            const QBrush &before = input.brush(target.m_group, target.m_role);
            const QBrush &after = actual.brush(target.m_group, target.m_role);
            const bool unauthorized = contains(evidence.m_adapterWrites, target) ||
                                      !sameBrush(before, result.m_submitted->brush(target.m_group, target.m_role));
            const std::optional<QString> limit = readbackLimit(conditions, target);
            const bool changed = !limit && !sameBrush(before, after);
            if (unauthorized || changed || limit)
            {
                const PaletteImpact::Origin origin = changed && contains(evidence.m_styleChanges, target)
                                                         ? PaletteImpact::Origin::Style
                                                         : PaletteImpact::Origin::Unknown;
                result.m_impacts.push_back({target, before, after, origin, unauthorized, limit});
            }
        }
    }
}

void checkImpacts(PaletteApplicationResult &result,
                  const PaletteConditions &conditions,
                  const Mapping &targets,
                  const QPalette &input,
                  const QPalette &actual,
                  bool fontChanged)
{
    using Status = PaletteApplicationResult::Status;
    PaletteEvidence evidence;
    bool evidenceFailed = false;
    try
    {
        if (conditions.m_evidence)
        {
            evidence = conditions.m_evidence();
        }
    }
    catch (...)
    {
        evidenceFailed = true;
        evidence.m_fontReadbackLimit = QStringLiteral("EvidenceCheckFailed");
    }
    if (evidence.m_fontReadbackLimit)
    {
        result.m_fontReadbackLimit = recordedReason(*evidence.m_fontReadbackLimit);
        const DiagnosticArgumentsCreationResult arguments =
            DiagnosticArguments::create({{QStringLiteral("reason"), *result.m_fontReadbackLimit}});
        result.m_diagnostics.append(diagnostic(
            WidgetPaletteDiagnostics::fontUnconfirmed(),
            (evidenceFailed || conditions.m_preserveFont) ? DiagnosticSeverity::Error : DiagnosticSeverity::Warning,
            QStringLiteral("Cannot reliably compare the application font."),
            *arguments.valueOrNull()));
    }
    else
    {
        result.m_fontChanged = fontChanged;
    }
    // 映射外画刷的回读可能复用证据回调的文本缓冲区，先独立保存字体限制。
    observeImpacts(result, targets, input, actual, evidence, conditions);
    bool unconfirmed = evidenceFailed || (conditions.m_preserveFont && result.m_fontReadbackLimit.has_value());
    for (const std::vector<PaletteTarget> *records : {&evidence.m_adapterWrites, &evidence.m_styleChanges})
    {
        for (const PaletteTarget &target : *records)
        {
            if (!concrete(target))
            {
                unconfirmed = true;
                result.m_diagnostics.append(
                    diagnostic(WidgetPaletteDiagnostics::invalidConstraintTarget(),
                               DiagnosticSeverity::Error,
                               QStringLiteral("Palette evidence requires a concrete group and role."),
                               location(target)));
            }
        }
    }
    if (unconfirmed)
    {
        result.m_status = Status::Unconfirmed;
    }
    if (evidence.m_adapterWroteFont)
    {
        result.m_status = Status::ConstraintViolated;
        result.m_diagnostics.append(
            diagnostic(WidgetPaletteDiagnostics::unauthorizedFontWrite(),
                       DiagnosticSeverity::Error,
                       QStringLiteral("The adapter wrote the application font without authorization.")));
    }
    if (conditions.m_preserveFont && result.m_fontChanged.value_or(false))
    {
        result.m_status = Status::ConstraintViolated;
        result.m_diagnostics.append(diagnostic(WidgetPaletteDiagnostics::fontIsolationViolated(),
                                               DiagnosticSeverity::Error,
                                               QStringLiteral("The protected application font changed.")));
    }
    for (const PaletteImpact &impact : result.m_impacts)
    {
        if (impact.m_unauthorizedWrite)
        {
            result.m_status = Status::ConstraintViolated;
            result.m_diagnostics.append(diagnostic(WidgetPaletteDiagnostics::unauthorizedBrushWrite(),
                                                   DiagnosticSeverity::Error,
                                                   QStringLiteral("The adapter wrote an unmapped brush."),
                                                   location(impact.m_target)));
        }
        const bool preserveGradient =
            impact.m_before.gradient() && contains(conditions.m_preserveGradients, impact.m_target);
        const bool strict = preserveGradient || contains(conditions.m_preserveBrushes, impact.m_target);
        if (impact.m_readbackLimit)
        {
            if (strict && result.m_status != Status::ConstraintViolated)
            {
                result.m_status = Status::Unconfirmed;
            }
            result.m_diagnostics.append(diagnostic(WidgetPaletteDiagnostics::brushUnconfirmed(),
                                                   strict ? DiagnosticSeverity::Error : DiagnosticSeverity::Warning,
                                                   QStringLiteral("Cannot confirm the unmapped brush."),
                                                   location(impact.m_target, impact.m_readbackLimit)));
        }
        else if (strict && (!impact.m_unauthorizedWrite || !sameBrush(impact.m_before, impact.m_after)))
        {
            result.m_status = Status::ConstraintViolated;
            result.m_diagnostics.append(diagnostic(WidgetPaletteDiagnostics::brushIsolationViolated(),
                                                   DiagnosticSeverity::Error,
                                                   QStringLiteral("A protected palette brush changed."),
                                                   location(impact.m_target)));
        }
    }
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
    if (conditions.m_requireIsolation || (conditions.m_preserveFont && !conditions.m_canPreserveFont))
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
    for (const PaletteTarget &target : conditions.m_preserveBrushes)
    {
        if (!concrete(target))
        {
            return invalidConstraint(target);
        }
        if (!contains(conditions.m_canPreserveBrushes, target) || contains(targets, target))
        {
            return reject(WidgetPaletteDiagnostics::isolationUnavailable(),
                          QStringLiteral("Cannot guarantee brush isolation."),
                          location(target));
        }
    }
    QVector<Diagnostic> impacts;
    if (!targets.empty())
    {
        impacts.append(
            diagnostic(WidgetPaletteDiagnostics::applicationPalettePropagation(),
                       DiagnosticSeverity::Info,
                       QStringLiteral("Setting the application palette may reset class palettes and notify widgets.")));
        if (conditions.m_fontEffect != PaletteFontEffect::NotExpected)
        {
            if (conditions.m_fontEffect != PaletteFontEffect::Accepted)
            {
                return reject(WidgetPaletteDiagnostics::fontEffectNotAccepted(),
                              QStringLiteral("An unavoidable font change requires acceptance."));
            }
            if (conditions.m_preserveFont)
            {
                return reject(WidgetPaletteDiagnostics::isolationUnavailable(),
                              QStringLiteral("An unavoidable font change conflicts with font isolation."));
            }
            impacts.append(diagnostic(WidgetPaletteDiagnostics::expectedFontEffect(),
                                      DiagnosticSeverity::Info,
                                      QStringLiteral("A font change is expected.")));
        }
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
            if (contains(conditions.m_preserveBrushes, effect.m_target) ||
                (contains(conditions.m_preserveGradients, effect.m_target) &&
                 QApplication::palette().brush(effect.m_target.m_group, effect.m_target.m_role).gradient()))
            {
                return reject(WidgetPaletteDiagnostics::isolationUnavailable(),
                              QStringLiteral("An unavoidable effect conflicts with brush isolation."),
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
    const bool preserveFont = conditions.m_preserveFont;
    const std::vector<PaletteTarget> preserveBrushes = conditions.m_preserveBrushes;
    const std::vector<PaletteTarget> preserveGradients = conditions.m_preserveGradients;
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
    latest->m_preserveFont = preserveFont || latest->m_preserveFont;
    latest->m_preserveBrushes.insert(latest->m_preserveBrushes.end(), preserveBrushes.begin(), preserveBrushes.end());
    latest->m_preserveGradients.insert(
        latest->m_preserveGradients.end(), preserveGradients.begin(), preserveGradients.end());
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
    const QPalette before = paletteRecord(input);
    result.m_submitted = paletteRecord(candidate.value());
    const QFont font = QApplication::font();
    QApplication::setPalette(candidate.value());
    const QPalette actual = paletteRecord(QApplication::palette());
    const QFont currentFont = QApplication::font();
    bool satisfied = false;
    bool unmet = false;
    bool unconfirmed = false;
    for (PaletteObservation &target : result.m_targets)
    {
        target.m_actual = actual.brush(target.m_mapping.m_group, target.m_mapping.m_role);
        target.m_readbackLimit = readbackLimit(*latest, {target.m_mapping.m_group, target.m_mapping.m_role});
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
    checkImpacts(result, *latest, targets, before, actual, font != currentFont);
    return result;
}
} // namespace x76c::style::widgets
