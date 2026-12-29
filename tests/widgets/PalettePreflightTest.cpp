#include <x76c/style/Diagnostic.h>
#include <x76c/style/PaletteMapping.h>
#include <x76c/style/ThemePreparation.h>
#include <x76c/style/ThemeSnapshot.h>
#include <x76c/style/widgets/PalettePreflight.h>

#include "../core/PaletteMappingSamples.h"

#include <QApplication>
#include <QColor>
#include <QCoreApplication>
#include <QEvent>
#include <QPalette>
#include <QWidget>

#include <QString>

#include <future>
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

Diagnostic rejected(const Result<Mapping> &result, const QString &code)
{
    CHECK(!result.hasValue() && result.failureReason());
    const Diagnostic &reason = *result.failureReason();
    CHECK(reason.id().domain() == QStringLiteral("x76c.style.widgets.palette") && reason.id().code() == code);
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
        CHECK(conflict.failureReason() && conflict.failureReason()->id() == PaletteDiagnostics::sourceConflict());
        checkTarget(*conflict.failureReason(), {ACCENT, QPalette::Inactive, QPalette::Highlight});
        CHECK(argument<QString>(*conflict.failureReason(), QStringLiteral("otherTokenId")) ==
              INACTIVE_SELECTION.toString());
    }
    Mapping incomplete = SELECTION;
    incomplete.emplace_back(ACCENT, QPalette::Current, QPalette::Highlight);
    const Result<Mapping> invalid = preflightPalette(snapshot, incomplete, conditions);
    CHECK(invalid.failureReason() && invalid.failureReason()->id() == PaletteDiagnostics::invalidTarget());
    checkTarget(*invalid.failureReason(), incomplete.back());
    for (const HighlightConflict &conflict : highlightConflicts())
    {
        const Result<Mapping> result = preflightPalette(conflict.m_snapshot, conflict.m_mapping, conditions);
        CHECK(result.failureReason() && result.failureReason()->id() == PaletteDiagnostics::sourceConflict());
        checkTarget(*result.failureReason(), conflict.m_first);
        CHECK(argument<QString>(*result.failureReason(), QStringLiteral("otherTokenId")) ==
              conflict.m_other.toString());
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
    CHECK(conflict.failureReason() && conflict.failureReason()->id() == PaletteDiagnostics::sourceConflict());
    checkTarget(*conflict.failureReason(), mapping.front());
    CHECK(argument<QString>(*conflict.failureReason(), QStringLiteral("otherTokenId")) == BACKGROUND.toString());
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
             QStringLiteral("PaletteAuthorizationRequired"));
    rejected(preflightPalette(blue, active, conditions), QStringLiteral("PaletteAuthorizationRequired"));
    conditions = allowed(app);
    conditions.m_authorization->m_application = nullptr;
    rejected(preflightPalette(blue, active, conditions), QStringLiteral("ApplicationNotAuthorized"));
    conditions = allowed(app);
    conditions.m_current = false;
    rejected(preflightPalette(blue, active, conditions), QStringLiteral("RequestNotCurrent"));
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
    checkTarget(rejected(preflightPalette(snapshot, SELECTION, conditions), QStringLiteral("TargetNotAuthorized")),
                SELECTION.back());
    CHECK(passed.hasValue());
    conditions.m_authorization->m_targets = {{QPalette::Inactive, QPalette::Highlight},
                                             {QPalette::Active, QPalette::HighlightedText},
                                             {QPalette::All, QPalette::Highlight}};
    checkTarget(
        rejected(preflightPalette(snapshotA(), {SELECTION.front()}, conditions), QStringLiteral("TargetNotAuthorized")),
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
                         QStringLiteral("GradientNotPreservable")),
                SELECTION.front());
    conditions.m_preserveGradients = {{QPalette::All, QPalette::Highlight}};
    rejected(preflightPalette(selectionSnapshot(), SELECTION, conditions), QStringLiteral("InvalidConstraintTarget"));
    QCoreApplication::sendPostedEvents(nullptr, QEvent::ApplicationPaletteChange);
    CHECK(observer.m_changes == changes && QApplication::palette() == input);
}

