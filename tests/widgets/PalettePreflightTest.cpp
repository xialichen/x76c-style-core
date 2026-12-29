#include <x76c/style/Diagnostic.h>
#include <x76c/style/DiagnosticArguments.h>
#include <x76c/style/PaletteMapping.h>
#include <x76c/style/Result.h>
#include <x76c/style/ThemeDefinition.h>
#include <x76c/style/ThemePreparation.h>
#include <x76c/style/ThemeSnapshot.h>
#include <x76c/style/TokenId.h>
#include <x76c/style/widgets/PaletteApplication.h>
#include <x76c/style/widgets/PalettePreflight.h>

#include "../core/PaletteMappingSamples.h"

#include <QApplication>
#include <QBrush>
#include <QChar>
#include <QColor>
#include <QCommonStyle>
#include <QCoreApplication>
#include <QEvent>
#include <QImage>
#include <QLinearGradient>
#include <QMetaObject>
#include <QObject>
#include <QPalette>
#include <QRgba64>
#include <QStyle>
#include <QTransform>
#include <QWidget>

#include <QString>

#include <algorithm>
#include <cstddef>
#include <future>
#include <optional>
#include <stdexcept>
#include <type_traits>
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
    CHECK(result.m_submitted == expected && QApplication::palette() == expected);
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
            CHECK(*result.m_submitted == expected);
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
        if (!m_seen && event->type() == QEvent::ApplicationPaletteChange && QApplication::palette() == m_requested)
        {
            m_seen = true;
            QApplication::setPalette(m_after);
            if (m_deferInactive)
            {
                m_pending = QMetaObject::invokeMethod(this, &SelectionHost::finishInactive, Qt::QueuedConnection);
            }
        }
        return QObject::eventFilter(watched, event);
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
    CHECK(host.m_seen && result.wrotePalette() && result.m_submitted == host.m_requested);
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
    CHECK(result.m_submitted == expected && QApplication::palette() == expected);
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
    QCoreApplication::sendPostedEvents(nullptr, QEvent::ApplicationPaletteChange);
    CHECK(observer.m_changes == changes && QApplication::palette() == before);
    checkGradient(app, observer);
    checkAuthorizationChanges(app, observer);
    checkRequestSnapshot(app);
    checkSolidFill(app);
    checkReadback(app);
    checkHighlightRanges(app, observer);
    checkWholeSelection(app, observer);
    QApplication::setStyle(new PaletteProbe);
    checkPrecision(app);
    checkAlpha(app);
    checkTransparentRgb(app);
    checkBrushReplacement(app);
    checkNoFill(app);
    checkFailedWrite(app);
    checkPartialWrite(app);
    checkLimitedReadback(app);
    checkReadbackError(app, true);
    checkReadbackError(app, false);
    checkAuthorizationLifetime(app);
}
