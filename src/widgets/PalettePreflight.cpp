#include <x76c/style/widgets/PaletteApplication.h>
#include <x76c/style/widgets/PalettePreflight.h>
#include <x76c/style/widgets/PaletteSwitch.h>

#include <x76c/style/Diagnostic.h>
#include <x76c/style/DiagnosticArguments.h>
#include <x76c/style/PaletteMapping.h>
#include <x76c/style/Result.h>
#include <x76c/style/ThemeContext.h>
#include <x76c/style/ThemeSnapshot.h>
#include <x76c/style/ThemeState.h>

#include "ThemeTransaction.h"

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
DiagnosticId brushNotRestored()
{
    return diagnosticId(QStringLiteral("BrushNotRestored"));
}

DiagnosticId restorationUnavailable()
{
    return diagnosticId(QStringLiteral("RestorationUnavailable"));
}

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

DiagnosticId contextThreadRequired()
{
    return diagnosticId(QStringLiteral("ContextThreadRequired"));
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
using Targets = std::vector<PaletteTarget>;

Diagnostic diagnostic(const DiagnosticId &id,
                      DiagnosticSeverity severity,
                      const QString &message,
                      const DiagnosticArguments &arguments = {})
{
    return Diagnostic::create(id, severity, message, arguments).value();
}

Diagnostic errorDiagnostic(const DiagnosticId &id, const QString &message, const DiagnosticArguments &arguments = {})
{
    return diagnostic(id, DiagnosticSeverity::Error, message, arguments);
}

Result<Mapping> reject(const DiagnosticId &id, const QString &message, const DiagnosticArguments &arguments = {})
{
    return Result<Mapping>::failure(errorDiagnostic(id, message, arguments));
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

Diagnostic invalidConstraint(const PaletteTarget &target)
{
    return errorDiagnostic(WidgetPaletteDiagnostics::invalidConstraintTarget(),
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

// QImage 纹理可能借用宿主的可写内存，复核前须固定原画刷和适用条件。
QBrush brushRecord(const QBrush &brush)
{
    QBrush copy = brush;
    if (brush.style() == Qt::TexturePattern)
    {
        copy.setTextureImage(brush.textureImage().copy());
    }
    return copy;
}

void setBrush(QPalette &palette, const PaletteTarget &target, const QBrush &brush)
{
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
    // Qt 5 文字角色可能派生占位文字；同时保留其内容和显式设置状态。
    if (target.m_role == QPalette::Text || target.m_role == QPalette::WindowText ||
        target.m_role == QPalette::ButtonText)
    {
        const QBrush placeholder = palette.brush(target.m_group, QPalette::PlaceholderText);
        const uint original = palette.resolve();
        palette.setBrush(target.m_group, QPalette::PlaceholderText, placeholder);
        const uint temporary = palette.resolve() & ~original;
        palette.setBrush(target.m_group, target.m_role, brush);
        palette.setBrush(target.m_group, QPalette::PlaceholderText, placeholder);
        palette.resolve(palette.resolve() & ~temporary);
        return;
    }
#endif
    palette.setBrush(target.m_group, target.m_role, brush);
}

// 只冻结报告，不用重建的画刷覆盖应用中的未选资源。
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
            setBrush(record, {colorGroup, colorRole}, brushRecord(brush));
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

template <typename Operation, typename Entry>
void observeImpacts(Operation &result,
                    const std::vector<Entry> &targets,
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

template <typename Operation, typename Entry>
void checkImpacts(Operation &result,
                  const PaletteConditions &conditions,
                  const std::vector<Entry> &targets,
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

std::optional<Diagnostic> checkConditions(const PaletteConditions &conditions)
{
    const QApplication *app = qobject_cast<QApplication *>(QCoreApplication::instance());
    if (!app)
    {
        return errorDiagnostic(WidgetPaletteDiagnostics::applicationRequired(),
                               QStringLiteral("A QApplication instance is required."));
    }
    if (app->thread() != QThread::currentThread())
    {
        return errorDiagnostic(WidgetPaletteDiagnostics::guiThreadRequired(),
                               QStringLiteral("Check the palette on the GUI thread."));
    }
    if (conditions.m_invalidation)
    {
        switch (*conditions.m_invalidation)
        {
            case PaletteInvalidation::WriteTargetInvalid:
                return errorDiagnostic(WidgetPaletteDiagnostics::writeTargetInvalid(),
                                       QStringLiteral("The palette write target is invalid."));
            case PaletteInvalidation::RequestReplaced:
                return errorDiagnostic(WidgetPaletteDiagnostics::requestReplaced(),
                                       QStringLiteral("The host selected another palette request."));
            case PaletteInvalidation::RequestExpired:
                return errorDiagnostic(WidgetPaletteDiagnostics::requestExpired(),
                                       QStringLiteral("The palette request expired."));
            case PaletteInvalidation::AuthorizationRevoked:
                return errorDiagnostic(WidgetPaletteDiagnostics::authorizationRevoked(),
                                       QStringLiteral("Palette authorization was revoked."));
        }
        return errorDiagnostic(WidgetPaletteDiagnostics::requestNotCurrent(),
                               QStringLiteral("Unknown invalidation reason."));
    }
    if (!conditions.m_authorization)
    {
        return errorDiagnostic(WidgetPaletteDiagnostics::paletteAuthorizationRequired(),
                               QStringLiteral("Explicit palette authorization is required."));
    }
    if (conditions.m_authorization->m_application != app)
    {
        return errorDiagnostic(WidgetPaletteDiagnostics::applicationNotAuthorized(),
                               QStringLiteral("Authorization must cover the current application."));
    }
    if (!conditions.m_current)
    {
        return errorDiagnostic(WidgetPaletteDiagnostics::requestNotCurrent(),
                               QStringLiteral("The request must still be current."));
    }
    if (conditions.m_scope != PaletteScope::Application)
    {
        return errorDiagnostic(WidgetPaletteDiagnostics::applicationScopeOnly(),
                               QStringLiteral("Only application-wide palette changes are supported."));
    }
    if (conditions.m_requireIsolation || (conditions.m_preserveFont && !conditions.m_canPreserveFont))
    {
        return errorDiagnostic(
            WidgetPaletteDiagnostics::isolationUnavailable(),
            QStringLiteral("Application palette changes can affect other widgets and style defaults."));
    }
    if (conditions.m_requiredAdditionalWrite)
    {
        const DiagnosticArgumentsCreationResult arguments =
            DiagnosticArguments::create({{QStringLiteral("requiredWrite"), *conditions.m_requiredAdditionalWrite}});
        return errorDiagnostic(WidgetPaletteDiagnostics::additionalWriteRequired(),
                               QStringLiteral("An extra write outside the mapping requires separate authorization."),
                               *arguments.valueOrNull());
    }
    return std::nullopt;
}

Diagnostic unconfirmedRequest()
{
    return errorDiagnostic(WidgetPaletteDiagnostics::requestNotCurrent(),
                           QStringLiteral("Cannot confirm the current palette request."));
}

std::optional<PaletteConditions> confirmConditions(const PaletteConditions &conditions,
                                                   const std::function<PaletteConditions()> &recheck)
{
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
        return std::nullopt;
    }
    latest->m_preserveFont = preserveFont || latest->m_preserveFont;
    latest->m_preserveBrushes.insert(latest->m_preserveBrushes.end(), preserveBrushes.begin(), preserveBrushes.end());
    latest->m_preserveGradients.insert(
        latest->m_preserveGradients.end(), preserveGradients.begin(), preserveGradients.end());
    return latest;
}

template <typename Entry>
std::optional<Diagnostic> checkEffects(const PaletteConditions &conditions,
                                       const std::vector<Entry> &targets,
                                       QVector<Diagnostic> &impacts)
{
    for (const PaletteTarget &target : conditions.m_preserveBrushes)
    {
        if (!concrete(target))
        {
            return invalidConstraint(target);
        }
        if (!contains(conditions.m_canPreserveBrushes, target) || contains(targets, target))
        {
            return errorDiagnostic(WidgetPaletteDiagnostics::isolationUnavailable(),
                                   QStringLiteral("Cannot guarantee brush isolation."),
                                   location(target));
        }
    }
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
                return errorDiagnostic(WidgetPaletteDiagnostics::fontEffectNotAccepted(),
                                       QStringLiteral("An unavoidable font change requires acceptance."));
            }
            if (conditions.m_preserveFont)
            {
                return errorDiagnostic(WidgetPaletteDiagnostics::isolationUnavailable(),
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
                return errorDiagnostic(WidgetPaletteDiagnostics::effectNotAccepted(),
                                       QStringLiteral("An unavoidable palette effect requires acceptance."),
                                       arguments);
            }
            if (contains(conditions.m_preserveBrushes, effect.m_target) ||
                (contains(conditions.m_preserveGradients, effect.m_target) &&
                 QApplication::palette().brush(effect.m_target.m_group, effect.m_target.m_role).gradient()))
            {
                return errorDiagnostic(WidgetPaletteDiagnostics::isolationUnavailable(),
                                       QStringLiteral("An unavoidable effect conflicts with brush isolation."),
                                       arguments);
            }
            impacts.append(diagnostic(WidgetPaletteDiagnostics::expectedEffect(),
                                      DiagnosticSeverity::Info,
                                      QStringLiteral("A palette side effect is expected."),
                                      arguments));
        }
    }
    return std::nullopt;
}

Result<Targets> checkRestoration(const std::vector<PaletteImpact> &impacts, const PaletteConditions &conditions)
{
    if (const std::optional<Diagnostic> reason = checkConditions(conditions))
    {
        return Result<Targets>::failure(*reason);
    }
    for (const PaletteTarget &target : conditions.m_preserveGradients)
    {
        if (!concrete(target))
        {
            return Result<Targets>::failure(invalidConstraint(target));
        }
    }
    const QPalette current = QApplication::palette();
    Targets targets;
    for (const PaletteImpact &impact : impacts)
    {
        const PaletteTarget target = impact.m_target;
        if (!concrete(target))
        {
            return Result<Targets>::failure(invalidConstraint(target));
        }
        QString reason;
        if (!contains(conditions.m_authorization->m_targets, target))
        {
            reason = QStringLiteral("TargetNotAuthorized");
        }
        else if (impact.m_readbackLimit)
        {
            reason = QStringLiteral("ImpactUnconfirmed");
        }
        else if (contains(targets, target))
        {
            reason = QStringLiteral("DuplicateTarget");
        }
        else if (!sameBrush(current.brush(target.m_group, target.m_role), impact.m_after))
        {
            reason = QStringLiteral("BrushChanged");
        }
        if (!reason.isEmpty())
        {
            return Result<Targets>::failure(errorDiagnostic(WidgetPaletteDiagnostics::restorationUnavailable(),
                                                            QStringLiteral("Cannot restore this palette brush."),
                                                            location(target, reason)));
        }
        if (contains(conditions.m_preserveGradients, target))
        {
            return Result<Targets>::failure(
                errorDiagnostic(WidgetPaletteDiagnostics::isolationUnavailable(),
                                QStringLiteral("Restoration conflicts with gradient preservation."),
                                location(target)));
        }
        targets.push_back(target);
    }
    QVector<Diagnostic> reports;
    if (const std::optional<Diagnostic> reason = checkEffects(conditions, targets, reports))
    {
        return Result<Targets>::failure(*reason);
    }
    return Result<Targets>::success(targets, reports);
}

PaletteApplicationResult::Status completion(bool satisfied, bool unmet, bool unconfirmed)
{
    using Status = PaletteApplicationResult::Status;
    if (unconfirmed)
    {
        return Status::Unconfirmed;
    }
    if (satisfied && unmet)
    {
        return Status::PartiallyApplied;
    }
    return satisfied ? Status::Applied : Status::NotSatisfied;
}

struct PaletteWrite final
{
    QPalette m_before;
    QPalette m_actual;
    bool m_fontChanged;
};

PaletteWrite submitPalette(const QPalette &input, const QPalette &candidate, std::optional<QPalette> &submitted)
{
    const QPalette before = paletteRecord(input);
    submitted = paletteRecord(candidate);
    const QFont font = QApplication::font();
    QApplication::setPalette(candidate);
    const QPalette actual = paletteRecord(QApplication::palette());
    return {before, actual, font != QApplication::font()};
}
} // namespace

Result<Mapping> preflightPalette(const ThemeSnapshot &snapshot,
                                 const Mapping &mapping,
                                 const PaletteConditions &conditions)
{
    if (const std::optional<Diagnostic> reason = checkConditions(conditions))
    {
        return Result<Mapping>::failure(*reason);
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
            return Result<Mapping>::failure(invalidConstraint(target));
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
    if (const std::optional<Diagnostic> reason = checkEffects(conditions, targets, impacts))
    {
        return Result<Mapping>::failure(*reason);
    }
    return Result<Mapping>::success(targets, impacts);
}

namespace
{
PaletteApplicationResult applyChecked(const ThemeSnapshot &snapshot,
                                      const Mapping &mapping,
                                      const PaletteConditions &conditions,
                                      const std::function<PaletteConditions()> &recheck)
{
    using Status = PaletteApplicationResult::Status;
    const std::optional<PaletteConditions> latest = confirmConditions(conditions, recheck);
    if (!latest)
    {
        return {Status::Rejected, {}, {unconfirmedRequest()}};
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
    const PaletteWrite write = submitPalette(input, candidate.value(), result.m_submitted);
    bool satisfied = false;
    bool unmet = false;
    bool unconfirmed = false;
    for (PaletteObservation &target : result.m_targets)
    {
        target.m_actual = write.m_actual.brush(target.m_mapping.m_group, target.m_mapping.m_role);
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
    result.m_status = completion(satisfied, unmet, unconfirmed);
    checkImpacts(result, *latest, targets, write.m_before, write.m_actual, write.m_fontChanged);
    return result;
}
} // namespace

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
    return applyChecked(snapshot, mapping, conditions, recheck);
}

PaletteSwitchResult switchPalette(ThemeContext &context,
                                  ThemeState candidate,
                                  Mapping mapping,
                                  PaletteConditions conditions,
                                  std::function<PaletteConditions()> recheck,
                                  std::function<void(const PaletteApplicationResult &)> completed)
{
    PaletteSwitchResult result{preflightPalette(candidate.snapshot(), mapping, conditions), std::nullopt, std::nullopt};
    if (!result.m_preflight.hasValue())
    {
        return result;
    }
    if (context.thread() != QThread::currentThread())
    {
        return {reject(WidgetPaletteDiagnostics::contextThreadRequired(),
                       QStringLiteral("The theme context must belong to the GUI thread.")),
                std::nullopt,
                std::nullopt};
    }
    const auto apply = [&result, &candidate, &mapping, &conditions, &recheck, &completed]() noexcept
    {
        result.m_application = applyChecked(candidate.snapshot(), mapping, conditions, recheck);
        if (completed)
        {
            try
            {
                completed(*result.m_application);
            }
            catch (...)
            {
                // 观察者不能改变已确定的后端结果或阻止主题发布。
            }
        }
    };
    result.m_submission = ThemeTransaction::submit(context, candidate, apply);
    return result;
}

PaletteRestorationResult restorePalette(const std::vector<PaletteImpact> &selected,
                                        const PaletteConditions &conditions,
                                        std::function<PaletteConditions()> recheck)
{
    using Status = PaletteApplicationResult::Status;
    const Result<Targets> initial = checkRestoration(selected, conditions);
    if (!initial.hasValue())
    {
        return {Status::Rejected, {}, initial.diagnostics()};
    }
    std::vector<PaletteImpact> impacts = selected;
    for (PaletteImpact &impact : impacts)
    {
        impact.m_before = brushRecord(impact.m_before);
        impact.m_after = brushRecord(impact.m_after);
    }
    const std::optional<PaletteConditions> latest = confirmConditions(conditions, recheck);
    if (!latest)
    {
        return {Status::Rejected, {}, {unconfirmedRequest()}};
    }
    const Result<Targets> current = checkRestoration(impacts, *latest);
    if (!current.hasValue())
    {
        return {Status::Rejected, {}, current.diagnostics()};
    }
    PaletteRestorationResult result{Status::NoTargets, {}, current.diagnostics()};
    if (impacts.empty())
    {
        return result;
    }
    if (std::all_of(impacts.begin(),
                    impacts.end(),
                    [](const PaletteImpact &impact) { return sameBrush(impact.m_before, impact.m_after); }))
    {
        result.m_status = Status::AlreadySatisfied;
        return result;
    }
    const QPalette input = QApplication::palette();
    QPalette candidate = input;
    for (const PaletteImpact &impact : impacts)
    {
        setBrush(candidate, impact.m_target, impact.m_before);
    }
    const PaletteWrite write = submitPalette(input, candidate, result.m_submitted);
    using Outcome = PaletteRestoration::Outcome;
    bool restored = false;
    bool unconfirmed = false;
    bool unmet = false;
    for (const PaletteImpact &impact : impacts)
    {
        const PaletteTarget target = impact.m_target;
        const QBrush &actual = write.m_actual.brush(target.m_group, target.m_role);
        Outcome outcome = Outcome::Restored;
        const std::optional<QString> limit = readbackLimit(*latest, target);
        if (limit)
        {
            unconfirmed = true;
            outcome = Outcome::Unconfirmed;
            result.m_diagnostics.append(errorDiagnostic(WidgetPaletteDiagnostics::brushUnconfirmed(),
                                                        QStringLiteral("Cannot reliably confirm the restored brush."),
                                                        location(target, limit)));
        }
        else if (sameBrush(impact.m_before, actual))
        {
            restored = true;
        }
        else
        {
            unmet = true;
            outcome = Outcome::NotRestored;
            result.m_diagnostics.append(
                errorDiagnostic(WidgetPaletteDiagnostics::brushNotRestored(),
                                QStringLiteral("The application brush differs from its original value."),
                                location(target)));
        }
        result.m_targets.push_back({outcome, target, impact.m_before, actual, limit});
    }
    result.m_status = completion(restored, unmet, unconfirmed);
    checkImpacts(result, *latest, current.value(), write.m_before, write.m_actual, write.m_fontChanged);
    return result;
}
} // namespace x76c::style::widgets