void checkScope(QApplication &app)
{
    PaletteConditions conditions = allowed(app);
    conditions.m_scope = PaletteScope::Local;
    rejected(preflightPalette(selectionSnapshot(), SELECTION, conditions), QStringLiteral("ApplicationScopeOnly"));
    conditions.m_scope = PaletteScope::Application;
    conditions.m_requireIsolation = true;
    rejected(preflightPalette(selectionSnapshot(), SELECTION, conditions), QStringLiteral("IsolationUnavailable"));
    conditions.m_requireIsolation = false;
    conditions.m_requiredAdditionalWrite = QStringLiteral("Font");
    const Diagnostic reason = rejected(preflightPalette(selectionSnapshot(), SELECTION, conditions),
                                       QStringLiteral("AdditionalWriteRequired"));
    CHECK(argument<QString>(reason, QStringLiteral("requiredWrite")) == QStringLiteral("Font"));
}

void checkEffects(QApplication &app)
{
    PaletteConditions conditions = allowed(app);
    conditions.m_effects = {{{QPalette::Active, QPalette::WindowText}, false}};
    const Diagnostic reason =
        rejected(preflightPalette(selectionSnapshot(), SELECTION, conditions), QStringLiteral("EffectNotAccepted"));
    CHECK(argument<qint64>(reason, QStringLiteral("group")) == QPalette::Active);
    CHECK(argument<qint64>(reason, QStringLiteral("role")) == QPalette::WindowText);
    conditions.m_effects.front().m_accepted = true;
    PaletteConditions invalid = conditions;
    invalid.m_effects.front().m_target.m_role = QPalette::NoRole;
    rejected(preflightPalette(selectionSnapshot(), SELECTION, invalid), QStringLiteral("InvalidConstraintTarget"));
    const Result<Mapping> result = preflightPalette(selectionSnapshot(), SELECTION, conditions);
    CHECK(result.hasValue() && result.value().size() == 3);
    bool reported = false;
    for (const Diagnostic &report : result.diagnostics())
    {
        if (report.id().code() == QStringLiteral("ExpectedEffect"))
        {
            CHECK(argument<qint64>(report, QStringLiteral("role")) == QPalette::WindowText);
            reported = true;
        }
    }
    CHECK(reported);
    const PaletteMappingEntry text(ACCENT, QPalette::Active, QPalette::WindowText);
    checkTarget(
        rejected(preflightPalette(selectionSnapshot(), {text}, conditions), QStringLiteral("TargetNotAuthorized")),
        text);
}

void checkSelection(QApplication &app)
{
    Mapping mapping = SELECTION;
    mapping.push_back(SELECTION.front());
    const Result<Mapping> result = preflightPalette(selectionSnapshot(), mapping, allowed(app));
    CHECK(result.hasValue() && result.value().size() == 3);
    CHECK(!result.diagnostics().empty() &&
          result.diagnostics().front().id().code() == QStringLiteral("ApplicationPalettePropagation"));
}
} // namespace

int main(int argc, char **argv)
{
    rejected(preflightPalette(selectionSnapshot(), SELECTION, {}), QStringLiteral("ApplicationRequired"));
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
             QStringLiteral("GuiThreadRequired"));
    checkSelection(app);
    checkInvalidMapping(app);
    checkEqualSources(app);
    checkAuthorization(app);
    checkCoverage(app);
    checkScope(app);
    checkEffects(app);
    QCoreApplication::sendPostedEvents(nullptr, QEvent::ApplicationPaletteChange);
    CHECK(observer.m_changes == changes && QApplication::palette() == before);
    checkGradient(app, observer);
}
