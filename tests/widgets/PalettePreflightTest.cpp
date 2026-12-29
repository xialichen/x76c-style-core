#include <x76c/style/Diagnostic.h>
#include <x76c/style/DiagnosticArguments.h>
#include <x76c/style/PaletteMapping.h>
#include <x76c/style/Result.h>
#include <x76c/style/ThemeChangeSet.h>
#include <x76c/style/ThemeContext.h>
#include <x76c/style/ThemeDefinition.h>
#include <x76c/style/ThemePreparation.h>
#include <x76c/style/ThemeSnapshot.h>
#include <x76c/style/ThemeState.h>
#include <x76c/style/ThemeStateChange.h>
#include <x76c/style/ThemeSubmissionResult.h>
#include <x76c/style/TokenId.h>
#include <x76c/style/widgets/PaletteApplication.h>
#include <x76c/style/widgets/PalettePreflight.h>
#include <x76c/style/widgets/PaletteSwitch.h>

#include "../core/PaletteMappingSamples.h"

#include "../../examples/BusinessStyleHost/PaletteChecks.h"

#include <QApplication>
#include <QBrush>
#include <QChar>
#include <QColor>
#include <QCommonStyle>
#include <QCoreApplication>
#include <QEvent>
#include <QFont>
#include <QImage>
#include <QLinearGradient>
#include <QMetaObject>
#include <QObject>
#include <QPalette>
#include <QRgb>
#include <QRgba64>
#include <QStyle>
#include <QTransform>
#include <QWidget>
#include <QtGlobal>

#include <QString>

#include <algorithm>
#include <cstddef>
#include <cstring>
#include <future>
#include <optional>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <vector>

#define CHECK(condition)                                                                                               \
    do                                                                                                                 \
    {                                                                                                                  \
        if (!(condition))                                                                                              \
        {                                                                                                              \
            qFatal("%s:%d: %s", __FILE__, __LINE__, #condition);                                                       \
        }                                                                                                              \
    } while (false)

namespace
{
using namespace x76c::style;
using x76c::style::examples::matchesSubmission;
using namespace x76c::style::widgets;
using namespace x76c::style::tests::samples;

using Mapping = std::vector<PaletteMappingEntry>;
const Mapping SELECTION{{ACCENT, QPalette::Active, QPalette::Highlight},
                        {DISABLED_SELECTION, QPalette::Active, QPalette::HighlightedText},
                        {INACTIVE_SELECTION, QPalette::Inactive, QPalette::Highlight}};

PaletteConditions allowed(QApplication &app)
{
    PaletteConditions conditions;
    conditions.m_current = true;
    conditions.m_authorization = PaletteAuthorization{&app,
                                                      {{QPalette::Active, QPalette::Highlight},
                                                       {QPalette::Active, QPalette::HighlightedText},
                                                       {QPalette::Inactive, QPalette::Highlight}}};
    return conditions;
}

struct Observer final : QWidget
{
    bool event(QEvent *event) override
    {
        if (event->type() == QEvent::ApplicationPaletteChange || event->type() == QEvent::PaletteChange)
        {
            ++m_changes;
        }
        return QWidget::event(event);
    }

    int m_changes = 0;
};

Diagnostic rejected(const Result<Mapping> &result, const DiagnosticId &id)
{
    CHECK(!result.hasValue() && result.failureReason());
    const Diagnostic &reason = *result.failureReason();
    CHECK(reason.id() == id);
    CHECK(reason.severity() == DiagnosticSeverity::Error);
    return reason;
}

template <typename T> T argument(const Diagnostic &report, const QString &name)
{
    const DiagnosticArgumentValue *value = report.arguments().find(name);
    CHECK(value && value->getIf<T>());
    return *value->getIf<T>();
}

void checkTarget(const Diagnostic &reason, const PaletteMappingEntry &entry)
{
    CHECK(argument<QString>(reason, QStringLiteral("tokenId")) == entry.m_source.toString());
    CHECK(argument<qint64>(reason, QStringLiteral("group")) == entry.m_group);
    CHECK(argument<qint64>(reason, QStringLiteral("role")) == entry.m_role);
}

void checkConflict(const Result<Mapping> &result, const PaletteMappingEntry &first, const TokenId &other)
{
    CHECK(result.failureReason() && result.failureReason()->id() == PaletteDiagnostics::sourceConflict());
    checkTarget(*result.failureReason(), first);
    CHECK(argument<QString>(*result.failureReason(), QStringLiteral("otherTokenId")) == other.toString());
}

void checkInvalidMapping(QApplication &app)
{
    const ThemeSnapshot snapshot =
        ThemePreparation::prepareDeclarations(
            {{ACCENT, selectionColor(QStringLiteral("#800080"))},
             {INACTIVE_SELECTION, selectionColor(QStringLiteral("#888888"))},
             {DISABLED_SELECTION, selectionColor(QStringLiteral("#ffffff"))},
             {ANIMATION, TokenDefinition::literal(150, builtIn(QStringLiteral("Duration")))}})
            .snapshot()
            .value();
    PaletteConditions conditions = allowed(app);
    conditions.m_authorization->m_targets.emplace_back(QPalette::Disabled, QPalette::Highlight);
    for (const TokenId &source : {BACKGROUND, ANIMATION})
    {
        Mapping mapping = SELECTION;
        mapping.emplace_back(source, QPalette::Disabled, QPalette::Highlight);
        const Result<Mapping> result = preflightPalette(snapshot, mapping, conditions);
        CHECK(!result.hasValue() && result.failureReason());
        const Diagnostic &reason = *result.failureReason();
        CHECK(reason.id() ==
              (source == BACKGROUND ? PaletteDiagnostics::missingValue() : PaletteDiagnostics::typeMismatch()));
        checkTarget(reason, mapping.back());
        if (source == ANIMATION)
        {
            CHECK(argument<QString>(reason, QStringLiteral("actualLocalName")) == QStringLiteral("Duration"));
        }
    }
    for (const bool allGroups : {false, true})
    {
        Mapping overlap = SELECTION;
        overlap.emplace_back(ACCENT, QPalette::Inactive, QPalette::Highlight);
        if (allGroups)
        {
            overlap.emplace_back(ACCENT, QPalette::Disabled, QPalette::Highlight);
        }
        const Result<Mapping> conflict = preflightPalette(snapshot, overlap, conditions);
        checkConflict(conflict, {ACCENT, QPalette::Inactive, QPalette::Highlight}, INACTIVE_SELECTION);
    }
    Mapping incomplete = SELECTION;
    incomplete.emplace_back(ACCENT, QPalette::Current, QPalette::Highlight);
    const Result<Mapping> invalid = preflightPalette(snapshot, incomplete, conditions);
    CHECK(invalid.failureReason() && invalid.failureReason()->id() == PaletteDiagnostics::invalidTarget());
    checkTarget(*invalid.failureReason(), incomplete.back());
    for (const HighlightConflict &conflict : highlightConflicts())
    {
        const Result<Mapping> result = preflightPalette(conflict.m_snapshot, conflict.m_mapping, conditions);
        checkConflict(result, conflict.m_first, conflict.m_other);
    }
}

void checkEqualSources(QApplication &app)
{
    // PAL-76：两个独立来源均与实际目标同色，不能按已满足短路。
    const TokenDefinition blue = selectionColor(QStringLiteral("#0000ff"));
    const ThemeSnapshot snapshot =
        ThemePreparation::prepareDeclarations({{ACCENT, blue}, {BACKGROUND, blue}}).snapshot().value();
    const Mapping mapping{SELECTION.front(), {BACKGROUND, QPalette::Active, QPalette::Highlight}};
    const Result<Mapping> conflict = preflightPalette(snapshot, mapping, allowed(app));
    checkConflict(conflict, mapping.front(), BACKGROUND);
}

void checkDiagnosticIds()
{
    const QString domain = QStringLiteral("x76c.style.widgets.palette");
    CHECK(WidgetPaletteDiagnostics::invalidConstraintTarget() ==
          DiagnosticId::create(domain, QStringLiteral("InvalidConstraintTarget")).value());
    CHECK(WidgetPaletteDiagnostics::applicationRequired() ==
          DiagnosticId::create(domain, QStringLiteral("ApplicationRequired")).value());
    CHECK(WidgetPaletteDiagnostics::guiThreadRequired() ==
          DiagnosticId::create(domain, QStringLiteral("GuiThreadRequired")).value());
    CHECK(WidgetPaletteDiagnostics::paletteAuthorizationRequired() ==
          DiagnosticId::create(domain, QStringLiteral("PaletteAuthorizationRequired")).value());
    CHECK(WidgetPaletteDiagnostics::applicationNotAuthorized() ==
          DiagnosticId::create(domain, QStringLiteral("ApplicationNotAuthorized")).value());
    CHECK(WidgetPaletteDiagnostics::writeTargetInvalid() ==
          DiagnosticId::create(domain, QStringLiteral("WriteTargetInvalid")).value());
    CHECK(WidgetPaletteDiagnostics::requestReplaced() ==
          DiagnosticId::create(domain, QStringLiteral("RequestReplaced")).value());
    CHECK(WidgetPaletteDiagnostics::requestExpired() ==
          DiagnosticId::create(domain, QStringLiteral("RequestExpired")).value());
    CHECK(WidgetPaletteDiagnostics::authorizationRevoked() ==
          DiagnosticId::create(domain, QStringLiteral("AuthorizationRevoked")).value());
    CHECK(WidgetPaletteDiagnostics::requestNotCurrent() ==
          DiagnosticId::create(domain, QStringLiteral("RequestNotCurrent")).value());
    CHECK(WidgetPaletteDiagnostics::applicationScopeOnly() ==
          DiagnosticId::create(domain, QStringLiteral("ApplicationScopeOnly")).value());
    CHECK(WidgetPaletteDiagnostics::isolationUnavailable() ==
          DiagnosticId::create(domain, QStringLiteral("IsolationUnavailable")).value());
    CHECK(WidgetPaletteDiagnostics::additionalWriteRequired() ==
          DiagnosticId::create(domain, QStringLiteral("AdditionalWriteRequired")).value());
    CHECK(WidgetPaletteDiagnostics::targetNotAuthorized() ==
          DiagnosticId::create(domain, QStringLiteral("TargetNotAuthorized")).value());
    CHECK(WidgetPaletteDiagnostics::gradientNotPreservable() ==
          DiagnosticId::create(domain, QStringLiteral("GradientNotPreservable")).value());
    CHECK(WidgetPaletteDiagnostics::applicationPalettePropagation() ==
          DiagnosticId::create(domain, QStringLiteral("ApplicationPalettePropagation")).value());
    CHECK(WidgetPaletteDiagnostics::effectNotAccepted() ==
          DiagnosticId::create(domain, QStringLiteral("EffectNotAccepted")).value());
    CHECK(WidgetPaletteDiagnostics::expectedEffect() ==
          DiagnosticId::create(domain, QStringLiteral("ExpectedEffect")).value());
}

void checkAuthorization(QApplication &app)
{
    const Mapping active{SELECTION.front()};
    const ThemeSnapshot blue = snapshotA();
    CHECK(QApplication::palette().color(QPalette::Active, QPalette::Highlight) == QColor(Qt::blue));
    const Result<QPalette> preview = generatePalette(blue, active, QApplication::palette());
    CHECK(preview.hasValue() && preview.value() == QApplication::palette());
    PaletteConditions conditions = allowed(app);
    conditions.m_authorization.reset();
    rejected(preflightPalette(selectionSnapshot(), SELECTION, conditions),
             WidgetPaletteDiagnostics::paletteAuthorizationRequired());
    rejected(preflightPalette(blue, active, conditions), WidgetPaletteDiagnostics::paletteAuthorizationRequired());
    conditions = allowed(app);
    conditions.m_authorization->m_application = nullptr;
    rejected(preflightPalette(blue, active, conditions), WidgetPaletteDiagnostics::applicationNotAuthorized());
    conditions = allowed(app);
    conditions.m_current = false;
    rejected(preflightPalette(blue, active, conditions), WidgetPaletteDiagnostics::requestNotCurrent());
}

template <typename T, typename = void> constexpr bool ACCEPTS_EMPTY_GROUP = false;
template <typename T> constexpr bool ACCEPTS_EMPTY_GROUP<T, std::void_t<decltype(T({}, QPalette::Highlight))>> = true;
template <typename T, typename = void> constexpr bool ACCEPTS_EMPTY_ROLE = false;
template <typename T> constexpr bool ACCEPTS_EMPTY_ROLE<T, std::void_t<decltype(T(QPalette::Active, {}))>> = true;
static_assert(!ACCEPTS_EMPTY_GROUP<PaletteTarget> && !ACCEPTS_EMPTY_ROLE<PaletteTarget>);
static_assert(!std::is_constructible_v<PaletteMappingEntry, TokenId, QPalette::ColorRole>);

void checkCoverage(QApplication &app)
{
    PaletteConditions conditions = allowed(app);
    const ThemeSnapshot snapshot = selectionSnapshot();
    const Result<Mapping> passed = preflightPalette(snapshot, SELECTION, conditions);
    conditions.m_authorization->m_targets.pop_back();
    checkTarget(
        rejected(preflightPalette(snapshot, SELECTION, conditions), WidgetPaletteDiagnostics::targetNotAuthorized()),
        SELECTION.back());
    CHECK(passed.hasValue());
    conditions.m_authorization->m_targets = {{QPalette::Inactive, QPalette::Highlight},
                                             {QPalette::Active, QPalette::HighlightedText},
                                             {QPalette::All, QPalette::Highlight}};
    checkTarget(rejected(preflightPalette(snapshotA(), {SELECTION.front()}, conditions),
                         WidgetPaletteDiagnostics::targetNotAuthorized()),
                SELECTION.front());
}

void checkGradient(QApplication &app, Observer &observer)
{
    QPalette input = QApplication::palette();
    input.setBrush(QPalette::Active, QPalette::Highlight, blueGradient());
    QApplication::setPalette(input);
    QCoreApplication::sendPostedEvents(nullptr, QEvent::ApplicationPaletteChange);
    const int changes = observer.m_changes;
    PaletteConditions conditions = allowed(app);
    CHECK(preflightPalette(selectionSnapshot(), SELECTION, conditions).hasValue());
    conditions.m_preserveGradients = {{QPalette::Active, QPalette::Highlight}};
    checkTarget(rejected(preflightPalette(selectionSnapshot(), SELECTION, conditions),
                         WidgetPaletteDiagnostics::gradientNotPreservable()),
                SELECTION.front());
    conditions.m_preserveGradients = {{QPalette::All, QPalette::Highlight}};
    rejected(preflightPalette(selectionSnapshot(), SELECTION, conditions),
             WidgetPaletteDiagnostics::invalidConstraintTarget());
    QCoreApplication::sendPostedEvents(nullptr, QEvent::ApplicationPaletteChange);
    CHECK(observer.m_changes == changes && QApplication::palette() == input);
}

void checkScope(QApplication &app)
{
    PaletteConditions conditions = allowed(app);
    conditions.m_scope = PaletteScope::Local;
    rejected(preflightPalette(selectionSnapshot(), SELECTION, conditions),
             WidgetPaletteDiagnostics::applicationScopeOnly());
    conditions.m_scope = PaletteScope::Application;
    conditions.m_requireIsolation = true;
    rejected(preflightPalette(selectionSnapshot(), SELECTION, conditions),
             WidgetPaletteDiagnostics::isolationUnavailable());
    conditions.m_requireIsolation = false;
    conditions.m_requiredAdditionalWrite = QStringLiteral("Font");
    const Diagnostic reason = rejected(preflightPalette(selectionSnapshot(), SELECTION, conditions),
                                       WidgetPaletteDiagnostics::additionalWriteRequired());
    CHECK(argument<QString>(reason, QStringLiteral("requiredWrite")) == QStringLiteral("Font"));
}

void checkEffects(QApplication &app)
{
    PaletteConditions conditions = allowed(app);
    conditions.m_effects = {{{QPalette::Active, QPalette::WindowText}, false}};
    const Diagnostic reason = rejected(preflightPalette(selectionSnapshot(), SELECTION, conditions),
                                       WidgetPaletteDiagnostics::effectNotAccepted());
    CHECK(argument<qint64>(reason, QStringLiteral("group")) == QPalette::Active);
    CHECK(argument<qint64>(reason, QStringLiteral("role")) == QPalette::WindowText);
    conditions.m_effects.front().m_accepted = true;
    PaletteConditions invalid = conditions;
    invalid.m_effects.front().m_target.m_role = QPalette::NoRole;
    rejected(preflightPalette(selectionSnapshot(), SELECTION, invalid),
             WidgetPaletteDiagnostics::invalidConstraintTarget());
    const Result<Mapping> result = preflightPalette(selectionSnapshot(), SELECTION, conditions);
    CHECK(result.hasValue() && result.value().size() == 3);
    bool reported = false;
    for (const Diagnostic &report : result.diagnostics())
    {
        if (report.id() == WidgetPaletteDiagnostics::expectedEffect())
        {
            CHECK(argument<qint64>(report, QStringLiteral("role")) == QPalette::WindowText);
            reported = true;
        }
    }
    CHECK(reported);
    const PaletteMappingEntry text(ACCENT, QPalette::Active, QPalette::WindowText);
    checkTarget(rejected(preflightPalette(selectionSnapshot(), {text}, conditions),
                         WidgetPaletteDiagnostics::targetNotAuthorized()),
                text);
}

void checkSelection(QApplication &app)
{
    Mapping mapping = SELECTION;
    mapping.push_back(SELECTION.front());
    const Result<Mapping> result = preflightPalette(selectionSnapshot(), mapping, allowed(app));
    CHECK(result.hasValue() && result.value().size() == 3);
    CHECK(!result.diagnostics().empty() &&
          result.diagnostics().front().id() == WidgetPaletteDiagnostics::applicationPalettePropagation());
}

void checkDenied(const PaletteApplicationResult &result, const DiagnosticId &reason)
{
    CHECK(result.m_status == PaletteApplicationResult::Status::Rejected && !result.wrotePalette());
    CHECK(result.m_targets.empty() && result.m_diagnostics.size() == 1);
    CHECK(result.m_diagnostics.front().id() == reason &&
          result.m_diagnostics.front().severity() == DiagnosticSeverity::Error);
}

const PaletteTarget BODY{QPalette::Active, QPalette::WindowText};

void checkImpactRefusal(QApplication &app)
{
    PaletteConditions initial = allowed(app);
    initial.m_effects = {{BODY, false}};
    const auto apply = [&initial](const PaletteConditions &latest)
    { return applyPalette(selectionSnapshot(), SELECTION, initial, [&latest]() { return latest; }); };
    checkDenied(apply(allowed(app)), WidgetPaletteDiagnostics::effectNotAccepted());
    initial.m_effects.front().m_accepted = true;
    PaletteConditions latest = initial;
    latest.m_effects.front().m_accepted = false;
    checkDenied(apply(latest), WidgetPaletteDiagnostics::effectNotAccepted());
    latest = initial;
    QString required = QStringLiteral("Font");
    latest.m_requiredAdditionalWrite = QString::fromRawData(required.data(), required.size());
    const PaletteApplicationResult denied = apply(latest);
    required[0] = QChar(u'X');
    checkDenied(denied, WidgetPaletteDiagnostics::additionalWriteRequired());
    CHECK(argument<QString>(denied.m_diagnostics.front(), QStringLiteral("requiredWrite")) == QStringLiteral("Font"));
}

void checkFontCapability(QApplication &app)
{
    PaletteConditions initial = allowed(app);
    initial.m_preserveFont = true;
    initial.m_canPreserveFont = true;
    CHECK(preflightPalette(selectionSnapshot(), SELECTION, initial).hasValue());
    const PaletteApplicationResult result =
        applyPalette(selectionSnapshot(), SELECTION, initial, [&app]() { return allowed(app); });
    checkDenied(result, WidgetPaletteDiagnostics::isolationUnavailable());
}

void checkBrushCapability(QApplication &app)
{
    PaletteConditions initial = allowed(app);
    initial.m_preserveBrushes = {BODY};
    initial.m_canPreserveBrushes = {BODY};
    PaletteConditions latest = allowed(app);
    const auto verify = [&initial, &latest](const PaletteTarget &target)
    {
        const PaletteApplicationResult result =
            applyPalette(selectionSnapshot(), SELECTION, initial, [&latest]() { return latest; });
        checkDenied(result, WidgetPaletteDiagnostics::isolationUnavailable());
        const Diagnostic &report = result.m_diagnostics.front();
        CHECK(argument<qint64>(report, QStringLiteral("group")) == target.m_group);
        CHECK(argument<qint64>(report, QStringLiteral("role")) == target.m_role);
    };
    verify(BODY);
    latest.m_canPreserveBrushes = {BODY};
    latest.m_effects = {{BODY, true}};
    verify(BODY);
    latest = allowed(app);
    latest.m_preserveBrushes = {{QPalette::Active, QPalette::Highlight}};
    latest.m_canPreserveBrushes = latest.m_preserveBrushes;
    verify(latest.m_preserveBrushes.front());
    latest.m_preserveBrushes = {{QPalette::All, QPalette::WindowText}};
    rejected(preflightPalette(selectionSnapshot(), SELECTION, latest),
             WidgetPaletteDiagnostics::invalidConstraintTarget());
}

void checkRecheck(QApplication &app)
{
    const PaletteConditions initial = allowed(app);
    const ThemeSnapshot snapshot = selectionSnapshot();
    const Mapping mapping{SELECTION.front()};
    checkDenied(applyPalette(snapshot, mapping, initial, {}), WidgetPaletteDiagnostics::requestNotCurrent());
    checkDenied(applyPalette(
                    snapshot, mapping, initial, []() -> PaletteConditions { throw std::runtime_error("unavailable"); }),
                WidgetPaletteDiagnostics::requestNotCurrent());
    const auto verify = [&snapshot, &mapping, &initial](const PaletteConditions &latest, const DiagnosticId &reason)
    { checkDenied(applyPalette(snapshot, mapping, initial, [&latest]() { return latest; }), reason); };
    PaletteConditions latest = initial;
    latest.m_current = false;
    verify(latest, WidgetPaletteDiagnostics::requestNotCurrent());
    latest = initial;
    latest.m_requireIsolation = true;
    verify(latest, WidgetPaletteDiagnostics::isolationUnavailable());
    latest = initial;
    latest.m_scope = PaletteScope::Local;
    verify(latest, WidgetPaletteDiagnostics::applicationScopeOnly());
    latest = initial;
    latest.m_authorization->m_targets.clear();
    verify(latest, WidgetPaletteDiagnostics::targetNotAuthorized());
    latest.m_authorization->m_application = nullptr;
    verify(latest, WidgetPaletteDiagnostics::applicationNotAuthorized());
    latest.m_authorization.reset();
    verify(latest, WidgetPaletteDiagnostics::paletteAuthorizationRequired());
}

void checkInvalidation(QApplication &app)
{
    const PaletteConditions initial = allowed(app);
    const auto invalidate = [&initial](PaletteInvalidation reason, const DiagnosticId &id)
    {
        const auto recheck = [&initial, reason]()
        {
            PaletteConditions latest = initial;
            latest.m_invalidation = reason;
            return latest;
        };
        checkDenied(applyPalette(selectionSnapshot(), SELECTION, initial, recheck), id);
    };
    invalidate(PaletteInvalidation::RequestExpired, WidgetPaletteDiagnostics::requestExpired());
    invalidate(PaletteInvalidation::WriteTargetInvalid, WidgetPaletteDiagnostics::writeTargetInvalid());
    const auto revoke = [&initial]()
    {
        PaletteConditions latest = initial;
        latest.m_authorization.reset();
        latest.m_invalidation = PaletteInvalidation::AuthorizationRevoked;
        return latest;
    };
    checkDenied(applyPalette(selectionSnapshot(), SELECTION, initial, revoke),
                WidgetPaletteDiagnostics::authorizationRevoked());
}

void checkAuthorizationChanges(QApplication &app, const Observer &observer)
{
    const Mapping pair{SELECTION.front(), SELECTION.back()};
    const PaletteConditions initial = allowed(app);
    const auto activeOnly = [&app]()
    {
        PaletteConditions latest = allowed(app);
        latest.m_authorization->m_targets = {{QPalette::Active, QPalette::Highlight}};
        return latest;
    };
    for (Qt::GlobalColor inactive : {Qt::gray, Qt::green})
    {
        QPalette input = lightPalette();
        input.setColor(QPalette::Inactive, QPalette::Highlight, inactive);
        QApplication::setPalette(input);
        QCoreApplication::sendPostedEvents(nullptr, QEvent::ApplicationPaletteChange);
        const int changes = observer.m_changes;
        const PaletteApplicationResult result = applyPalette(selectionSnapshot(), pair, initial, activeOnly);
        checkDenied(result, WidgetPaletteDiagnostics::targetNotAuthorized());
        checkTarget(result.m_diagnostics.front(), pair.back());
        QCoreApplication::sendPostedEvents(nullptr, QEvent::ApplicationPaletteChange);
        CHECK(observer.m_changes == changes && QApplication::palette() == input);
    }
    QApplication::setPalette(lightPalette());
    QPalette expected = QApplication::palette();
    expected.setColor(QPalette::Active, QPalette::Highlight, QColor(128, 0, 128));
    bool expanded = false;
    const auto allGroups = [&activeOnly, &expanded]()
    {
        PaletteConditions latest = activeOnly();
        latest.m_authorization->m_targets.emplace_back(QPalette::Inactive, QPalette::Highlight);
        latest.m_authorization->m_targets.emplace_back(QPalette::Disabled, QPalette::Highlight);
        expanded = true;
        return latest;
    };
    const PaletteApplicationResult result = applyPalette(selectionSnapshot(), {pair.front()}, activeOnly(), allGroups);
    CHECK(expanded);
    CHECK(result.m_status == PaletteApplicationResult::Status::Applied && result.wrotePalette());
    CHECK(matchesSubmission(result.m_submitted, expected) && QApplication::palette() == expected);
    CHECK(result.m_targets.size() == 1 && result.m_targets.front().satisfied());
    const PaletteMappingEntry &entry = result.m_targets.front().m_mapping;
    CHECK(entry.m_source == ACCENT && entry.m_group == QPalette::Active && entry.m_role == QPalette::Highlight);
}

void checkRequestSnapshot(QApplication &app)
{
    const PaletteConditions initial = allowed(app);
    ThemeSnapshot snapshot = accentSnapshot16(MID_LEVELS);
    Mapping mapping{SELECTION.front()};
    QPalette latest = lightPalette();
    latest.setColor(QPalette::Active, QPalette::Highlight, QColor::fromRgba64(ADJACENT_LEVELS[0]));
    latest.setColor(QPalette::Active, QPalette::Base, Qt::cyan);
    const auto confirmOriginal = [&app, &snapshot, &mapping, &latest]()
    {
        snapshot = selectionSnapshot();
        mapping = SELECTION;
        QApplication::setPalette(latest);
        return allowed(app);
    };
    const PaletteApplicationResult result = applyPalette(snapshot, mapping, initial, confirmOriginal);
    CHECK(result.m_status == PaletteApplicationResult::Status::Applied && result.wrotePalette());
    CHECK(result.m_targets.size() == 1 && result.m_targets.front().satisfied());
    CHECK(result.m_targets.front().m_actual.color().rgba64() == MID_LEVELS);
    CHECK(result.m_submitted->color(QPalette::Active, QPalette::Base) == QColor(Qt::cyan));
}

void checkSolidFill(QApplication &app)
{
    QPalette input = lightPalette();
    const QColor purple(128, 0, 128);
    input.setBrush(QPalette::Active, QPalette::Highlight, QBrush(purple, Qt::Dense3Pattern));
    QApplication::setPalette(input);
    CHECK(QApplication::palette().brush(QPalette::Active, QPalette::Highlight).style() == Qt::Dense3Pattern);
    const PaletteApplicationResult result =
        applyPalette(selectionSnapshot(), {SELECTION.front()}, allowed(app), [&app]() { return allowed(app); });
    CHECK(result.wrotePalette() && result.m_status == PaletteApplicationResult::Status::Applied);
    CHECK(QApplication::palette().brush(QPalette::Active, QPalette::Highlight) == QBrush(purple));
}

struct PaletteProbe final : QCommonStyle
{
    using QCommonStyle::polish;

    void polish(QPalette &palette) override
    {
        ++m_polishes;
        QCommonStyle::polish(palette);
    }

    int m_polishes = 0;
};

void checkExactHighlight(QApplication &app, const QPalette &input, const ThemeSnapshot &snapshot, QRgba64 levels)
{
    using Status = PaletteApplicationResult::Status;
    // 默认构造的 QPalette 可能带入未显式设置的画刷，安装样本时避免被平台默认值覆盖。
    QPalette fixture = input;
    for (const QPalette::ColorGroup group : {QPalette::Active, QPalette::Inactive, QPalette::Disabled})
    {
        for (int index = 0; index < QPalette::NColorRoles; ++index)
        {
            const QPalette::ColorRole role = static_cast<QPalette::ColorRole>(index);
            fixture.setBrush(group, role, input.brush(group, role));
        }
    }
    QApplication::setPalette(fixture);
    const QPalette before = QApplication::palette();
    CHECK(before == input);
    CHECK(before.color(QPalette::Active, QPalette::Highlight).rgba64() ==
          input.color(QPalette::Active, QPalette::Highlight).rgba64());
    QPalette expected = input;
    expected.setBrush(QPalette::Active, QPalette::Highlight, QBrush(QColor::fromRgba64(levels)));
    const auto checkBrush = [levels](const QBrush &brush)
    {
        CHECK(brush.style() == Qt::SolidPattern && brush.transform().isIdentity());
        CHECK(brush.color().isValid() && brush.color().rgba64() == levels);
    };
    const PaletteProbe &probe = dynamic_cast<PaletteProbe &>(*QApplication::style());
    const Mapping mapping{SELECTION.front()};
    const Result<QPalette> preview = generatePalette(snapshot, mapping, before);
    CHECK(preview.hasValue() && preview.value() == expected);
    checkBrush(preview.value().brush(QPalette::Active, QPalette::Highlight));
    for (const Status status : {Status::Applied, Status::AlreadySatisfied})
    {
        const int polishes = probe.m_polishes;
        const PaletteApplicationResult result =
            applyPalette(snapshot, mapping, allowed(app), [&app]() { return allowed(app); });
        CHECK(result.m_status == status && result.wrotePalette() == (status == Status::Applied));
        CHECK((probe.m_polishes > polishes) == result.wrotePalette());
        if (result.wrotePalette())
        {
            CHECK(matchesSubmission(result.m_submitted, expected));
            checkBrush(result.m_submitted->brush(QPalette::Active, QPalette::Highlight));
        }
        CHECK(result.m_targets.size() == 1 && result.m_targets.front().satisfied());
        checkBrush(result.m_targets.front().m_expected);
        checkBrush(result.m_targets.front().m_actual);
        const QPalette actual = QApplication::palette();
        CHECK(actual == expected);
        checkBrush(actual.brush(QPalette::Active, QPalette::Highlight));
    }
}

void checkPrecision(QApplication &app)
{
    checkExactHighlight(app, lightPalette(), accentSnapshot16(PRECISE_LEVELS), PRECISE_LEVELS);
    checkExactHighlight(app, lightPalette(), accentSnapshot16(MID_LEVELS), MID_LEVELS);
    QPalette input = lightPalette();
    input.setColor(QPalette::Active, QPalette::Highlight, QColor::fromRgba64(MID_LEVELS));
    for (const QRgba64 adjacent : ADJACENT_LEVELS)
    {
        checkExactHighlight(app, input, accentSnapshot16(adjacent), adjacent);
    }
}

void checkAlpha(QApplication &app)
{
    const QRgba64 half = QRgba64::fromRgba64(65535, 0, 0, 32768);
    for (const Qt::GlobalColor background : {Qt::black, Qt::white})
    {
        QPalette input = lightPalette();
        input.setColor(QPalette::Active, QPalette::Window, background);
        input.setColor(QPalette::Active, QPalette::Base, background);
        checkExactHighlight(app, input, accentSnapshot(HALF_RED), half);
    }
    QPalette input = lightPalette();
    input.setColor(QPalette::Active, QPalette::Highlight, QColor::fromRgba64(half));
    checkExactHighlight(app, input, accentSnapshot(RED_ALPHA_128), QRgba64::fromRgba64(65535, 0, 0, 32896));
}

void checkTransparentRgb(QApplication &app)
{
    checkExactHighlight(app, lightPalette(), accentSnapshot(CLEAR_RED_INPUT), TRANSPARENT_RED);
    QPalette input = lightPalette();
    input.setColor(QPalette::Active, QPalette::Highlight, QColor::fromRgba64(TRANSPARENT_RED));
    checkExactHighlight(app, input, accentSnapshot(CLEAR_BLUE_INPUT), TRANSPARENT_BLUE);
    input.setBrush(QPalette::Active, QPalette::Highlight, blueGradient());
    checkExactHighlight(app, input, accentSnapshot16(TRANSPARENT_RED), TRANSPARENT_RED);
}

void checkBrushReplacement(QApplication &app)
{
    const QColor purple(128, 0, 128);
    const ThemeSnapshot snapshot = selectionSnapshot();
    for (const QBrush &original : highlightBrushes())
    {
        QPalette input = lightPalette();
        input.setBrush(QPalette::Active, QPalette::Highlight, original);
        checkExactHighlight(app, input, snapshot, purple.rgba64());
    }

    checkExactHighlight(app, texturedPalette(), snapshot, purple.rgba64());
    QLinearGradient gradient;
    gradient.setColorAt(0, purple);
    gradient.setColorAt(1, purple);
    QImage tile(2, 2, QImage::Format_ARGB32);
    tile.fill(purple);
    for (QBrush original : {QBrush(gradient), QBrush(tile), QBrush(Qt::DiagCrossPattern)})
    {
        // 连画刷自身的颜色也与目标相同，不能只比较 color()。
        original.setColor(purple);
        QPalette input = texturedPalette();
        input.setBrush(QPalette::Active, QPalette::Highlight, original);
        CHECK(input.color(QPalette::Active, QPalette::Highlight).rgba64() == purple.rgba64());
        checkExactHighlight(app, input, snapshot, purple.rgba64());
    }
}

void checkNoFill(QApplication &app)
{
    const QColor transparentPurple(128, 0, 128, 0);
    QPalette input = texturedPalette();
    input.setBrush(QPalette::Active, QPalette::Highlight, QBrush(transparentPurple, Qt::NoBrush));
    CHECK(input.brush(QPalette::Active, QPalette::Highlight).style() == Qt::NoBrush);
    checkExactHighlight(app, input, accentSnapshot16(transparentPurple.rgba64()), transparentPurple.rgba64());
}

struct ReplaceHighlight final : QObject
{
    bool eventFilter(QObject *watched, QEvent *event) override
    {
        if (!m_replaced && event->type() == QEvent::ApplicationPaletteChange)
        {
            QPalette palette = QApplication::palette();
            if (palette.color(QPalette::Active, QPalette::Highlight) == QColor(128, 0, 128))
            {
                m_replaced = true;
                palette.setColor(QPalette::Active, QPalette::Highlight, Qt::red);
                QApplication::setPalette(palette);
            }
        }
        return QObject::eventFilter(watched, event);
    }

    bool m_replaced = false;
};

void checkReadback(QApplication &app)
{
    QApplication::setPalette(lightPalette());
    const PaletteConditions initial = allowed(app);
    ReplaceHighlight replacement;
    app.installEventFilter(&replacement);
    const PaletteApplicationResult result =
        applyPalette(selectionSnapshot(), {SELECTION.front()}, initial, [&initial]() { return initial; });
    CHECK(replacement.m_replaced &&
          QApplication::palette().color(QPalette::Active, QPalette::Highlight) == QColor(Qt::red));
    CHECK(result.wrotePalette() && result.m_status == PaletteApplicationResult::Status::NotSatisfied);
    CHECK(result.m_targets.size() == 1 && !result.m_targets.front().satisfied());
    CHECK(result.m_submitted->brush(QPalette::Active, QPalette::Highlight) == QBrush(QColor(128, 0, 128)));
    QApplication::setPalette(lightPalette());
    CHECK(result.m_targets.front().m_actual == QBrush(Qt::red));
    CHECK(WidgetPaletteDiagnostics::targetNotSatisfied() ==
          DiagnosticId::create(QStringLiteral("x76c.style.widgets.palette"), QStringLiteral("TargetNotSatisfied"))
              .value());
    bool found = false;
    for (const Diagnostic &report : result.m_diagnostics)
    {
        if (report.id() == WidgetPaletteDiagnostics::targetNotSatisfied())
        {
            CHECK(report.severity() == DiagnosticSeverity::Error);
            checkTarget(report, SELECTION.front());
            found = true;
        }
    }
    CHECK(found);
}

using ApplicationStatus = PaletteApplicationResult::Status;
const Mapping PAIR{SELECTION.front(), SELECTION.back()};

// 仅在应用实际收到两组新色后，才由宿主同步改色。
struct SelectionHost final : QObject
{
    explicit SelectionHost(QApplication &app) : m_app(app)
    {
        m_before.setColor(QPalette::Inactive, QPalette::Highlight, QColor(90, 110, 140));
        QApplication::setPalette(m_before);
        m_before = QApplication::palette();
        CHECK(m_before.color(QPalette::Active, QPalette::Highlight) == QColor(Qt::blue));
        CHECK(m_before.color(QPalette::Inactive, QPalette::Highlight) == QColor(90, 110, 140));
        m_requested = m_before;
        m_requested.setColor(QPalette::Active, QPalette::Highlight, QColor(128, 0, 128));
        m_requested.setColor(QPalette::Inactive, QPalette::Highlight, QColor(144, 128, 160));
        m_after = m_before;
        app.installEventFilter(this);
    }

    bool eventFilter(QObject *watched, QEvent *event) override
    {
        if (m_changes && watched == &m_app && event->type() == QEvent::ApplicationPaletteChange)
        {
            m_changes->push_back(QApplication::palette());
        }
        if (!m_seen && event->type() == QEvent::ApplicationPaletteChange && QApplication::palette() == m_requested)
        {
            m_seen = true;
            if (m_bodyPixel)
            {
                *m_bodyPixel = qRgb(255, 0, 0);
                return QObject::eventFilter(watched, event);
            }
            QApplication::setPalette(m_after);
            if (m_deferInactive)
            {
                m_pending = QMetaObject::invokeMethod(this, &SelectionHost::finishInactive, Qt::QueuedConnection);
            }
        }
        return QObject::eventFilter(watched, event);
    }

    void prepareBody(const QBrush &brush)
    {
        m_before.setBrush(BODY.m_group, BODY.m_role, brush);
        m_requested.setBrush(BODY.m_group, BODY.m_role, brush);
        m_after = m_requested;
        QApplication::setPalette(m_before);
    }

    void adjustBodyAfterWrite()
    {
        m_after = m_requested;
        m_after.setColor(BODY.m_group, BODY.m_role, Qt::darkGray);
    }

    void finishInactive()
    {
        QPalette palette = QApplication::palette();
        palette.setColor(QPalette::Inactive, QPalette::Highlight, Qt::green);
        QApplication::setPalette(palette);
        m_pending = false;
    }

    PaletteApplicationResult apply() const
    {
        return applyPalette(m_snapshot, PAIR, allowed(m_app), [this]() { return allowed(m_app); });
    }

    QApplication &m_app;
    const ThemeSnapshot m_snapshot = selectionSnapshot(selectionColor(QStringLiteral("#9080a0")));
    QPalette m_before = lightPalette();
    QPalette m_requested;
    QPalette m_after;
    std::optional<std::vector<QPalette>> m_changes;
    QRgb *m_bodyPixel = nullptr;
    bool m_seen = false;
    bool m_deferInactive = false;
    bool m_pending = false;
};

struct ReadbackError
{
    QPalette::ColorGroup m_group;
    QString m_reason;
};

void checkPairResult(const SelectionHost &host,
                     const PaletteApplicationResult &result,
                     ApplicationStatus status,
                     const QPalette &actual,
                     std::optional<ReadbackError> unknown = std::nullopt)
{
    CHECK(host.m_seen && result.wrotePalette() && matchesSubmission(result.m_submitted, host.m_requested));
    CHECK(result.m_status == status && result.m_targets.size() == PAIR.size());
    for (const PaletteMappingEntry &entry : PAIR)
    {
        const auto found =
            std::find_if(result.m_targets.begin(),
                         result.m_targets.end(),
                         [&entry](const PaletteObservation &item) { return item.m_mapping.m_group == entry.m_group; });
        CHECK(found != result.m_targets.end() && found->m_mapping.m_source == entry.m_source &&
              found->m_mapping.m_role == entry.m_role);
        CHECK(found->m_expected == host.m_requested.brush(entry.m_group, entry.m_role));
        const bool limited = unknown && entry.m_group == unknown->m_group;
        if (limited)
        {
            CHECK(found->m_readbackLimit == unknown->m_reason);
        }
        else
        {
            CHECK(!found->m_readbackLimit && found->m_actual == actual.brush(entry.m_group, entry.m_role));
        }
        const bool matches = !limited && actual.brush(entry.m_group, entry.m_role) ==
                                             host.m_requested.brush(entry.m_group, entry.m_role);
        CHECK(found->satisfied() == matches);
        int failures = 0;
        for (const Diagnostic &report : result.m_diagnostics)
        {
            if (report.severity() == DiagnosticSeverity::Error &&
                argument<qint64>(report, QStringLiteral("group")) == entry.m_group)
            {
                CHECK(report.id() == (limited ? WidgetPaletteDiagnostics::targetUnconfirmed()
                                              : WidgetPaletteDiagnostics::targetNotSatisfied()));
                if (limited)
                {
                    CHECK(argument<QString>(report, QStringLiteral("reason")) == unknown->m_reason);
                }
                checkTarget(report, entry);
                ++failures;
            }
        }
        CHECK(failures == (matches ? 0 : 1));
    }
}

void checkFailedWrite(QApplication &app)
{
    SelectionHost host(app);
    const PaletteApplicationResult rejectedPair =
        applyPalette(accentSnapshot(QStringLiteral("#800080")), PAIR, allowed(app), [&app]() { return allowed(app); });
    checkDenied(rejectedPair, PaletteDiagnostics::missingValue());
    checkTarget(rejectedPair.m_diagnostics.front(), PAIR.back());
    CHECK(!host.m_seen && QApplication::palette() == host.m_before);
    const PaletteApplicationResult failed = host.apply();
    CHECK(QApplication::palette() == host.m_before);
    checkPairResult(host, failed, ApplicationStatus::NotSatisfied, host.m_before);
    const PaletteApplicationResult retry = host.apply();
    CHECK(QApplication::palette() == host.m_requested);
    checkPairResult(host, retry, ApplicationStatus::Applied, host.m_requested);
    checkPairResult(host, failed, ApplicationStatus::NotSatisfied, host.m_before);
    QPalette external = host.m_requested;
    external.setColor(QPalette::Active, QPalette::Highlight, Qt::red);
    QApplication::setPalette(external);
    CHECK(QApplication::palette() == external);
    checkPairResult(host, failed, ApplicationStatus::NotSatisfied, host.m_before);
    checkPairResult(host, retry, ApplicationStatus::Applied, host.m_requested);
}

void checkPartialWrite(QApplication &app)
{
    SelectionHost host(app);
    host.m_after.setColor(QPalette::Active, QPalette::Highlight, QColor(128, 0, 128));
    const PaletteApplicationResult partial = host.apply();
    CHECK(QApplication::palette() == host.m_after);
    checkPairResult(host, partial, ApplicationStatus::PartiallyApplied, host.m_after);
}

void checkLimitedReadback(QApplication &app)
{
    SelectionHost host(app);
    host.m_after.setColor(QPalette::Active, QPalette::Highlight, QColor(128, 0, 128));
    host.m_deferInactive = true;
    const QString reason = QStringLiteral("InactiveSelectionPending");
    QString buffer = reason;
    PaletteConditions latest = allowed(app);
    latest.m_readbackLimit = [&host, &buffer](PaletteTarget target) -> std::optional<QString>
    {
        if (host.m_pending && target.m_group == QPalette::Inactive && target.m_role == QPalette::Highlight)
        {
            return QString::fromRawData(buffer.data(), buffer.size());
        }
        return std::nullopt;
    };
    const PaletteApplicationResult result =
        applyPalette(host.m_snapshot, PAIR, allowed(app), [&latest]() { return latest; });
    CHECK(WidgetPaletteDiagnostics::targetUnconfirmed() ==
          DiagnosticId::create(QStringLiteral("x76c.style.widgets.palette"), QStringLiteral("TargetUnconfirmed"))
              .value());
    CHECK(host.m_pending);
    // 宿主复用回调的缓冲区，不应改写已返回的观测限制或诊断。
    buffer[0] = QChar(u'X');
    CHECK(buffer != reason);
    QCoreApplication::sendPostedEvents(&host, QEvent::MetaCall);
    CHECK(!host.m_pending &&
          QApplication::palette().color(QPalette::Inactive, QPalette::Highlight) == QColor(Qt::green));
    checkPairResult(
        host, result, ApplicationStatus::Unconfirmed, host.m_after, ReadbackError{QPalette::Inactive, reason});
}

void checkReadbackError(QApplication &app, bool throws)
{
    SelectionHost host(app);
    host.m_after.setColor(QPalette::Active, QPalette::Highlight, QColor(128, 0, 128));
    PaletteConditions latest = allowed(app);
    latest.m_readbackLimit = [throws](PaletteTarget target) -> std::optional<QString>
    {
        if (target.m_group == QPalette::Active)
        {
            if (throws)
            {
                throw std::runtime_error("Observation unavailable");
            }
            return QString{};
        }
        return std::nullopt;
    };
    const PaletteApplicationResult result =
        applyPalette(host.m_snapshot, PAIR, allowed(app), [&latest]() { return latest; });
    checkPairResult(host,
                    result,
                    ApplicationStatus::Unconfirmed,
                    host.m_after,
                    ReadbackError{QPalette::Active, QStringLiteral("ReadbackCheckFailed")});
}

struct BodyStyle final : QCommonStyle
{
    bool eventFilter(QObject *watched, QEvent *event) override
    {
        if (!m_adjusted && event->type() == QEvent::ApplicationPaletteChange &&
            QApplication::palette().color(QPalette::Active, QPalette::Highlight) == QColor(128, 0, 128))
        {
            m_adjusted = true;
            QPalette palette = QApplication::palette();
            palette.setColor(BODY.m_group, BODY.m_role, Qt::darkGray);
            QApplication::setPalette(palette);
        }
        return QCommonStyle::eventFilter(watched, event);
    }

    bool m_adjusted = false;
};

PaletteApplicationResult applyBodyStyle(const PaletteConditions &initial, PaletteConditions latest)
{
    BodyStyle *style = new BodyStyle;
    QApplication::setStyle(style);
    QPalette input = lightPalette();
    input.setColor(BODY.m_group, BODY.m_role, Qt::black);
    QApplication::setPalette(input);
    qApp->installEventFilter(style);
    latest.m_evidence = [style]()
    {
        PaletteEvidence evidence;
        if (style->m_adjusted)
        {
            evidence.m_styleChanges.push_back(BODY);
        }
        return evidence;
    };
    const PaletteApplicationResult result =
        applyPalette(selectionSnapshot(), {SELECTION.front()}, initial, [&latest]() { return latest; });
    qApp->removeEventFilter(style);
    CHECK(style->m_adjusted && QApplication::palette().brush(BODY.m_group, BODY.m_role) == QBrush(Qt::darkGray));
    CHECK(result.wrotePalette() && result.m_submitted->brush(BODY.m_group, BODY.m_role) == QBrush(Qt::black));
    CHECK(result.m_targets.size() == 1 && result.m_targets.front().satisfied());
    return result;
}

void checkStyleImpact(QApplication &app, bool predicted)
{
    PaletteConditions conditions = allowed(app);
    if (predicted)
    {
        conditions.m_effects = {{BODY, true}};
    }
    const PaletteApplicationResult result = applyBodyStyle(conditions, conditions);
    CHECK(result.m_status == ApplicationStatus::Applied && result.m_impacts.size() == 1);
    const PaletteImpact &impact = result.m_impacts.front();
    CHECK(impact.m_target.m_group == BODY.m_group && impact.m_target.m_role == BODY.m_role);
    CHECK(impact.m_before == QBrush(Qt::black) && impact.m_after == QBrush(Qt::darkGray));
    CHECK(impact.m_origin == PaletteImpact::Origin::Style && !impact.m_unauthorizedWrite);
    CHECK(std::any_of(result.m_diagnostics.begin(),
                      result.m_diagnostics.end(),
                      [](const Diagnostic &report)
                      { return report.id() == WidgetPaletteDiagnostics::expectedEffect(); }) == predicted);
}

PaletteApplicationResult applyHostChange(QApplication &app, const PaletteConditions &conditions)
{
    SelectionHost host(app);
    host.adjustBodyAfterWrite();
    const PaletteApplicationResult result =
        applyPalette(host.m_snapshot, PAIR, allowed(app), [&conditions]() { return conditions; });
    CHECK(host.m_seen && matchesSubmission(result.m_submitted, host.m_requested) && result.m_impacts.size() == 1);
    CHECK(result.m_targets.size() == 2 && result.m_targets[0].satisfied() && result.m_targets[1].satisfied());
    const PaletteImpact &impact = result.m_impacts.front();
    CHECK(impact.m_target.m_group == BODY.m_group && impact.m_target.m_role == BODY.m_role);
    CHECK(impact.m_before == host.m_before.brush(BODY.m_group, BODY.m_role) && impact.m_after == QBrush(Qt::darkGray));
    return result;
}

void checkUnknownImpact(QApplication &app)
{
    PaletteConditions latest = allowed(app);
    latest.m_effects = {{BODY, true}};
    const PaletteApplicationResult result = applyHostChange(app, latest);
    CHECK(result.m_status == ApplicationStatus::Applied &&
          result.m_impacts.front().m_origin == PaletteImpact::Origin::Unknown);
}

template <typename Operation>
const Diagnostic &findImpactDiagnostic(const Operation &result, const DiagnosticId &id, const QString &code)
{
    CHECK(id == DiagnosticId::create(QStringLiteral("x76c.style.widgets.palette"), code).value());
    const auto found = std::find_if(result.m_diagnostics.begin(),
                                    result.m_diagnostics.end(),
                                    [&id](const Diagnostic &report) { return report.id() == id; });
    CHECK(found != result.m_diagnostics.end());
    return *found;
}

void checkRestoreAuthorization(QApplication &app, const Observer &observer)
{
    const QFont font = QApplication::font();
    const QStyle *style = QApplication::style();
    const PaletteApplicationResult original = applyHostChange(app, allowed(app));
    const QPalette after = QApplication::palette();
    CHECK(after.brush(BODY.m_group, BODY.m_role) == QBrush(Qt::darkGray));
    QCoreApplication::sendPostedEvents(nullptr, QEvent::ApplicationPaletteChange);
    const int changes = observer.m_changes;
    bool rechecked = false;
    const PaletteRestorationResult denied = restorePalette(original.m_impacts,
                                                           {},
                                                           [&rechecked]()
                                                           {
                                                               rechecked = true;
                                                               return PaletteConditions{};
                                                           });
    CHECK(!rechecked && !denied.wrotePalette() && denied.m_status == ApplicationStatus::Rejected);
    CHECK(denied.m_targets.empty() && denied.m_diagnostics.size() == 1);
    CHECK(denied.m_diagnostics.front().id() == WidgetPaletteDiagnostics::paletteAuthorizationRequired());
    QCoreApplication::sendPostedEvents(nullptr, QEvent::ApplicationPaletteChange);
    CHECK(observer.m_changes == changes && QApplication::palette() == after);
    CHECK(QApplication::font() == font && QApplication::style() == style);
}

const PaletteTarget INACTIVE_TEXT{QPalette::Inactive, QPalette::Text};

PaletteConditions restoreConditions(QApplication &app)
{
    PaletteConditions conditions;
    conditions.m_current = true;
    conditions.m_authorization = PaletteAuthorization{&app, {BODY, INACTIVE_TEXT}};
    return conditions;
}

PaletteApplicationResult changeTwoBrushes(QApplication &app)
{
    SelectionHost host(app);
    QLinearGradient gradient(0, 0, 10, 10);
    gradient.setColorAt(0, Qt::red);
    gradient.setColorAt(1, Qt::blue);
    host.prepareBody(QBrush(gradient));
    host.adjustBodyAfterWrite();
    host.m_after.setColor(INACTIVE_TEXT.m_group, INACTIVE_TEXT.m_role, Qt::magenta);
    const PaletteApplicationResult result = host.apply();
    CHECK(host.m_seen && result.m_impacts.size() == 2 && result.wrotePalette());
    CHECK(result.m_impacts.front().m_before.gradient() && result.m_impacts.back().m_after == QBrush(Qt::magenta));
    return result;
}

void checkRestoreRecheck(QApplication &app, const Observer &observer)
{
    const PaletteApplicationResult original = changeTwoBrushes(app);
    const QPalette after = QApplication::palette();
    QCoreApplication::sendPostedEvents(nullptr, QEvent::ApplicationPaletteChange);
    const int changes = observer.m_changes;
    PaletteConditions initial = restoreConditions(app);
    PaletteConditions latest = initial;
    const auto verify = [&original, &initial, &latest](const DiagnosticId &id)
    {
        const PaletteRestorationResult result =
            restorePalette(original.m_impacts, initial, [&latest]() { return latest; });
        CHECK(result.m_status == ApplicationStatus::Rejected && !result.wrotePalette() && result.m_targets.empty());
        CHECK(result.m_diagnostics.size() == 1 && result.m_diagnostics.front().id() == id);
        CHECK(result.m_diagnostics.front().severity() == DiagnosticSeverity::Error);
    };
    latest.m_current = false;
    verify(WidgetPaletteDiagnostics::requestNotCurrent());
    latest.m_invalidation = PaletteInvalidation::RequestReplaced;
    verify(WidgetPaletteDiagnostics::requestReplaced());
    latest.m_invalidation = PaletteInvalidation::RequestExpired;
    verify(WidgetPaletteDiagnostics::requestExpired());
    latest.m_invalidation = PaletteInvalidation::WriteTargetInvalid;
    verify(WidgetPaletteDiagnostics::writeTargetInvalid());
    latest = initial;
    latest.m_scope = PaletteScope::Local;
    verify(WidgetPaletteDiagnostics::applicationScopeOnly());
    latest = initial;
    latest.m_authorization.reset();
    verify(WidgetPaletteDiagnostics::paletteAuthorizationRequired());
    latest = initial;
    latest.m_effects = {{BODY, false}};
    verify(WidgetPaletteDiagnostics::effectNotAccepted());
    latest.m_effects.clear();
    initial.m_preserveBrushes = {{QPalette::Active, QPalette::Button}};
    initial.m_canPreserveBrushes = initial.m_preserveBrushes;
    verify(WidgetPaletteDiagnostics::isolationUnavailable());
    initial = restoreConditions(app);
    latest.m_preserveGradients = {BODY};
    verify(WidgetPaletteDiagnostics::isolationUnavailable());
    const PaletteRestorationResult failed =
        restorePalette(original.m_impacts,
                       initial,
                       []() -> PaletteConditions { throw std::runtime_error("Cannot confirm restoration"); });
    CHECK(!failed.wrotePalette() && failed.m_diagnostics.size() == 1);
    CHECK(failed.m_diagnostics.front().id() == WidgetPaletteDiagnostics::requestNotCurrent());
    QCoreApplication::sendPostedEvents(nullptr, QEvent::ApplicationPaletteChange);
    CHECK(observer.m_changes == changes && QApplication::palette() == after);
}

void checkRestoreTargets(QApplication &app)
{
    const PaletteApplicationResult original = changeTwoBrushes(app);
    const QPalette after = QApplication::palette();
    PaletteConditions initial = restoreConditions(app);
    PaletteConditions latest = initial;
    std::vector<PaletteImpact> impacts = original.m_impacts;
    const auto verify = [&initial, &latest, &impacts, &after](const QString &reason, bool expectRecheck)
    {
        bool rechecked = false;
        const PaletteRestorationResult result = restorePalette(impacts,
                                                               initial,
                                                               [&latest, &rechecked]()
                                                               {
                                                                   rechecked = true;
                                                                   return latest;
                                                               });
        CHECK(rechecked == expectRecheck && !result.wrotePalette() && result.m_targets.empty());
        CHECK(result.m_status == ApplicationStatus::Rejected && QApplication::palette() == after);
        const Diagnostic &report = findImpactDiagnostic(
            result, WidgetPaletteDiagnostics::restorationUnavailable(), QStringLiteral("RestorationUnavailable"));
        CHECK(argument<qint64>(report, QStringLiteral("group")) == INACTIVE_TEXT.m_group);
        CHECK(argument<qint64>(report, QStringLiteral("role")) == INACTIVE_TEXT.m_role);
        CHECK(argument<QString>(report, QStringLiteral("reason")) == reason);
    };
    latest.m_authorization->m_targets.pop_back();
    verify(QStringLiteral("TargetNotAuthorized"), true);
    latest = initial;
    impacts.back().m_after = QBrush(Qt::cyan);
    verify(QStringLiteral("BrushChanged"), false);
    impacts = original.m_impacts;
    impacts.back().m_readbackLimit = QStringLiteral("Pending");
    verify(QStringLiteral("ImpactUnconfirmed"), false);
    impacts = original.m_impacts;
    impacts.push_back(original.m_impacts.back());
    verify(QStringLiteral("DuplicateTarget"), false);
    QPalette chosen = after;
    chosen.setColor(INACTIVE_TEXT.m_group, INACTIVE_TEXT.m_role, Qt::cyan);
    const PaletteRestorationResult stale = restorePalette(original.m_impacts,
                                                          initial,
                                                          [&chosen, &latest]()
                                                          {
                                                              QApplication::setPalette(chosen);
                                                              return latest;
                                                          });
    CHECK(!stale.wrotePalette() && QApplication::palette() == chosen);
    CHECK(argument<QString>(stale.m_diagnostics.front(), QStringLiteral("reason")) == QStringLiteral("BrushChanged"));
}

void checkRestoredBrushes(QApplication &app)
{
    const PaletteApplicationResult original = changeTwoBrushes(app);
    const PaletteConditions conditions = restoreConditions(app);
    QPalette latest = QApplication::palette();
    latest.setColor(QPalette::Active, QPalette::Button, Qt::yellow);
    QPalette expected = latest;
    for (const PaletteImpact &impact : original.m_impacts)
    {
        expected.setBrush(impact.m_target.m_group, impact.m_target.m_role, impact.m_before);
    }
    const PaletteRestorationResult restored = restorePalette(original.m_impacts,
                                                             conditions,
                                                             [&latest, &conditions]()
                                                             {
                                                                 QApplication::setPalette(latest);
                                                                 return conditions;
                                                             });
    CHECK(restored.m_status == ApplicationStatus::Applied && restored.wrotePalette());
    CHECK(matchesSubmission(restored.m_submitted, expected) && QApplication::palette() == expected);
    CHECK(restored.m_impacts.empty() && restored.m_fontChanged == false && restored.m_targets.size() == 2);
    for (std::size_t index = 0; index < original.m_impacts.size(); ++index)
    {
        const PaletteRestoration &item = restored.m_targets[index];
        const PaletteImpact &impact = original.m_impacts[index];
        CHECK(item.m_target.m_group == impact.m_target.m_group && item.m_target.m_role == impact.m_target.m_role);
        CHECK(!item.m_readbackLimit && item.m_expected == impact.m_before && item.m_actual == impact.m_before);
        CHECK(item.m_outcome == PaletteRestoration::Outcome::Restored);
    }
    CHECK(original.wrotePalette() && original.m_impacts.front().m_after == QBrush(Qt::darkGray));
    CHECK(original.m_submitted->brush(BODY.m_group, BODY.m_role).gradient());
}

// 宿主收到完整换色后把选区改回原状，只留下正文差异；最终配色不能代替两次操作的记录。
void checkRestoredOriginalPalette(QApplication &app, const Observer &observer)
{
    SelectionHost host(app);
    host.m_after.setColor(BODY.m_group, BODY.m_role, Qt::darkGray);
    QCoreApplication::sendPostedEvents(nullptr, QEvent::ApplicationPaletteChange);
    const int initialChanges = observer.m_changes;
    const PaletteApplicationResult original = host.apply();
    QCoreApplication::sendPostedEvents(nullptr, QEvent::ApplicationPaletteChange);
    const int applicationChanges = observer.m_changes;
    CHECK(host.m_seen && applicationChanges > initialChanges);
    CHECK(QApplication::palette() == host.m_after && host.m_after != host.m_before);
    CHECK(original.m_impacts.size() == 1 && original.m_impacts.front().m_after == QBrush(Qt::darkGray));

    const PaletteConditions conditions = restoreConditions(app);
    const PaletteRestorationResult restored =
        restorePalette(original.m_impacts, conditions, [&conditions]() { return conditions; });
    QCoreApplication::sendPostedEvents(nullptr, QEvent::ApplicationPaletteChange);
    CHECK(observer.m_changes > applicationChanges && QApplication::palette() == host.m_before);
    CHECK(restored.wrotePalette() && matchesSubmission(restored.m_submitted, host.m_before));
    CHECK(restored.m_status == ApplicationStatus::Applied && restored.m_targets.size() == 1);
    const PaletteRestoration &item = restored.m_targets.front();
    CHECK(item.m_target.m_group == BODY.m_group && item.m_target.m_role == BODY.m_role);
    CHECK(item.m_outcome == PaletteRestoration::Outcome::Restored && !item.m_readbackLimit);
    CHECK(item.m_expected == host.m_before.brush(BODY.m_group, BODY.m_role) && item.m_actual == item.m_expected);
    CHECK(original.wrotePalette() && matchesSubmission(original.m_submitted, host.m_requested));
    CHECK(original.m_status == ApplicationStatus::NotSatisfied && original.m_targets.size() == PAIR.size());
    CHECK(original.m_impacts.front().m_after == QBrush(Qt::darkGray));
}

// 只在两项恢复都已到达应用后，业务侧才重新选色。
struct RestoreHost final : QObject
{
    bool eventFilter(QObject *watched, QEvent *event) override
    {
        if (!m_seen && event->type() == QEvent::ApplicationPaletteChange && QApplication::palette() == m_expected)
        {
            m_seen = true;
            QApplication::setPalette(m_after);
        }
        return QObject::eventFilter(watched, event);
    }

    QPalette m_expected;
    QPalette m_after;
    bool m_seen = false;
};

void checkPartialRestore(QApplication &app, bool replaceBoth)
{
    const PaletteApplicationResult original = changeTwoBrushes(app);
    RestoreHost host;
    host.m_expected = *original.m_submitted;
    host.m_after = host.m_expected;
    host.m_after.setColor(INACTIVE_TEXT.m_group, INACTIVE_TEXT.m_role, Qt::cyan);
    if (replaceBoth)
    {
        host.m_after.setColor(BODY.m_group, BODY.m_role, Qt::green);
    }
    app.installEventFilter(&host);
    const PaletteConditions conditions = restoreConditions(app);
    const PaletteRestorationResult result =
        restorePalette(original.m_impacts, conditions, [&conditions]() { return conditions; });
    CHECK(host.m_seen && matchesSubmission(result.m_submitted, host.m_expected));
    CHECK(result.m_targets.size() == 2 && QApplication::palette() == host.m_after);
    CHECK(result.m_status == (replaceBoth ? ApplicationStatus::NotSatisfied : ApplicationStatus::PartiallyApplied));
    using Outcome = PaletteRestoration::Outcome;
    CHECK(result.m_targets.front().m_outcome == (replaceBoth ? Outcome::NotRestored : Outcome::Restored));
    CHECK(result.m_targets.back().m_outcome == Outcome::NotRestored &&
          result.m_targets.back().m_actual == QBrush(Qt::cyan));
    const Diagnostic &report =
        findImpactDiagnostic(result, WidgetPaletteDiagnostics::brushNotRestored(), QStringLiteral("BrushNotRestored"));
    const PaletteTarget firstFailure = replaceBoth ? BODY : INACTIVE_TEXT;
    CHECK(argument<qint64>(report, QStringLiteral("group")) == firstFailure.m_group);
    CHECK(argument<qint64>(report, QStringLiteral("role")) == firstFailure.m_role);
    CHECK(original.m_impacts.back().m_after == QBrush(Qt::magenta));
}

void checkRestoreLimit(QApplication &app, bool throws)
{
    const PaletteApplicationResult original = changeTwoBrushes(app);
    PaletteConditions conditions = restoreConditions(app);
    QChar buffer[] = {QChar('A')};
    conditions.m_readbackLimit = [&buffer, throws](PaletteTarget target) -> std::optional<QString>
    {
        if (target.m_group == BODY.m_group && target.m_role == BODY.m_role)
        {
            if (throws)
            {
                throw std::runtime_error("Readback failed");
            }
            return QString::fromRawData(buffer, 1);
        }
        buffer[0] = QChar('B');
        return std::nullopt;
    };
    const PaletteRestorationResult result =
        restorePalette(original.m_impacts, conditions, [&conditions]() { return conditions; });
    CHECK(result.wrotePalette() && result.m_status == ApplicationStatus::Unconfirmed);
    CHECK(result.m_targets.size() == 2 &&
          result.m_targets.front().m_outcome == PaletteRestoration::Outcome::Unconfirmed);
    CHECK(result.m_targets.back().m_outcome == PaletteRestoration::Outcome::Restored);
    const QString reason = throws ? QStringLiteral("ReadbackCheckFailed") : QStringLiteral("A");
    CHECK(result.m_targets.front().m_readbackLimit == reason && buffer[0] == QChar('B'));
    const Diagnostic &report =
        findImpactDiagnostic(result, WidgetPaletteDiagnostics::brushUnconfirmed(), QStringLiteral("BrushUnconfirmed"));
    CHECK(report.severity() == DiagnosticSeverity::Error &&
          argument<QString>(report, QStringLiteral("reason")) == reason);
    CHECK(argument<qint64>(report, QStringLiteral("group")) == BODY.m_group);
    CHECK(argument<qint64>(report, QStringLiteral("role")) == BODY.m_role);
}

void checkRestoreTexture(QApplication &app, bool changeCurrent)
{
    QRgb pixel = qRgb(0, 0, 255);
    QRgb current = qRgb(255, 0, 0);
    QBrush original(QImage(reinterpret_cast<uchar *>(&pixel), 1, 1, QImage::Format_RGB32));
    original.setTransform(QTransform::fromScale(2, 3));
    const QBrush replacement(QImage(reinterpret_cast<uchar *>(&current), 1, 1, QImage::Format_RGB32));
    QPalette input = lightPalette();
    input.setBrush(BODY.m_group, BODY.m_role, replacement);
    QApplication::setPalette(input);
    std::vector<PaletteImpact> impacts{{BODY, original, replacement}};
    const PaletteConditions conditions = restoreConditions(app);
    const PaletteRestorationResult result = restorePalette(impacts,
                                                           conditions,
                                                           [&pixel, &current, changeCurrent, &conditions, &impacts]()
                                                           {
                                                               impacts.clear();
                                                               pixel = qRgb(0, 255, 0);
                                                               if (changeCurrent)
                                                               {
                                                                   current = pixel;
                                                               }
                                                               return conditions;
                                                           });
    const QBrush actual = QApplication::palette().brush(BODY.m_group, BODY.m_role);
    if (changeCurrent)
    {
        CHECK(!result.wrotePalette() && result.m_status == ApplicationStatus::Rejected);
        CHECK(actual.textureImage().pixel(0, 0) == qRgb(0, 255, 0));
    }
    else
    {
        CHECK(result.wrotePalette() && result.m_status == ApplicationStatus::Applied && result.m_targets.size() == 1);
        CHECK(actual.transform() == original.transform() && actual.textureImage().pixel(0, 0) == qRgb(0, 0, 255));
        pixel = qRgb(255, 255, 0);
        CHECK(result.m_submitted->brush(BODY.m_group, BODY.m_role).textureImage().pixel(0, 0) == qRgb(0, 0, 255));
        CHECK(result.m_targets.front().m_expected.textureImage().pixel(0, 0) == qRgb(0, 0, 255));
        CHECK(result.m_targets.front().m_actual.textureImage().pixel(0, 0) == qRgb(0, 0, 255));
    }
    QApplication::setPalette(lightPalette());
}

void checkRestoreIsolation(QApplication &app)
{
    const PaletteApplicationResult original = changeTwoBrushes(app);
    RestoreHost host;
    host.m_expected = QApplication::palette();
    host.m_expected.setBrush(BODY.m_group, BODY.m_role, original.m_impacts.front().m_before);
    host.m_after = host.m_expected;
    host.m_after.setColor(INACTIVE_TEXT.m_group, INACTIVE_TEXT.m_role, Qt::green);
    app.installEventFilter(&host);
    PaletteConditions conditions = restoreConditions(app);
    conditions.m_preserveBrushes = {INACTIVE_TEXT};
    conditions.m_canPreserveBrushes = {INACTIVE_TEXT};
    conditions.m_effects = {{{QPalette::Active, QPalette::Button}, true}};
    const PaletteRestorationResult result =
        restorePalette({original.m_impacts.front()}, conditions, [&conditions]() { return conditions; });
    CHECK(host.m_seen && matchesSubmission(result.m_submitted, host.m_expected));
    CHECK(result.m_targets.size() == 1 && result.m_targets.front().m_outcome == PaletteRestoration::Outcome::Restored);
    CHECK(result.m_status == ApplicationStatus::ConstraintViolated && result.m_impacts.size() == 1);
    CHECK(result.m_impacts.front().m_before == QBrush(Qt::magenta) &&
          result.m_impacts.front().m_after == QBrush(Qt::green));
    findImpactDiagnostic(result, WidgetPaletteDiagnostics::expectedEffect(), QStringLiteral("ExpectedEffect"));
    findImpactDiagnostic(
        result, WidgetPaletteDiagnostics::brushIsolationViolated(), QStringLiteral("BrushIsolationViolated"));
}

void checkRestoreRequestSnapshot(QApplication &app)
{
    const PaletteApplicationResult original = changeTwoBrushes(app);
    std::vector<PaletteImpact> selected = original.m_impacts;
    PaletteImpact &alias = selected.front();
    const PaletteConditions conditions = restoreConditions(app);
    const PaletteRestorationResult result = restorePalette(std::move(selected),
                                                           conditions,
                                                           [&alias, &conditions]()
                                                           {
                                                               alias.m_before = QBrush(Qt::yellow);
                                                               return conditions;
                                                           });
    CHECK(result.wrotePalette() && result.m_targets.size() == 2);
    CHECK(result.m_targets.front().m_actual == original.m_impacts.front().m_before);
    CHECK(matchesSubmission(result.m_submitted, *original.m_submitted));
}

void checkRestoreNoWrite(QApplication &app)
{
    const PaletteConditions conditions = restoreConditions(app);
    const auto confirm = [&conditions]() { return conditions; };
    const PaletteRestorationResult empty = restorePalette({}, conditions, confirm);
    CHECK(!empty.wrotePalette() && empty.m_status == ApplicationStatus::NoTargets);
    const QBrush brush = QApplication::palette().brush(BODY.m_group, BODY.m_role);
    const PaletteImpact audited{BODY, brush, brush, PaletteImpact::Origin::Unknown, true};
    const PaletteRestorationResult unchanged = restorePalette({audited}, conditions, confirm);
    CHECK(!unchanged.wrotePalette() && unchanged.m_status == ApplicationStatus::AlreadySatisfied);
    CHECK(unchanged.m_targets.empty());
}

void checkRestoreText(QApplication &app)
{
    QPalette input = lightPalette();
    input.setColor(INACTIVE_TEXT.m_group, INACTIVE_TEXT.m_role, Qt::red);
    input.setColor(INACTIVE_TEXT.m_group, QPalette::PlaceholderText, Qt::green);
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
    QPalette mask;
    mask.resolve(0);
    mask.setColor(INACTIVE_TEXT.m_group, INACTIVE_TEXT.m_role, Qt::red);
    QPalette placeholderMask;
    placeholderMask.resolve(0);
    placeholderMask.setColor(INACTIVE_TEXT.m_group, QPalette::PlaceholderText, Qt::green);
    input.resolve(mask.resolve() & ~placeholderMask.resolve());
#endif
    QApplication::setPalette(input);
    const bool explicitPlaceholder =
        QApplication::palette().isBrushSet(INACTIVE_TEXT.m_group, QPalette::PlaceholderText);
    const QBrush placeholder = QApplication::palette().brush(INACTIVE_TEXT.m_group, QPalette::PlaceholderText);
    const PaletteImpact impact{INACTIVE_TEXT, QBrush(Qt::blue), QBrush(Qt::red)};
    const PaletteConditions conditions = restoreConditions(app);
    const PaletteRestorationResult result =
        restorePalette({impact}, conditions, [&conditions]() { return conditions; });
    CHECK(result.wrotePalette() && result.m_targets.size() == 1);
    CHECK(result.m_submitted->isBrushSet(INACTIVE_TEXT.m_group, QPalette::PlaceholderText) == explicitPlaceholder);
    CHECK(result.m_submitted->brush(INACTIVE_TEXT.m_group, QPalette::PlaceholderText) == placeholder);
    CHECK(QApplication::palette().brush(INACTIVE_TEXT.m_group, QPalette::PlaceholderText) == placeholder);
    CHECK(result.m_impacts.empty() && result.m_status == ApplicationStatus::Applied);
}

void checkFontLimit(QApplication &app, bool strict)
{
    const QString reason = QStringLiteral("FontPending");
    QString buffer = reason;
    PaletteConditions latest = allowed(app);
    latest.m_preserveFont = strict;
    latest.m_canPreserveFont = true;
    latest.m_evidence = [&buffer]()
    {
        buffer[0] = QChar(u'F');
        PaletteEvidence evidence;
        evidence.m_fontReadbackLimit = QString::fromRawData(buffer.data(), buffer.size());
        return evidence;
    };
    // 宿主在下一次查询时复用同一缓冲区，不能篡改已返回的字体限制原因。
    latest.m_readbackLimit = [&buffer](PaletteTarget target) -> std::optional<QString>
    {
        if (target.m_group == BODY.m_group && target.m_role == BODY.m_role)
        {
            buffer[0] = QChar(u'B');
        }
        return std::nullopt;
    };
    const PaletteApplicationResult result = applyHostChange(app, latest);
    buffer[0] = QChar(u'X');
    CHECK(result.m_status == (strict ? ApplicationStatus::Unconfirmed : ApplicationStatus::Applied));
    CHECK(!result.m_fontChanged.has_value() && result.m_fontReadbackLimit == reason);
    const Diagnostic &report =
        findImpactDiagnostic(result, WidgetPaletteDiagnostics::fontUnconfirmed(), QStringLiteral("FontUnconfirmed"));
    CHECK(report.severity() == (strict ? DiagnosticSeverity::Error : DiagnosticSeverity::Warning));
    CHECK(argument<QString>(report, QStringLiteral("reason")) == reason);
}

void checkEvidenceFailure(QApplication &app)
{
    PaletteConditions latest = allowed(app);
    latest.m_evidence = []() -> PaletteEvidence { throw std::runtime_error("audit failed"); };
    const PaletteApplicationResult result = applyHostChange(app, latest);
    CHECK(result.m_status == ApplicationStatus::Unconfirmed && !result.m_fontChanged.has_value());
    CHECK(result.m_impacts.front().m_origin == PaletteImpact::Origin::Unknown);
    CHECK(result.m_fontReadbackLimit == QStringLiteral("EvidenceCheckFailed"));
    latest.m_evidence = []()
    {
        PaletteEvidence evidence;
        evidence.m_fontReadbackLimit = QString{};
        return evidence;
    };
    const PaletteApplicationResult empty = applyHostChange(app, latest);
    CHECK(empty.m_fontReadbackLimit == QStringLiteral("ReadbackCheckFailed") && !empty.m_fontChanged.has_value());
    latest.m_evidence = []()
    {
        PaletteEvidence evidence;
        evidence.m_adapterWrites = {{QPalette::All, QPalette::WindowText}};
        return evidence;
    };
    const PaletteApplicationResult invalid = applyHostChange(app, latest);
    CHECK(invalid.m_status == ApplicationStatus::Unconfirmed);
    const Diagnostic &report = findImpactDiagnostic(
        invalid, WidgetPaletteDiagnostics::invalidConstraintTarget(), QStringLiteral("InvalidConstraintTarget"));
    CHECK(argument<qint64>(report, QStringLiteral("group")) == QPalette::All);
    CHECK(argument<qint64>(report, QStringLiteral("role")) == QPalette::WindowText);
}

void checkUnobservableBody(QApplication &app, bool strict)
{
    SelectionHost host(app);
    host.m_after = host.m_requested;
    const QString reason = QStringLiteral("BodyPending");
    QString buffer = reason;
    PaletteConditions latest = allowed(app);
    if (strict)
    {
        latest.m_preserveBrushes = {BODY};
        latest.m_canPreserveBrushes = {BODY};
    }
    latest.m_readbackLimit = [&buffer](PaletteTarget target) -> std::optional<QString>
    {
        if (target.m_group == BODY.m_group && target.m_role == BODY.m_role)
        {
            return QString::fromRawData(buffer.data(), buffer.size());
        }
        return std::nullopt;
    };
    const PaletteApplicationResult result = applyPalette(host.m_snapshot, PAIR, latest, [&latest]() { return latest; });
    buffer[0] = QChar(u'X');
    CHECK(host.m_seen && result.m_targets.size() == 2 && result.m_targets[0].satisfied() &&
          result.m_targets[1].satisfied());
    CHECK(result.m_status == (strict ? ApplicationStatus::Unconfirmed : ApplicationStatus::Applied));
    CHECK(result.m_impacts.size() == 1 && result.m_impacts.front().m_origin == PaletteImpact::Origin::Unknown);
    CHECK(result.m_impacts.front().m_readbackLimit == reason);
    const Diagnostic &report =
        findImpactDiagnostic(result, WidgetPaletteDiagnostics::brushUnconfirmed(), QStringLiteral("BrushUnconfirmed"));
    CHECK(report.severity() == (strict ? DiagnosticSeverity::Error : DiagnosticSeverity::Warning));
    CHECK(argument<qint64>(report, QStringLiteral("group")) == BODY.m_group);
    CHECK(argument<qint64>(report, QStringLiteral("role")) == BODY.m_role);
    CHECK(argument<QString>(report, QStringLiteral("reason")) == reason);
}

void checkBodyIsolation(QApplication &app)
{
    PaletteConditions initial = allowed(app);
    initial.m_preserveBrushes = {BODY};
    initial.m_canPreserveBrushes = {BODY};
    CHECK(preflightPalette(selectionSnapshot(), {SELECTION.front()}, initial).hasValue());
    PaletteConditions latest = allowed(app);
    latest.m_canPreserveBrushes = {BODY};
    const PaletteApplicationResult result = applyBodyStyle(initial, latest);
    CHECK(result.m_status == ApplicationStatus::ConstraintViolated);
    CHECK(result.m_impacts.size() == 1 && result.m_impacts.front().m_origin == PaletteImpact::Origin::Style);
    const Diagnostic &report = findImpactDiagnostic(
        result, WidgetPaletteDiagnostics::brushIsolationViolated(), QStringLiteral("BrushIsolationViolated"));
    CHECK(report.severity() == DiagnosticSeverity::Error);
    CHECK(argument<qint64>(report, QStringLiteral("group")) == BODY.m_group);
    CHECK(argument<qint64>(report, QStringLiteral("role")) == BODY.m_role);
}

void checkGradientIsolation(QApplication &app)
{
    SelectionHost host(app);
    const QBrush gradient = blueGradient();
    host.prepareBody(gradient);
    host.m_after.setColor(BODY.m_group, BODY.m_role, Qt::blue);
    PaletteConditions initial = allowed(app);
    initial.m_preserveGradients = {BODY};
    const PaletteApplicationResult result =
        applyPalette(host.m_snapshot, PAIR, initial, [&app]() { return allowed(app); });
    CHECK(host.m_seen && matchesSubmission(result.m_submitted, host.m_requested));
    CHECK(result.m_status == ApplicationStatus::ConstraintViolated && result.m_impacts.size() == 1);
    const Diagnostic &report = findImpactDiagnostic(
        result, WidgetPaletteDiagnostics::brushIsolationViolated(), QStringLiteral("BrushIsolationViolated"));
    CHECK(argument<qint64>(report, QStringLiteral("group")) == BODY.m_group);
    CHECK(argument<qint64>(report, QStringLiteral("role")) == BODY.m_role);
}

void checkTextureIsolation(QApplication &app, const QBrush &original, const QBrush &replacement, bool changed)
{
    SelectionHost host(app);
    host.prepareBody(original);
    host.m_after.setBrush(BODY.m_group, BODY.m_role, replacement);
    PaletteConditions conditions = allowed(app);
    conditions.m_preserveBrushes = {BODY};
    conditions.m_canPreserveBrushes = {BODY};
    const PaletteApplicationResult result =
        applyPalette(host.m_snapshot, PAIR, conditions, [&conditions]() { return conditions; });
    CHECK(host.m_seen && matchesSubmission(result.m_submitted, host.m_requested));
    const QBrush actual = QApplication::palette().brush(BODY.m_group, BODY.m_role);
    CHECK(actual.textureImage() == replacement.textureImage() && actual.transform() == replacement.transform());
    CHECK(result.m_status == (changed ? ApplicationStatus::ConstraintViolated : ApplicationStatus::Applied));
    CHECK(result.m_impacts.size() == (changed ? 1U : 0U));
}

void checkExternalPixels(QApplication &app)
{
    QRgb pixel = qRgb(0, 0, 255);
    const QImage external(reinterpret_cast<uchar *>(&pixel), 1, 1, QImage::Format_RGB32);
    SelectionHost host(app);
    host.prepareBody(QBrush(external));
    host.m_bodyPixel = &pixel;
    PaletteConditions conditions = allowed(app);
    conditions.m_preserveBrushes = {BODY};
    conditions.m_canPreserveBrushes = {BODY};
    const PaletteApplicationResult result =
        applyPalette(host.m_snapshot, PAIR, conditions, [&conditions]() { return conditions; });
    CHECK(host.m_seen &&
          QApplication::palette().brush(BODY.m_group, BODY.m_role).textureImage().pixel(0, 0) == qRgb(255, 0, 0));
    CHECK(result.m_status == ApplicationStatus::ConstraintViolated && result.m_impacts.size() == 1);
    pixel = qRgb(0, 255, 0);
    CHECK(result.m_submitted->brush(BODY.m_group, BODY.m_role).textureImage().pixel(0, 0) == qRgb(0, 0, 255));
    CHECK(result.m_impacts.front().m_before.textureImage().pixel(0, 0) == qRgb(0, 0, 255));
    CHECK(result.m_impacts.front().m_after.textureImage().pixel(0, 0) == qRgb(255, 0, 0));
    QApplication::setPalette(lightPalette());
}

void checkTextureChanges(QApplication &app)
{
    const QBrush tile = tileBrush(Qt::blue);
    checkTextureIsolation(app, tile, tileBrush(Qt::blue), false);
    checkTextureIsolation(app, tile, tileBrush(Qt::red), true);
    QBrush converted(tile.textureImage().convertToFormat(QImage::Format_RGBA64));
    converted.setTransform(tile.transform());
    checkTextureIsolation(app, tile, converted, false);
    QImage mask(2, 1, QImage::Format_Mono);
    mask.setColorTable({qRgb(255, 255, 255), qRgb(0, 0, 0)});
    mask.fill(0);
    mask.setPixel(1, 0, 1);
    QBrush tinted(mask);
    tinted.setColor(Qt::red);
    QBrush plain(mask.convertToFormat(QImage::Format_RGB32));
    plain.setColor(Qt::red);
    checkTextureIsolation(app, tinted, plain, true);
    QBrush shifted = tile;
    shifted.setTransform(QTransform::fromTranslate(4, 5));
    checkTextureIsolation(app, tile, shifted, true);
#if QT_VERSION >= QT_VERSION_CHECK(6, 2, 0)
    // 两种浮点存储格式的红色差异不能量化到同一整数等级。
    QImage precise(1, 1, QImage::Format_RGBA32FPx4);
    const float channels[] = {0.250001F, 0.0F, 0.0F, 1.0F};
    std::memcpy(precise.bits(), channels, sizeof(channels));
    const QImage rounded = precise.convertToFormat(QImage::Format_RGBA16FPx4);
    checkTextureIsolation(app, QBrush(rounded), QBrush(precise), true);
#endif
}

void checkUnauthorizedBrush(QApplication &app, bool adjustedByStyle)
{
    SelectionHost host(app);
    host.adjustBodyAfterWrite();
    PaletteConditions latest = allowed(app);
    latest.m_effects = {{BODY, true}};
    latest.m_evidence = [&host, adjustedByStyle]()
    {
        // 受控后端为本次额外设置提供操作记录，不从终态推断。
        CHECK(host.m_seen);
        PaletteEvidence evidence;
        evidence.m_adapterWrites = {BODY};
        if (adjustedByStyle)
        {
            evidence.m_styleChanges = {BODY};
        }
        return evidence;
    };
    const PaletteApplicationResult result = applyPalette(host.m_snapshot, PAIR, latest, [&latest]() { return latest; });
    CHECK(result.m_status == ApplicationStatus::ConstraintViolated &&
          matchesSubmission(result.m_submitted, host.m_requested));
    CHECK(result.m_targets.size() == 2 && result.m_targets.front().satisfied() && result.m_targets.back().satisfied());
    CHECK(result.m_impacts.size() == 1 && result.m_impacts.front().m_unauthorizedWrite);
    CHECK(result.m_impacts.front().m_origin ==
          (adjustedByStyle ? PaletteImpact::Origin::Style : PaletteImpact::Origin::Unknown));
    const Diagnostic &report = findImpactDiagnostic(
        result, WidgetPaletteDiagnostics::unauthorizedBrushWrite(), QStringLiteral("UnauthorizedBrushWrite"));
    CHECK(report.severity() == DiagnosticSeverity::Error);
    CHECK(argument<qint64>(report, QStringLiteral("group")) == BODY.m_group);
    CHECK(argument<qint64>(report, QStringLiteral("role")) == BODY.m_role);
}

struct FontChange final : QObject
{
    bool eventFilter(QObject *watched, QEvent *event) override
    {
        if (!m_changed && event->type() == QEvent::ApplicationPaletteChange)
        {
            m_changed = true;
            QFont font = QApplication::font();
            font.setItalic(!font.italic());
            QApplication::setFont(font);
        }
        return QObject::eventFilter(watched, event);
    }

    bool m_changed = false;
};

void checkExpectedFontChange(QApplication &app)
{
    QApplication::setPalette(lightPalette());
    const QFont before = QApplication::font();
    FontChange host;
    app.installEventFilter(&host);
    PaletteConditions conditions = allowed(app);
    conditions.m_fontEffect = PaletteFontEffect::NotAccepted;
    const auto apply = [&conditions](const PaletteConditions &latest)
    { return applyPalette(selectionSnapshot(), PAIR, conditions, [&latest]() { return latest; }); };
    const PaletteApplicationResult rejected = apply(allowed(app));
    checkDenied(rejected, WidgetPaletteDiagnostics::fontEffectNotAccepted());
    findImpactDiagnostic(
        rejected, WidgetPaletteDiagnostics::fontEffectNotAccepted(), QStringLiteral("FontEffectNotAccepted"));
    const PaletteConditions refused = conditions;
    conditions.m_fontEffect = PaletteFontEffect::Accepted;
    checkDenied(apply(refused), WidgetPaletteDiagnostics::fontEffectNotAccepted());
    PaletteConditions protectedFont = conditions;
    protectedFont.m_preserveFont = true;
    protectedFont.m_canPreserveFont = true;
    checkDenied(apply(protectedFont), WidgetPaletteDiagnostics::isolationUnavailable());
    PaletteConditions activeWrite = conditions;
    activeWrite.m_requiredAdditionalWrite = QStringLiteral("Font");
    checkDenied(apply(activeWrite), WidgetPaletteDiagnostics::additionalWriteRequired());
    CHECK(!host.m_changed && before == QApplication::font());
    const PaletteApplicationResult result = apply(conditions);
    CHECK(result.m_status == ApplicationStatus::Applied && result.m_fontChanged == true);
    CHECK(host.m_changed && before != QApplication::font());
    const Diagnostic &info = findImpactDiagnostic(
        result, WidgetPaletteDiagnostics::expectedFontEffect(), QStringLiteral("ExpectedFontEffect"));
    CHECK(info.severity() == DiagnosticSeverity::Info);
    app.removeEventFilter(&host);
    QApplication::setFont(before);
}

void checkFontChange(QApplication &app, bool auditedWrite)
{
    QApplication::setPalette(lightPalette());
    const QFont before = QApplication::font();
    FontChange host;
    app.installEventFilter(&host);
    PaletteConditions conditions = allowed(app);
    conditions.m_preserveFont = !auditedWrite;
    if (auditedWrite)
    {
        conditions.m_evidence = [&host]()
        {
            PaletteEvidence evidence;
            evidence.m_adapterWroteFont = host.m_changed;
            return evidence;
        };
    }
    conditions.m_canPreserveFont = true;
    const PaletteApplicationResult result =
        applyPalette(selectionSnapshot(), PAIR, conditions, [&conditions]() { return conditions; });
    CHECK(host.m_changed && before != QApplication::font() && result.m_fontChanged == true);
    CHECK(result.m_status == ApplicationStatus::ConstraintViolated && result.m_targets.size() == 2 &&
          result.m_targets.front().satisfied());
    if (auditedWrite)
    {
        CHECK(findImpactDiagnostic(
                  result, WidgetPaletteDiagnostics::unauthorizedFontWrite(), QStringLiteral("UnauthorizedFontWrite"))
                  .severity() == DiagnosticSeverity::Error);
        return;
    }
    CHECK(findImpactDiagnostic(
              result, WidgetPaletteDiagnostics::fontIsolationViolated(), QStringLiteral("FontIsolationViolated"))
              .severity() == DiagnosticSeverity::Error);
}

void checkAuthorizationLifetime(QApplication &app)
{
    SelectionHost host(app);
    const auto checkNext = [&app](const PaletteApplicationResult &previous, ApplicationStatus status)
    {
        CHECK(previous.m_status == status);
        const QPalette before = QApplication::palette();
        // 下一请求仍覆盖原两组，但非活动组要求绿色，确实需要写入。
        const ThemeSnapshot next = selectionSnapshot();
        const Result<QPalette> candidate = generatePalette(next, PAIR, before);
        CHECK(candidate.hasValue() && candidate.value() != before);
        PaletteConditions unauthorized;
        unauthorized.m_current = true;
        checkDenied(applyPalette(next, PAIR, unauthorized, [&unauthorized]() { return unauthorized; }),
                    WidgetPaletteDiagnostics::paletteAuthorizationRequired());
        CHECK(QApplication::palette() == before);
    };
    const auto renew = [&app]() { return allowed(app); };
    checkNext(applyPalette(host.m_snapshot, {}, allowed(app), renew), ApplicationStatus::NoTargets);
    checkNext(applyPalette(accentSnapshot(QStringLiteral("#800080")), PAIR, allowed(app), renew),
              ApplicationStatus::Rejected);
    checkNext(host.apply(), ApplicationStatus::NotSatisfied);
    checkNext(host.apply(), ApplicationStatus::Applied);
    checkNext(host.apply(), ApplicationStatus::AlreadySatisfied);
    QApplication::setPalette(host.m_before);
    host.m_seen = false;
    host.m_after.setColor(QPalette::Active, QPalette::Highlight, QColor(128, 0, 128));
    checkNext(host.apply(), ApplicationStatus::PartiallyApplied);
}

PaletteConditions allowSelection(QApplication &app)
{
    PaletteConditions conditions = allowed(app);
    conditions.m_authorization->m_targets.emplace_back(QPalette::Disabled, QPalette::Highlight);
    return conditions;
}

void checkApplied(QApplication &app,
                  const ThemeSnapshot &snapshot,
                  const Mapping &mapping,
                  const QPalette &expected,
                  std::size_t count)
{
    const QPalette input = QApplication::palette();
    const Result<QPalette> preview = generatePalette(snapshot, mapping, input);
    CHECK(preview.hasValue() && preview.value() == expected);
    const Result<Mapping> plan = preflightPalette(snapshot, mapping, allowSelection(app));
    CHECK(plan.hasValue() && plan.value().size() == count && QApplication::palette() == input);
    const PaletteApplicationResult result =
        applyPalette(snapshot, mapping, allowSelection(app), [&app]() { return allowSelection(app); });
    CHECK(result.m_status == PaletteApplicationResult::Status::Applied && result.wrotePalette());
    CHECK(matchesSubmission(result.m_submitted, expected) && QApplication::palette() == expected);
    CHECK(result.m_targets.size() == count);
    for (const PaletteMappingEntry &entry : mapping)
    {
        const auto matches = [&entry](const PaletteMappingEntry &item)
        { return item.m_source == entry.m_source && item.m_group == entry.m_group && item.m_role == entry.m_role; };
        CHECK(std::count_if(plan.value().begin(), plan.value().end(), matches) == 1);
        const auto found = std::find_if(result.m_targets.begin(),
                                        result.m_targets.end(),
                                        [&matches](const PaletteObservation &item) { return matches(item.m_mapping); });
        CHECK(found != result.m_targets.end() && found->satisfied());
        CHECK(found->m_expected == expected.brush(entry.m_group, entry.m_role) && found->m_actual == found->m_expected);
    }
}

struct ExpectedMappingError
{
    DiagnosticId m_id;
    PaletteMappingEntry m_entry;
    QString m_detail = {};
};

void checkMappingError(const Diagnostic &reason, const ExpectedMappingError &expected)
{
    CHECK(reason.id() == expected.m_id && reason.severity() == DiagnosticSeverity::Error);
    checkTarget(reason, expected.m_entry);
    if (expected.m_id == PaletteDiagnostics::sourceConflict())
    {
        CHECK(argument<QString>(reason, QStringLiteral("otherTokenId")) == expected.m_detail);
    }
    if (expected.m_id == PaletteDiagnostics::typeMismatch())
    {
        CHECK(argument<QString>(reason, QStringLiteral("expectedNamespace")) == QStringLiteral("x76c.style"));
        CHECK(argument<QString>(reason, QStringLiteral("expectedLocalName")) == QStringLiteral("Color"));
        CHECK(argument<QString>(reason, QStringLiteral("actualNamespace")) == QStringLiteral("x76c.style"));
        CHECK(argument<QString>(reason, QStringLiteral("actualLocalName")) == expected.m_detail);
    }
}

struct OceanContext final
{
    explicit OceanContext(int revision = 5)
    {
        for (int next = 1; next <= revision; ++next)
        {
            CHECK(m_context.submit(next % 2 ? m_ocean : m_dark).confirmedRevision() == static_cast<quint64>(next));
        }
    }

    void checkOcean() const
    {
        CHECK(m_context.revision() == 5 && m_context.state().appearance() == EffectiveAppearance::Light);
        CHECK(ThemeChangeSet::compare(m_context.state().snapshot(), m_ocean.snapshot()).isEmpty());
    }

    const ThemeState m_ocean{accentSnapshot(QStringLiteral("#0000ff")), EffectiveAppearance::Light};
    const ThemeState m_dark{m_ocean.snapshot(), EffectiveAppearance::Dark};
    ThemeContext m_context{m_dark};
};

void checkSwitchCallbacks(QApplication &app, bool throws)
{
    OceanContext ocean;
    const ThemeState forest(selectionSnapshot(), EffectiveAppearance::Light);
    QApplication::setPalette(lightPalette());
    const QPalette before = QApplication::palette();
    int checks = 0;
    int reports = 0;
    int publications = 0;
    const ThemeSubscription subscription = ocean.m_context.subscribe(
        ocean.m_context,
        [](ThemeState, quint64 revision) { CHECK(revision == 5); },
        [&reports, &publications](ThemeStateChangePtr change)
        {
            CHECK(reports == 1 && change->previousRevision() == 5 && change->currentRevision() == 6);
            ++publications;
        });
    PaletteConditions initial = allowed(app);
    const auto recheck = [&checks, &initial, &ocean, throws]()
    {
        CHECK(++checks == 1 && ocean.m_context.revision() == 6);
        if (throws)
        {
            throw std::runtime_error("Authorization unavailable");
        }
        initial.m_authorization->m_targets.pop_back();
        return initial;
    };
    const DiagnosticId reason =
        throws ? WidgetPaletteDiagnostics::requestNotCurrent() : WidgetPaletteDiagnostics::targetNotAuthorized();
    const auto completed = [&reports, &reason, &ocean](const PaletteApplicationResult &backend)
    {
        checkDenied(backend, reason);
        CHECK(ocean.m_context.submit(ocean.m_ocean).failure() == ThemeSubmissionResult::Failure::ReentrantSubmission);
        ++reports;
        throw std::runtime_error("Observer failed");
    };
    const PaletteSwitchResult result = switchPalette(ocean.m_context, forest, PAIR, initial, recheck, completed);
    CHECK(result.m_submission && result.m_submission->confirmedRevision() == 6 && result.m_application);
    checkDenied(*result.m_application, reason);
    CHECK(result.isPartialSuccess());
    if (!throws)
    {
        checkTarget(result.m_application->m_diagnostics.front(), PAIR.back());
    }
    CHECK(publications == 1 && reports == 1 && checks == 1 && QApplication::palette() == before);
    CHECK(ocean.m_context.revision() == 6 &&
          ThemeChangeSet::compare(ocean.m_context.state().snapshot(), forest.snapshot()).isEmpty());
}

void checkUnchangedHandoff(QApplication &app)
{
    OceanContext ocean;
    const ThemeSubscription subscription = ocean.m_context.subscribe(
        ocean.m_context,
        [](ThemeState, quint64 revision) { CHECK(revision == 5); },
        [](ThemeStateChangePtr) { CHECK(false); });
    QPalette input = lightPalette();
    input.setColor(QPalette::Active, QPalette::Highlight, Qt::red);
    QApplication::setPalette(input);
    const auto recheck = [&app, &ocean]()
    {
        CHECK(ocean.m_context.submit(ocean.m_dark).failure() == ThemeSubmissionResult::Failure::ReentrantSubmission);
        return allowed(app);
    };
    const PaletteSwitchResult result =
        switchPalette(ocean.m_context, ocean.m_ocean, {PAIR.front()}, allowed(app), recheck);
    CHECK(result.m_submission && result.m_submission->status() == ThemeSubmissionResult::Status::Unchanged);
    CHECK(result.m_submission->confirmedRevision() == 5 && result.m_application);
    CHECK(result.m_application->m_status == ApplicationStatus::Applied && result.m_application->wrotePalette());
    CHECK(QApplication::palette().color(QPalette::Active, QPalette::Highlight) == QColor(Qt::blue));
    ocean.checkOcean();
}

PaletteConditions unexpectedRecheck()
{
    CHECK(false);
    return {};
}

using SubmissionStatus = ThemeSubmissionResult::Status;

void checkForest(const ThemeContext &context, const ThemeState &forest)
{
    CHECK(context.revision() == 6 && context.state().appearance() == forest.appearance());
    CHECK(ThemeChangeSet::compare(context.state().snapshot(), forest.snapshot()).isEmpty());
}

void checkFailureAfterPublication(QApplication &app)
{
    SelectionHost host(app);
    OceanContext ocean;
    ThemeContext &context = ocean.m_context;
    const ThemeState forest(host.m_snapshot, EffectiveAppearance::Light);
    int publications = 0;
    const ThemeSubscription subscription = context.subscribe(
        context,
        [](ThemeState, quint64 start) { CHECK(start == 5); },
        [&publications, &context, &forest, &host](ThemeStateChangePtr change)
        {
            CHECK(!host.m_seen && change->previousRevision() == 5 && change->currentRevision() == 6);
            checkForest(context, forest);
            ++publications;
        });
    const ThemeSubmissionResult submitted = context.submit(forest);
    CHECK(publications == 1 && submitted.status() == SubmissionStatus::Changed && submitted.confirmedRevision() == 6);
    const PaletteApplicationResult failed = host.apply();
    checkPairResult(host, failed, ApplicationStatus::NotSatisfied, host.m_before);
    CHECK(QApplication::palette() == host.m_before && publications == 1);
    CHECK(submitted.status() == SubmissionStatus::Changed && submitted.confirmedRevision() == 6);
    checkForest(context, forest);
}

void checkPostCommitWrite(QApplication &app, ApplicationStatus expected)
{
    SelectionHost host(app);
    if (expected != ApplicationStatus::NotSatisfied)
    {
        host.m_after.setColor(QPalette::Active, QPalette::Highlight, QColor(128, 0, 128));
    }
    PaletteConditions latest = allowed(app);
    std::optional<ReadbackError> unknown;
    if (expected == ApplicationStatus::Unconfirmed)
    {
        unknown = ReadbackError{QPalette::Inactive, QStringLiteral("ReadbackCheckFailed")};
        latest.m_readbackLimit = [&host](PaletteTarget target) -> std::optional<QString>
        {
            CHECK(host.m_seen);
            if (target.m_group == QPalette::Inactive && target.m_role == QPalette::Highlight)
            {
                throw std::runtime_error("Inactive selection unavailable");
            }
            return std::nullopt;
        };
    }
    OceanContext ocean;
    ThemeContext &context = ocean.m_context;
    const ThemeState forest(host.m_snapshot, EffectiveAppearance::Light);
    const PaletteProbe &probe = dynamic_cast<PaletteProbe &>(*QApplication::style());
    int publications = 0;
    int checks = 0;
    std::optional<PaletteApplicationResult> reported;
    const ThemeSubscription subscription = context.subscribe(
        context,
        [](ThemeState, quint64 start) { CHECK(start == 5); },
        [&publications, &reported, &host, &context, &forest, expected, &unknown](ThemeStateChangePtr change)
        {
            CHECK(reported && change->previousRevision() == 5 && change->currentRevision() == 6);
            checkPairResult(host, *reported, expected, host.m_after, unknown);
            checkForest(context, forest);
            CHECK(ThemeChangeSet::compare(change->state().snapshot(), forest.snapshot()).isEmpty());
            ++publications;
        });
    const auto recheck = [&context, &forest, &latest, &checks]()
    {
        checkForest(context, forest);
        ++checks;
        return latest;
    };
    const auto completed = [&reported, &publications](const PaletteApplicationResult &backend)
    {
        CHECK(!reported && publications == 0);
        reported = backend;
    };
    // 先记录后端提交的完整映射，再记录 SelectionHost 在原生事件中主动设置的配色。
    const int polishes = probe.m_polishes;
    const std::vector<QPalette> &writes = host.m_changes.emplace();
    const PaletteSwitchResult result = switchPalette(context, forest, PAIR, allowed(app), recheck, completed);
    CHECK(result.m_preflight.hasValue() && result.m_preflight.value().size() == PAIR.size());
    CHECK(result.m_submission && result.m_submission->status() == SubmissionStatus::Changed);
    CHECK(result.m_submission->confirmedRevision() == 6 && result.m_application && publications == 1);
    CHECK(result.isPartialSuccess() == (expected != ApplicationStatus::Unconfirmed));
    CHECK(probe.m_polishes == polishes + 2);
    CHECK(writes.size() == 2 && writes.front() == host.m_requested && writes.back() == host.m_after);
    QCoreApplication::processEvents();
    CHECK(probe.m_polishes == polishes + 2 && writes.size() == 2 && QApplication::palette() == host.m_after);
    CHECK(checks == 1 && publications == 1);
    checkForest(context, forest);

    PaletteConditions unauthorized;
    unauthorized.m_current = true;
    checkDenied(applyPalette(host.m_snapshot, PAIR, unauthorized, unexpectedRecheck),
                WidgetPaletteDiagnostics::paletteAuthorizationRequired());
    CHECK(probe.m_polishes == polishes + 2 && writes.size() == 2 && publications == 1);
    checkPairResult(host, *result.m_application, expected, host.m_after, unknown);
}

struct FailedSwitch final
{
    explicit FailedSwitch(QApplication &app)
        : m_host(app), m_forest(m_host.m_snapshot, EffectiveAppearance::Light),
          m_subscription(m_context.subscribe(
              m_context,
              [](ThemeState, quint64 start) { CHECK(start == 5); },
              [this](ThemeStateChangePtr change)
              {
                  CHECK(change->previousRevision() == 5 + m_publications &&
                        change->currentRevision() == 6 + m_publications);
                  ++m_publications;
              })),
          m_writes(m_host.m_changes.emplace()),
          m_first(switchPalette(m_context, m_forest, PAIR, allowed(app), [&app]() { return allowed(app); }))
    {
        CHECK(m_writes.size() == 2 && m_writes.front() == m_host.m_requested && m_writes.back() == m_host.m_before);
        checkOriginal();
    }

    void checkOriginal() const
    {
        CHECK(m_first.isPartialSuccess() && m_first.m_submission->status() == SubmissionStatus::Changed);
        CHECK(m_first.m_submission->confirmedRevision() == 6 && m_publications == 1);
        checkForest(m_context, m_forest);
        checkPairResult(m_host, *m_first.m_application, ApplicationStatus::NotSatisfied, m_host.m_before);
    }

    PaletteConditions authorize(const Mapping &requested = PAIR) const
    {
        PaletteConditions conditions;
        if (m_source && m_selected)
        {
            if (m_source != &m_context || m_selected != &requested)
            {
                conditions.m_invalidation = PaletteInvalidation::RequestReplaced;
            }
            else if (m_context.revision() != m_first.m_submission->confirmedRevision())
            {
                conditions.m_invalidation = PaletteInvalidation::RequestExpired;
            }
            else
            {
                conditions.m_current = true;
            }
        }
        conditions.m_authorization = PaletteAuthorization{
            &m_host.m_app, {{QPalette::Active, QPalette::Highlight}, {QPalette::Inactive, QPalette::Highlight}}};
        return conditions;
    }

    SelectionHost m_host;
    OceanContext m_origin;
    ThemeContext &m_context = m_origin.m_context;
    const ThemeState m_forest;
    quint64 m_publications = 0;
    const ThemeSubscription m_subscription;
    const std::vector<QPalette> &m_writes;
    const PaletteSwitchResult m_first;
    const ThemeContext *m_source = &m_context;
    // 宿主每次选用一个独立、不可变的映射实例，标识该次选择。
    const Mapping *m_selected = &PAIR;
};

void checkBackendRetry(QApplication &app, bool failAgain)
{
    FailedSwitch attempt(app);
    SelectionHost &host = attempt.m_host;
    if (failAgain)
    {
        host.m_seen = false;
        host.m_after.setColor(QPalette::Active, QPalette::Highlight, Qt::red);
    }
    const PaletteApplicationResult retry =
        applyPalette(host.m_snapshot, PAIR, attempt.authorize(), [&attempt]() { return attempt.authorize(); });
    const QPalette &actual = failAgain ? host.m_after : host.m_requested;
    CHECK(attempt.m_writes.size() == (failAgain ? 4u : 3u) && attempt.m_writes[2] == host.m_requested);
    CHECK(attempt.m_writes.back() == actual && QApplication::palette() == actual);
    checkPairResult(host, retry, failAgain ? ApplicationStatus::NotSatisfied : ApplicationStatus::Applied, actual);
    attempt.checkOriginal();
}

void checkRetryRefusal(QApplication &app)
{
    FailedSwitch attempt(app);
    const SelectionHost &host = attempt.m_host;
    const PaletteProbe &probe = dynamic_cast<PaletteProbe &>(*QApplication::style());
    const int polishes = probe.m_polishes;
    const auto refuse = [&attempt, &host](const auto &recheck, const DiagnosticId &reason)
    {
        const PaletteApplicationResult retry = applyPalette(host.m_snapshot, PAIR, attempt.authorize(), recheck);
        checkDenied(retry, reason);
        CHECK(!retry.m_submitted && attempt.m_writes.size() == 2 && QApplication::palette() == host.m_before);
        attempt.checkOriginal();
        return retry;
    };
    const auto revoke = [&attempt]()
    {
        PaletteConditions latest = attempt.authorize();
        latest.m_authorization.reset();
        latest.m_invalidation = PaletteInvalidation::AuthorizationRevoked;
        return latest;
    };
    refuse(revoke, WidgetPaletteDiagnostics::authorizationRevoked());
    const auto narrow = [&attempt]()
    {
        PaletteConditions latest = attempt.authorize();
        latest.m_authorization->m_targets.pop_back();
        return latest;
    };
    const PaletteApplicationResult denied = refuse(narrow, WidgetPaletteDiagnostics::targetNotAuthorized());
    checkTarget(denied.m_diagnostics.front(), PAIR.back());
    refuse([]() -> PaletteConditions { throw std::runtime_error("Selection unavailable"); },
           WidgetPaletteDiagnostics::requestNotCurrent());
    attempt.m_source = nullptr;
    refuse(unexpectedRecheck, WidgetPaletteDiagnostics::requestNotCurrent());
    OceanContext other(6);
    CHECK(other.m_context.revision() == attempt.m_context.revision());
    attempt.m_source = &other.m_context;
    refuse(unexpectedRecheck, WidgetPaletteDiagnostics::requestReplaced());
    CHECK(probe.m_polishes == polishes);
}

void checkReselectedPalette(QApplication &app)
{
    FailedSwitch attempt(app);
    const SelectionHost &host = attempt.m_host;
    const Mapping activeOnly{PAIR.front()};
    const auto replaceMapping = [&attempt, &activeOnly]()
    {
        attempt.m_selected = &activeOnly;
        return attempt.authorize();
    };
    checkDenied(applyPalette(host.m_snapshot, PAIR, attempt.authorize(), replaceMapping),
                WidgetPaletteDiagnostics::requestReplaced());
    CHECK(attempt.m_writes.size() == 2 && QApplication::palette() == host.m_before);
    attempt.checkOriginal();

    // 用户重新选择两组相同的映射，也不恢复旧请求的资格。
    const Mapping selectedAgain{PAIR.front(), PAIR.back()};
    attempt.m_selected = &selectedAgain;
    checkDenied(applyPalette(host.m_snapshot, PAIR, attempt.authorize(), unexpectedRecheck),
                WidgetPaletteDiagnostics::requestReplaced());
    CHECK(attempt.m_writes.size() == 2);
    const auto confirm = [&attempt, &selectedAgain]() { return attempt.authorize(selectedAgain); };
    const PaletteApplicationResult fresh = applyPalette(host.m_snapshot, selectedAgain, confirm(), confirm);
    CHECK(attempt.m_writes.size() == 3 && attempt.m_writes.back() == host.m_requested);
    checkPairResult(host, fresh, ApplicationStatus::Applied, host.m_requested);
    attempt.checkOriginal();
}

void checkExpiredRetry(QApplication &app)
{
    FailedSwitch attempt(app);
    const SelectionHost &host = attempt.m_host;
    CHECK(attempt.m_context.submit(attempt.m_origin.m_ocean).confirmedRevision() == 7);
    const PaletteApplicationResult retry = applyPalette(host.m_snapshot, PAIR, attempt.authorize(), unexpectedRecheck);
    checkDenied(retry, WidgetPaletteDiagnostics::requestExpired());
    CHECK(attempt.m_writes.size() == 2 && QApplication::palette() == host.m_before);
    CHECK(attempt.m_context.revision() == 7 && attempt.m_publications == 2);
    CHECK(ThemeChangeSet::compare(attempt.m_context.state().snapshot(), attempt.m_origin.m_ocean.snapshot()).isEmpty());
    CHECK(attempt.m_first.m_submission->confirmedRevision() == 6 && attempt.m_first.isPartialSuccess());
    checkPairResult(host, *attempt.m_first.m_application, ApplicationStatus::NotSatisfied, host.m_before);
}

void checkUnchangedIsolationFailure(QApplication &app)
{
    SelectionHost host(app);
    host.adjustBodyAfterWrite();
    ThemeContext context(ThemeState(host.m_snapshot, EffectiveAppearance::Light));
    const ThemeSubscription subscription = context.subscribe(
        context, [](ThemeState, quint64 start) { CHECK(start == 0); }, [](ThemeStateChangePtr) { CHECK(false); });
    PaletteConditions conditions = allowed(app);
    conditions.m_preserveBrushes = {BODY};
    conditions.m_canPreserveBrushes = {BODY};
    const PaletteSwitchResult result =
        switchPalette(context, context.state(), PAIR, conditions, [&conditions]() { return conditions; });
    CHECK(result.m_submission && result.m_submission->status() == SubmissionStatus::Unchanged);
    CHECK(result.m_submission->confirmedRevision() == 0 && context.revision() == 0);
    CHECK(host.m_seen && result.m_application &&
          result.m_application->m_status == ApplicationStatus::ConstraintViolated);
    CHECK(result.isPartialSuccess());
}

void checkIndependentResults(QApplication &app,
                             SubmissionStatus submission,
                             const QColor &highlight,
                             const Mapping &mapping,
                             ApplicationStatus expected)
{
    const bool changed = submission == SubmissionStatus::Changed;
    const quint64 revision = changed ? 6 : 5;
    OceanContext ocean(4);
    ThemeContext &context = ocean.m_context;
    const ThemeState initial =
        changed ? ocean.m_ocean : ThemeState(accentSnapshot(QStringLiteral("#800080")), EffectiveAppearance::Light);
    CHECK(context.submit(initial).confirmedRevision() == 5);
    const ThemeState forest(accentSnapshot(QStringLiteral("#800080")), EffectiveAppearance::Light);
    QPalette input = lightPalette();
    input.setColor(QPalette::Active, QPalette::Highlight, highlight);
    QApplication::setPalette(input);
    const QPalette before = QApplication::palette();
    CHECK(before.brush(QPalette::Active, QPalette::Highlight) == QBrush(highlight));
    const PaletteProbe &probe = dynamic_cast<PaletteProbe &>(*QApplication::style());
    const int polishes = probe.m_polishes;
    int reports = 0;
    int publications = 0;
    const ThemeSubscription subscription = context.subscribe(
        context,
        [&initial](ThemeState state, quint64 start)
        { CHECK(start == 5 && ThemeChangeSet::compare(state.snapshot(), initial.snapshot()).isEmpty()); },
        [&reports, &publications, &forest](ThemeStateChangePtr change)
        {
            CHECK(reports == 1 && change->previousRevision() == 5 && change->currentRevision() == 6);
            CHECK(!change->appearanceChanged() && change->changes().kind(ACCENT) == ThemeChangeSet::Kind::Modified);
            CHECK(ThemeChangeSet::compare(change->state().snapshot(), forest.snapshot()).isEmpty());
            ++publications;
        });
    const auto completed = [&reports, &context, revision, expected](const PaletteApplicationResult &backend)
    {
        CHECK(context.revision() == revision && backend.m_status == expected);
        ++reports;
    };
    const PaletteSwitchResult result =
        switchPalette(context, forest, mapping, allowed(app), [&app]() { return allowed(app); }, completed);
    CHECK(result.m_preflight.hasValue() && result.m_preflight.value().size() == mapping.size());
    CHECK(result.m_submission && result.m_submission->status() == submission);
    CHECK(!result.isPartialSuccess());
    CHECK(result.m_submission->confirmedRevision() == revision && context.revision() == revision);
    CHECK(context.state().appearance() == EffectiveAppearance::Light);
    CHECK(ThemeChangeSet::compare(context.state().snapshot(), (changed ? forest : initial).snapshot()).isEmpty());
    CHECK(reports == 1 && publications == (changed ? 1 : 0));
    CHECK(result.m_application && result.m_application->m_status == expected);
    const bool wrote = expected == ApplicationStatus::Applied;
    CHECK(result.m_application->m_targets.size() == mapping.size() && result.m_application->wrotePalette() == wrote);
    if (!mapping.empty())
    {
        const PaletteObservation &target = result.m_application->m_targets.front();
        CHECK(target.satisfied() && target.m_expected == QBrush(QColor(128, 0, 128)));
        CHECK(target.m_actual == target.m_expected);
    }
    QPalette after = before;
    if (wrote)
    {
        after.setColor(QPalette::Active, QPalette::Highlight, QColor(128, 0, 128));
        CHECK(matchesSubmission(result.m_application->m_submitted, after));
    }
    CHECK((probe.m_polishes > polishes) == wrote && QApplication::palette() == after);

    // 上一次授权已结束，即使没有写入也不能留给下一次切换。
    PaletteConditions unauthorized;
    unauthorized.m_current = true;
    const int previous = probe.m_polishes;
    const PaletteSwitchResult next =
        switchPalette(context, ocean.m_ocean, {PAIR.front()}, unauthorized, unexpectedRecheck);
    rejected(next.m_preflight, WidgetPaletteDiagnostics::paletteAuthorizationRequired());
    CHECK(!next.m_submission && !next.m_application);
    CHECK(!next.isPartialSuccess());
    CHECK(context.revision() == revision && publications == (changed ? 1 : 0));
    CHECK(probe.m_polishes == previous && QApplication::palette() == after);
}

void checkSwitchAffinity(QApplication &app)
{
    OceanContext ocean;
    const ThemeState forest(selectionSnapshot(), EffectiveAppearance::Light);
    const auto attempt = [&app, &forest, &ocean]()
    { return switchPalette(ocean.m_context, forest, PAIR, allowed(app), unexpectedRecheck); };
    const PaletteSwitchResult worker = std::async(std::launch::async, attempt).get();
    CHECK(!worker.m_submission && !worker.m_application);
    rejected(worker.m_preflight, WidgetPaletteDiagnostics::guiThreadRequired());
    ocean.m_context.moveToThread(nullptr);
    const PaletteSwitchResult detached = attempt();
    ocean.m_context.moveToThread(app.thread());
    CHECK(!detached.m_submission && !detached.m_application);
    const Diagnostic reason = rejected(detached.m_preflight, WidgetPaletteDiagnostics::contextThreadRequired());
    CHECK(reason.id() ==
          DiagnosticId::create(QStringLiteral("x76c.style.widgets.palette"), QStringLiteral("ContextThreadRequired"))
              .value());
    ocean.checkOcean();
}

void checkRejectedSubmission(QApplication &app, const Observer &observer)
{
    OceanContext ocean(4);
    ThemeContext &context = ocean.m_context;
    const ThemeState forest(selectionSnapshot(), EffectiveAppearance::Light);
    QApplication::setPalette(lightPalette());
    QCoreApplication::sendPostedEvents(nullptr, QEvent::ApplicationPaletteChange);
    const QPalette before = QApplication::palette();
    const int events = observer.m_changes;
    int publications = 0;
    const auto duringPublication = [&ocean, &app, &publications, &forest](ThemeStateChangePtr change)
    {
        CHECK(++publications == 1 && change->previousRevision() == 4 && change->currentRevision() == 5);
        ocean.checkOcean();
        const PaletteSwitchResult attempt =
            switchPalette(ocean.m_context, forest, PAIR, allowed(app), unexpectedRecheck);
        CHECK(attempt.m_preflight.hasValue() && attempt.m_preflight.value().size() == 2);
        CHECK(attempt.m_submission && attempt.m_submission->status() == ThemeSubmissionResult::Status::Failed);
        CHECK(!attempt.isPartialSuccess());
        CHECK(attempt.m_submission->failure() == ThemeSubmissionResult::Failure::ReentrantSubmission);
        CHECK(!attempt.m_submission->confirmedRevision() && !attempt.m_application);
        ocean.checkOcean();
    };
    const ThemeSubscription subscription =
        context.subscribe(context, [](ThemeState, quint64 revision) { CHECK(revision == 4); }, duringPublication);
    CHECK(context.submit(ocean.m_ocean).confirmedRevision() == 5);
    QCoreApplication::sendPostedEvents(nullptr, QEvent::ApplicationPaletteChange);
    CHECK(publications == 1 && observer.m_changes == events && QApplication::palette() == before);
    ocean.checkOcean();
}

void checkRefused(const Observer &observer,
                  const ThemeSnapshot &snapshot,
                  const Mapping &mapping,
                  const PaletteConditions &conditions,
                  const ExpectedMappingError &error)
{
    QCoreApplication::sendPostedEvents(nullptr, QEvent::ApplicationPaletteChange);
    const int changes = observer.m_changes;
    const QPalette input = QApplication::palette();
    const Result<QPalette> preview = generatePalette(snapshot, mapping, input);
    if (error.m_id == WidgetPaletteDiagnostics::gradientNotPreservable())
    {
        CHECK(preview.hasValue() && input.brush(error.m_entry.m_group, error.m_entry.m_role).gradient());
        CHECK(preview.value().brush(error.m_entry.m_group, error.m_entry.m_role).style() == Qt::SolidPattern);
    }
    else
    {
        CHECK(!preview.hasValue() && preview.failureReason());
        checkMappingError(*preview.failureReason(), error);
    }
    checkMappingError(rejected(preflightPalette(snapshot, mapping, conditions), error.m_id), error);
    bool rechecked = false;
    const PaletteApplicationResult result = applyPalette(snapshot,
                                                         mapping,
                                                         conditions,
                                                         [&conditions, &rechecked]()
                                                         {
                                                             rechecked = true;
                                                             return conditions;
                                                         });
    CHECK(!rechecked);
    checkDenied(result, error.m_id);
    checkMappingError(result.m_diagnostics.front(), error);

    OceanContext ocean;
    ocean.checkOcean();
    const ThemeSubscription subscription = ocean.m_context.subscribe(
        ocean.m_context,
        [](ThemeState, quint64 revision) { CHECK(revision == 5); },
        [](ThemeStateChangePtr) { CHECK(false); });
    const PaletteSwitchResult attempt = switchPalette(ocean.m_context,
                                                      ThemeState(snapshot, EffectiveAppearance::Light),
                                                      mapping,
                                                      conditions,
                                                      [&rechecked]()
                                                      {
                                                          rechecked = true;
                                                          return PaletteConditions{};
                                                      });
    checkMappingError(rejected(attempt.m_preflight, error.m_id), error);
    CHECK(!rechecked && !attempt.m_submission && !attempt.m_application);
    ocean.checkOcean();
    QCoreApplication::sendPostedEvents(nullptr, QEvent::ApplicationPaletteChange);
    CHECK(observer.m_changes == changes && QApplication::palette() == input);
}

void checkHighlightRanges(QApplication &app, const Observer &observer)
{
    const ThemeSnapshot snapshot = selectionSnapshot();
    QPalette input = lightPalette();
    input.setBrush(QPalette::Active, QPalette::Window, blueGradient());
    input.setBrush(QPalette::Active, QPalette::Button, tileBrush(Qt::green));
    for (const HighlightCase &sample : highlightCases())
    {
        QApplication::setPalette(input);
        QPalette expected = input;
        expected.setColor(QPalette::Active, QPalette::Highlight, sample.m_active);
        expected.setColor(QPalette::Inactive, QPalette::Highlight, sample.m_inactive);
        expected.setColor(QPalette::Disabled, QPalette::Highlight, sample.m_disabled);
        checkApplied(app, snapshot, sample.m_mapping, expected, sample.m_targetCount);
    }
    QApplication::setPalette(input);
    const PaletteConditions conditions = allowSelection(app);
    for (const PaletteMappingEntry &invalid : {PaletteMappingEntry(ACCENT, QPalette::Current, QPalette::Highlight),
                                               PaletteMappingEntry(ACCENT, QPalette::Active, QPalette::NoRole)})
    {
        checkRefused(observer, snapshot, {invalid}, conditions, {PaletteDiagnostics::invalidTarget(), invalid});
        checkRefused(observer,
                     snapshot,
                     {SELECTION.front(), invalid},
                     conditions,
                     {PaletteDiagnostics::invalidTarget(), invalid});
    }
    for (const HighlightConflict &sample : highlightConflicts())
    {
        checkRefused(observer,
                     sample.m_snapshot,
                     sample.m_mapping,
                     conditions,
                     {PaletteDiagnostics::sourceConflict(), sample.m_first, sample.m_other.toString()});
    }
    const PaletteMappingEntry missing(BORDER, QPalette::Active, QPalette::Highlight);
    checkRefused(observer, snapshotA(), {missing, missing}, conditions, {PaletteDiagnostics::missingValue(), missing});
    const PaletteMappingEntry dimension(RADIUS, QPalette::Active, QPalette::Highlight);
    checkRefused(observer,
                 snapshotA(),
                 {dimension, dimension},
                 conditions,
                 {PaletteDiagnostics::typeMismatch(), dimension, QStringLiteral("Dimension")});
    const ThemeSnapshot empty = ThemePreparation::prepareDeclarations({}).snapshot().value();
    for (const ThemeSnapshot &ready : {snapshot, empty})
    {
        const Result<QPalette> preview = generatePalette(ready, Mapping{}, input);
        CHECK(preview.hasValue() && preview.value() == input);
        const Result<Mapping> plan = preflightPalette(ready, {}, conditions);
        CHECK(plan.hasValue() && plan.value().empty());
        const PaletteApplicationResult result =
            applyPalette(ready, {}, conditions, [&app]() { return allowSelection(app); });
        CHECK(result.m_status == PaletteApplicationResult::Status::NoTargets && !result.wrotePalette());
        CHECK(result.m_targets.empty() && QApplication::palette() == input);
    }
}

void checkWholeSelection(QApplication &app, const Observer &observer)
{
    const TokenId background = X76C_TOKEN_ID("selection.background");
    const TokenId foreground = X76C_TOKEN_ID("selection.foreground");
    const Mapping selection{{background, QPalette::Active, QPalette::Highlight},
                            {foreground, QPalette::Active, QPalette::HighlightedText},
                            {INACTIVE_SELECTION, QPalette::Inactive, QPalette::Highlight}};
    std::vector<ThemeDefinition::Entry> entries{{background, selectionColor(QStringLiteral("#800080"))},
                                                {INACTIVE_SELECTION, selectionColor(QStringLiteral("#806090"))}};
    const ThemeSnapshot missing = ThemePreparation::prepareDeclarations(entries).snapshot().value();
    entries.push_back({foreground, selectionColor(QStringLiteral("#ffffff"))});
    const ThemeSnapshot ready = ThemePreparation::prepareDeclarations(entries).snapshot().value();
    QPalette input = texturedPalette();
    input.setBrush(QPalette::Active, QPalette::Highlight, blueGradient());
    QApplication::setPalette(input);
    QPalette expected = input;
    expected.setColor(QPalette::Active, QPalette::Highlight, QColor(128, 0, 128));
    expected.setColor(QPalette::Active, QPalette::HighlightedText, Qt::white);
    expected.setColor(QPalette::Inactive, QPalette::Highlight, QColor(128, 96, 144));
    checkApplied(app, ready, selection, expected, 3);

    const auto rejectThenRetry =
        [&app, &observer, &input, &ready, &selection, &expected](
            const ThemeSnapshot &snapshot, const Mapping &mapping, const ExpectedMappingError &error)
    {
        QApplication::setPalette(input);
        checkRefused(observer, snapshot, mapping, allowSelection(app), error);
        checkApplied(app, ready, selection, expected, 3);
    };
    rejectThenRetry(missing, selection, {PaletteDiagnostics::missingValue(), selection[1]});
    entries.back() = {foreground, TokenDefinition::literal(150, builtIn(QStringLiteral("Duration")))};
    const ThemeSnapshot duration = ThemePreparation::prepareDeclarations(entries).snapshot().value();
    rejectThenRetry(
        duration, selection, {PaletteDiagnostics::typeMismatch(), selection[1], QStringLiteral("Duration")});
    Mapping incomplete = selection;
    incomplete[1].m_group = QPalette::Current;
    rejectThenRetry(ready, incomplete, {PaletteDiagnostics::invalidTarget(), incomplete[1]});
    Mapping conflict = selection;
    conflict.emplace_back(foreground, QPalette::Active, QPalette::Highlight);
    rejectThenRetry(ready, conflict, {PaletteDiagnostics::sourceConflict(), selection.front(), foreground.toString()});
    Mapping all = selection;
    all.emplace_back(background, QPalette::Disabled, QPalette::Highlight);
    all.emplace_back(background, QPalette::Inactive, QPalette::Highlight);
    rejectThenRetry(ready, all, {PaletteDiagnostics::sourceConflict(), all.back(), INACTIVE_SELECTION.toString()});

    QApplication::setPalette(input);
    PaletteConditions preserve = allowSelection(app);
    preserve.m_preserveGradients = {{QPalette::Active, QPalette::Highlight}};
    checkRefused(
        observer, ready, selection, preserve, {WidgetPaletteDiagnostics::gradientNotPreservable(), selection.front()});
    checkApplied(app, ready, selection, expected, 3);
}
} // namespace

int main(int argc, char **argv)
{
    bool rechecked = false;
    const auto unexpected = [&rechecked]()
    {
        rechecked = true;
        return PaletteConditions{};
    };
    checkDenied(applyPalette(selectionSnapshot(), SELECTION, {}, unexpected),
                WidgetPaletteDiagnostics::applicationRequired());
    CHECK(!rechecked);
    const PaletteRestorationResult absent = restorePalette({}, {}, unexpected);
    CHECK(!rechecked && !absent.wrotePalette() && absent.m_diagnostics.size() == 1);
    CHECK(absent.m_diagnostics.front().id() == WidgetPaletteDiagnostics::applicationRequired());
    rejected(preflightPalette(selectionSnapshot(), SELECTION, {}), WidgetPaletteDiagnostics::applicationRequired());
    QApplication app(argc, argv);
    Observer observer;
    observer.ensurePolished();
    // Qt 6 可以投递而非同步发送应用调色板事件，先验证观察点能看见实际设置。
    QApplication::setPalette(lightPalette());
    QCoreApplication::sendPostedEvents(nullptr, QEvent::ApplicationPaletteChange);
    CHECK(observer.m_changes > 0);
    const int changes = observer.m_changes;
    const QPalette before = QApplication::palette();
    const PaletteConditions conditions = allowed(app);
    const ThemeSnapshot snapshot = selectionSnapshot();
    rejected(std::async(std::launch::async,
                        [&snapshot, &conditions]() { return preflightPalette(snapshot, SELECTION, conditions); })
                 .get(),
             WidgetPaletteDiagnostics::guiThreadRequired());
    checkDenied(std::async(std::launch::async,
                           [&snapshot, &conditions, &unexpected]()
                           { return applyPalette(snapshot, SELECTION, conditions, unexpected); })
                    .get(),
                WidgetPaletteDiagnostics::guiThreadRequired());
    CHECK(!rechecked);
    const PaletteRestorationResult worker =
        std::async(std::launch::async,
                   [&conditions, &unexpected]() { return restorePalette({}, conditions, unexpected); })
            .get();
    CHECK(!rechecked && !worker.wrotePalette() && worker.m_diagnostics.size() == 1);
    CHECK(worker.m_diagnostics.front().id() == WidgetPaletteDiagnostics::guiThreadRequired());
    checkRecheck(app);
    checkInvalidation(app);
    checkSelection(app);
    checkInvalidMapping(app);
    checkEqualSources(app);
    checkDiagnosticIds();
    checkAuthorization(app);
    checkCoverage(app);
    checkScope(app);
    checkEffects(app);
    checkImpactRefusal(app);
    checkFontCapability(app);
    checkBrushCapability(app);
    QCoreApplication::sendPostedEvents(nullptr, QEvent::ApplicationPaletteChange);
    CHECK(observer.m_changes == changes && QApplication::palette() == before);
    checkGradient(app, observer);
    checkAuthorizationChanges(app, observer);
    checkRequestSnapshot(app);
    checkSolidFill(app);
    checkReadback(app);
    checkHighlightRanges(app, observer);
    checkWholeSelection(app, observer);
    checkRejectedSubmission(app, observer);
    checkSwitchAffinity(app);
    checkUnchangedHandoff(app);
    checkSwitchCallbacks(app, false);
    checkSwitchCallbacks(app, true);
    QApplication::setStyle(new PaletteProbe);
    checkIndependentResults(app, SubmissionStatus::Changed, Qt::blue, {}, ApplicationStatus::NoTargets);
    checkIndependentResults(
        app, SubmissionStatus::Changed, QColor(128, 0, 128), {PAIR.front()}, ApplicationStatus::AlreadySatisfied);
    checkIndependentResults(app, SubmissionStatus::Unchanged, Qt::green, {PAIR.front()}, ApplicationStatus::Applied);
    checkIndependentResults(
        app, SubmissionStatus::Unchanged, QColor(128, 0, 128), {PAIR.front()}, ApplicationStatus::AlreadySatisfied);
    checkPrecision(app);
    checkAlpha(app);
    checkTransparentRgb(app);
    checkBrushReplacement(app);
    checkNoFill(app);
    checkUnchangedIsolationFailure(app);
    checkFailureAfterPublication(app);
    checkPostCommitWrite(app, ApplicationStatus::NotSatisfied);
    checkPostCommitWrite(app, ApplicationStatus::PartiallyApplied);
    checkPostCommitWrite(app, ApplicationStatus::Unconfirmed);
    checkBackendRetry(app, false);
    checkBackendRetry(app, true);
    checkRetryRefusal(app);
    checkExpiredRetry(app);
    checkReselectedPalette(app);
    checkFailedWrite(app);
    checkPartialWrite(app);
    checkLimitedReadback(app);
    checkReadbackError(app, true);
    checkReadbackError(app, false);
    checkAuthorizationLifetime(app);
    checkStyleImpact(app, true);
    checkStyleImpact(app, false);
    checkUnknownImpact(app);
    checkRestoreAuthorization(app, observer);
    checkRestoreRecheck(app, observer);
    checkRestoreTargets(app);
    checkRestoredBrushes(app);
    checkRestoredOriginalPalette(app, observer);
    checkPartialRestore(app, false);
    checkPartialRestore(app, true);
    checkRestoreLimit(app, false);
    checkRestoreLimit(app, true);
    checkRestoreTexture(app, false);
    checkRestoreTexture(app, true);
    checkRestoreText(app);
    checkRestoreNoWrite(app);
    checkRestoreRequestSnapshot(app);
    checkRestoreIsolation(app);
    checkFontLimit(app, false);
    checkFontLimit(app, true);
    checkEvidenceFailure(app);
    checkUnobservableBody(app, true);
    checkUnobservableBody(app, false);
    checkBodyIsolation(app);
    checkGradientIsolation(app);
    checkExternalPixels(app);
    checkTextureChanges(app);
    checkUnauthorizedBrush(app, false);
    checkUnauthorizedBrush(app, true);
    checkExpectedFontChange(app);
    checkFontChange(app, false);
    checkFontChange(app, true);
}
