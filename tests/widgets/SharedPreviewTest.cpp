#include "AcrylicMaterial.h"
#include "Adoption.h"
#include "ButtonPixels.h"
#include "ButtonPreview.h"
#include "ButtonTokens.h"
#include "FillStyle.h"
#include "OutlineStyle.h"
#include "PreviewAppearance.h"
#include "PreviewTheme.h"

#include <QObject>
#include <variant>
#include <x76c/style/Color.h>
#include <x76c/style/ConsumerCheck.h>
#include <x76c/style/Diagnostic.h>
#include <x76c/style/Dimension.h>
#include <x76c/style/Duration.h>
#include <x76c/style/Result.h>
#include <x76c/style/ThemeChangeSet.h>
#include <x76c/style/ThemeContext.h>
#include <x76c/style/ThemeDefinition.h>
#include <x76c/style/ThemePreparation.h>
#include <x76c/style/ThemeSnapshot.h>
#include <x76c/style/ThemeState.h>
#include <x76c/style/ThemeStateChange.h>
#include <x76c/style/ThemeStateReconciliation.h>
#include <x76c/style/TokenId.h>
#include <x76c/style/TypeRegistry.h>

#include <QApplication>
#include <QColor>
#include <QCommonStyle>
#include <QCoreApplication>
#include <QEvent>
#include <QImage>
#include <QPalette>
#include <QPointer>
#include <QSize>
#include <QString>
#include <QStyle>
#include <QStyleOption>
#include <QUuid>
#include <QWidget>
#include <QtGlobal>
#include <utility>
#include <x76c/style/ThemeSubmissionResult.h>

#include <algorithm>
#include <memory>
#include <optional>
#include <vector>

namespace
{
using namespace x76c::style;
using namespace x76c::style::examples;
using namespace x76c::style::tests;

const TokenId WIDTH = X76C_TOKEN_ID("border.width");
const QColor PURPLE(128, 0, 128);

void checkAdopted(const Adoption &received, const QUuid &source, quint64 version, quint64 changes)
{
    CHECK(received.m_initialCount == 1 && received.m_changeCount == changes);
    CHECK(received.m_attempt.m_source == source && received.m_attempt.m_revision == version);
    CHECK(received.m_status == Adoption::Status::Adopted && received.m_active);
    CHECK(received.m_active->m_source == source && received.m_active->m_revision == version);
}

void checkPair(ButtonPreview &filled, ButtonPreview &outlined, const QColor &accent, const QColor &text = Qt::white)
{
    CHECK(filled.isEnabled() && outlined.isEnabled() && filled.size() == outlined.size());
    CHECK(filled.text() == outlined.text() && filled.font() == outlined.font());
    checkFill(filled, accent, text);
    checkOutline(outlined, accent, 2, text);
    CHECK(outlined.style()->pixelMetric(QStyle::PM_ButtonMargin, nullptr, &outlined) == 8);
}

ThemePreparationResult removeUpperWidth(std::optional<int> lowerWidth = {},
                                        ThemePreparationOptions options = previewOptions())
{
    const TokenId accent = X76C_TOKEN_ID("color.accent");
    std::vector<ThemeDefinition::Entry> entries = {
        {X76C_TOKEN_ID("color.text"), TokenDefinition::literal(QStringLiteral("#ffffff"))}};
    if (lowerWidth)
    {
        entries.emplace_back(WIDTH, TokenDefinition::literal(*lowerWidth));
    }
    const Result<ThemeDefinition> base = ThemeDefinition::create(entries);
    const Result<ThemeLayer> top = ThemeLayer::create(
        {{accent, TokenDefinition::literal(QStringLiteral("#00ff00"))}, {WIDTH, TokenDefinition::literal(2)}});
    ThemeLayer edited = top.value();
    const ThemePatch patch = ThemePatch::batch(
        {ThemePatch::set(accent, TokenDefinition::literal(QStringLiteral("#800080"))), ThemePatch::remove(WIDTH)});
    const Result<PatchChange> applied = patch.apply(&edited);
    CHECK(applied.value() == PatchChange::Changed && !edited.find(WIDTH));
    return ThemePreparation::prepare(base.value(), {edited}, {}, options);
}

void sharedPreview(PreviewAppearance &probe)
{
    const QPalette palette = QApplication::palette();
    CHECK(palette.color(QPalette::Active, QPalette::Highlight) == QColor(255, 165, 0));
    CHECK(palette.color(QPalette::Active, QPalette::Button) == QColor(128, 128, 128));
    const QUuid source = QUuid::createUuid();
    ThemeContext context(previewTheme(QStringLiteral("#0000ff"), 2));
    FillStyle fill(context, source);
    std::unique_ptr<OutlineStyle> outline = OutlineStyle::create(std::make_unique<QCommonStyle>());
    CHECK(outline);
    outline->bind(context, source);
    CHECK(outline->ready() && outline->adoption());
    checkAdopted(fill.adoption(), source, 0, 0);
    checkAdopted(*outline->adoption(), source, 0, 0);
    CHECK(!fill.adoption().m_previousRevision && !outline->adoption()->m_previousRevision);
    CHECK(fill.adoption().m_instance != outline->adoption()->m_instance);
    CHECK(fill.state() && fill.state()->appearance() == EffectiveAppearance::Light);
    CHECK(outline->state()->appearance() == EffectiveAppearance::Light);
    ButtonPreview filled(fill);
    ButtonPreview outlined(*outline);
    CHECK(context.revision() == 0);
    checkPair(filled, outlined, Qt::blue);
    probe.verify("initial");
    CHECK(QApplication::palette() == palette);

    const ThemeSubmissionResult submitted = context.submit(previewTheme(QStringLiteral("#00ff00"), 2));
    CHECK(submitted.status() == ThemeSubmissionResult::Status::Changed && submitted.confirmedRevision() == 1);
    checkAdopted(fill.adoption(), source, 1, 1);
    CHECK(fill.adoption().m_previousRevision == 0 && outline->adoption()->m_previousRevision == 0);
    checkAdopted(outline->adoption().value(), source, 1, 1);
    CHECK(fill.state()->appearance() == EffectiveAppearance::Light);
    CHECK(outline->state()->appearance() == EffectiveAppearance::Light);
    checkPair(filled, outlined, Qt::green);
    probe.verify("adopt");
    CHECK(QApplication::palette() == palette);

    const ThemePreparationResult purple = removeUpperWidth();
    CHECK(purple.succeeded() && purple.compatibility() == ContractCompatibility::Compatible);
    CHECK(purple.definition() && !purple.definition()->find(WIDTH));
    CHECK(!purple.snapshot()->contains(WIDTH));
    const ThemeSubmissionResult changed = context.submit(ThemeState(*purple.snapshot(), EffectiveAppearance::Light));
    CHECK(changed.status() == ThemeSubmissionResult::Status::Changed && changed.confirmedRevision() == 2);
    checkAdopted(fill.adoption(), source, 2, 2);
    const Adoption retained = outline->adoption().value();
    CHECK(fill.adoption().m_previousRevision == 1 && retained.m_previousRevision == 1);
    CHECK(retained.m_initialCount == 1 && retained.m_changeCount == 2);
    CHECK(retained.m_attempt.m_source == source && retained.m_attempt.m_revision == 2);
    CHECK(retained.m_status == Adoption::Status::Retained && retained.m_active);
    CHECK(retained.m_active->m_source == source && retained.m_active->m_revision == 1);
    CHECK(retained.m_diagnostics.size() == 1);
    const std::optional<ConsumerDiagnostics::MissingValueDetails> missing =
        ConsumerDiagnostics::missingValueDetails(retained.m_diagnostics.front());
    CHECK(missing && missing->m_token == WIDTH && missing->m_expected == previewType(QStringLiteral("Dimension")));
    checkFill(filled, PURPLE, Qt::white);
    checkOutline(outlined, Qt::green, 2, Qt::white);
    CHECK(outline->pixelMetric(QStyle::PM_ButtonMargin, nullptr, &outlined) == 8);
    CHECK(context.revision() == 2 && QApplication::palette() == palette);
    probe.verify("reject");

    ThemeStateChangePtr recovery;
    QObject observer;
    QObject::connect(&context,
                     &ThemeContext::sig_stateChanged,
                     &observer,
                     [&recovery](ThemeStateChangePtr change) { recovery = change; });
    const ThemeSubmissionResult restored = context.submit(previewTheme(QStringLiteral("#800080"), 4));
    CHECK(restored.status() == ThemeSubmissionResult::Status::Changed && restored.confirmedRevision() == 3);
    CHECK(recovery && recovery->previousRevision() == 2 && recovery->currentRevision() == 3);
    CHECK(!recovery->appearanceChanged() && recovery->changes().entries().size() == 1);
    CHECK(recovery->changes().kind(WIDTH) == ThemeChangeSet::Kind::Added);
    checkAdopted(fill.adoption(), source, 3, 3);
    checkAdopted(outline->adoption().value(), source, 3, 3);
    CHECK(fill.adoption().m_previousRevision == 2 && outline->adoption()->m_previousRevision == 2);
    CHECK(outline->adoption()->m_diagnostics.isEmpty());
    CHECK(outline->state() && outline->state()->appearance() == EffectiveAppearance::Light);
    const ThemeSnapshot active = outline->state()->snapshot();
    const std::optional<DesignValue> ink = active.designValue(X76C_TOKEN_ID("color.accent"));
    const Result<Color> expected = Color::from8Bit({128, 0, 128});
    CHECK(ink && ink->asColor() == expected.value());
    const std::optional<DesignValue> width = active.designValue(WIDTH);
    CHECK(width && width->asDimension() && width->asDimension().value().pixels() == 4);
    checkFill(filled, PURPLE, Qt::white);
    checkOutline(outlined, PURPLE, 4, Qt::white);
    CHECK(outline->pixelMetric(QStyle::PM_ButtonMargin, nullptr, &outlined) == 10);
    CHECK(context.revision() == 3 && QApplication::palette() == palette);
    probe.verify("recover");
    fill.unbind();
    probe.verify("cancel-fill");
    outline->unbind();
    probe.verify("cancel-outline");
}

/** @brief 每次从独立的蓝色状态提交到绿色，避免对照改变路径 C 的版本序列。 */
struct GreenPair final
{
    GreenPair()
    {
        CHECK(m_outline);
        m_outline->bind(m_context, m_source);
        CHECK(m_context.submit(previewTheme(QStringLiteral("#00ff00"), 2)).confirmedRevision() == 1);
        checkAdopted(m_fill.adoption(), m_source, 1, 1);
        checkAdopted(m_outline->adoption().value(), m_source, 1, 1);
    }

    const QUuid m_source = QUuid::createUuid();
    ThemeContext m_context{previewTheme(QStringLiteral("#0000ff"), 2)};
    FillStyle m_fill{m_context, m_source};
    std::unique_ptr<OutlineStyle> m_outline = OutlineStyle::create(std::make_unique<QCommonStyle>());
};

void highlightOnly()
{
    const QPalette original = QApplication::palette();
    CHECK(original.color(QPalette::Active, QPalette::Highlight) == QColor(255, 165, 0));
    GreenPair pair;
    ButtonPreview filled(pair.m_fill);
    ButtonPreview outlined(*pair.m_outline);
    checkPair(filled, outlined, Qt::green);
    QPalette red = original;
    red.setColor(QPalette::Active, QPalette::Highlight, Qt::red);
    QApplication::setPalette(red);
    checkPair(filled, outlined, Qt::green);
    CHECK(QApplication::palette() == red);
    CHECK(QApplication::palette().color(QPalette::Active, QPalette::Highlight) == Qt::red);
    CHECK(pair.m_context.revision() == 1);
    checkAdopted(pair.m_fill.adoption(), pair.m_source, 1, 1);
    checkAdopted(*pair.m_outline->adoption(), pair.m_source, 1, 1);
    QApplication::setPalette(original);
    CHECK(QApplication::palette() == original);
}

void textOnly()
{
    const QPalette original = QApplication::palette();
    CHECK(original.color(QPalette::Active, QPalette::ButtonText) == Qt::black);
    GreenPair pair;
    ButtonPreview filled(pair.m_fill);
    ButtonPreview outlined(*pair.m_outline);
    checkPair(filled, outlined, Qt::green);
    const ThemeState cyanText = previewTheme(QStringLiteral("#00ff00"), 2, QStringLiteral("#00ffff"));
    CHECK(pair.m_context.submit(cyanText).confirmedRevision() == 2);
    checkAdopted(pair.m_fill.adoption(), pair.m_source, 2, 2);
    checkAdopted(*pair.m_outline->adoption(), pair.m_source, 2, 2);
    checkPair(filled, outlined, Qt::green, Qt::cyan);
    CHECK(QApplication::palette() == original);
}

void lowerWidthRemains()
{
    GreenPair pair;
    const ThemePreparationResult purple = removeUpperWidth(4);
    CHECK(purple.succeeded() && purple.definition() && purple.definition()->find(WIDTH));
    const std::optional<DesignValue> width = purple.snapshot()->designValue(WIDTH);
    CHECK(width && width->asDimension());
    CHECK(width->asDimension().value().pixels() == 4);
    CHECK(pair.m_context.submit(ThemeState(*purple.snapshot(), EffectiveAppearance::Light)).confirmedRevision() == 2);
    const Adoption adopted = pair.m_outline->adoption().value();
    checkAdopted(adopted, pair.m_source, 2, 2);
    CHECK(adopted.m_diagnostics.isEmpty());
    ButtonPreview outlined(*pair.m_outline);
    checkOutline(outlined, PURPLE, 4, Qt::white);
    CHECK(pair.m_outline->pixelMetric(QStyle::PM_ButtonMargin, nullptr, &outlined) == 10);
}

void checkCallerMissingWidth(const ThemePreparationResult &result)
{
    CHECK(!result.succeeded() && !result.snapshot());
    CHECK(result.compatibility() == ContractCompatibility::Compatible);
    CHECK(result.diagnostics().size() == 1);
    CHECK(ThemeDiagnostics::missingRequiredTokenDetails(result.diagnostics().front()) == WIDTH);
}

void preparationStopsBeforeSubmission()
{
    GreenPair pair;
    ThemePreparationOptions requested = previewOptions();
    requested.m_requiredTokens.insert(WIDTH);
    const ThemePreparationResult absent = removeUpperWidth(std::nullopt, requested);
    checkCallerMissingWidth(absent);
    const TypeId duration = previewType(QStringLiteral("Duration"));
    const ThemePreparationResult conflict = ThemePreparation::prepareDeclarations(
        {{X76C_TOKEN_ID("color.accent"), TokenDefinition::literal(QStringLiteral("#800080"))},
         {X76C_TOKEN_ID("color.text"), TokenDefinition::literal(QStringLiteral("#ffffff"))},
         {WIDTH, TokenDefinition::literal(4, duration)}},
        {},
        {},
        previewOptions());
    CHECK(!conflict.succeeded() && !conflict.snapshot());
    CHECK(conflict.compatibility() == ContractCompatibility::Incompatible);
    CHECK(conflict.diagnostics().size() == 1);
    const std::optional<ThemeDiagnostics::ContractTypeConflictDetails> problem =
        ThemeDiagnostics::contractTypeConflictDetails(conflict.diagnostics().front());
    CHECK(problem && problem->m_tokenId == WIDTH && problem->m_declared == duration);
    CHECK(problem->m_expected == previewType(QStringLiteral("Dimension")));

    CHECK(pair.m_context.revision() == 1);
    checkAdopted(pair.m_fill.adoption(), pair.m_source, 1, 1);
    checkAdopted(pair.m_outline->adoption().value(), pair.m_source, 1, 1);
}

std::optional<ThemeSnapshot> adoptIfSatisfied(const ThemeSnapshot &snapshot,
                                              const std::vector<ConsumerRequirement> &requirements)
{
    const ConsumerCheck local = ConsumerCheck::evaluate(snapshot, requirements);
    if (!local.satisfied())
    {
        return std::nullopt;
    }
    return snapshot;
}

// REQ-05、13 的原始标识是 accent，不附加路径 C 的文字色要求。
void oneAccentContract()
{
    const TokenId accent = X76C_TOKEN_ID("accent");
    const TypeId color = previewType(QStringLiteral("Color"));
    const TypeId dimension = previewType(QStringLiteral("Dimension"));
    ThemePreparationOptions options;
    options.m_contract.emplace().m_items = {{accent, {color, true}}, {WIDTH, {dimension, false}}};
    const Result<ThemeDefinition> theme =
        ThemeDefinition::create({{accent, TokenDefinition::literal(QStringLiteral("#0000ff"))}});
    options.m_requiredTokens.insert(WIDTH);
    checkCallerMissingWidth(ThemePreparation::prepare(theme.value(), {}, {}, options));
    options.m_requiredTokens.clear();
    const ThemePreparationResult prepared = ThemePreparation::prepare(theme.value(), {}, {}, options);
    CHECK(prepared.succeeded() && prepared.compatibility() == ContractCompatibility::Compatible);
    const ThemeSnapshot snapshot = *prepared.snapshot();
    CHECK(snapshot.contains(accent) && !snapshot.contains(WIDTH) && !snapshot.contains(X76C_TOKEN_ID("color.text")));
    const TypeRegistry registry;
    const Result<DesignType> ink = registry.find(color);
    const Result<DesignType> stroke = registry.find(dimension);
    const ConsumerRequirement usesAccent{accent, ink.value()};
    const std::optional<ThemeSnapshot> accentOnly = adoptIfSatisfied(snapshot, {usesAccent});
    CHECK(accentOnly);
    const std::optional<ThemeSnapshot> accentWithWidth =
        adoptIfSatisfied(snapshot, {usesAccent, {WIDTH, stroke.value()}});
    CHECK(!accentWithWidth);
    const Result<Color> blue = Color::from8Bit({0, 0, 255});
    const std::optional<DesignValue> value = accentOnly->designValue(accent);
    CHECK(value && value->asColor() == blue.value());
}

std::unique_ptr<OutlineStyle> joinAtMissingWidth(GreenPair &pair)
{
    const ThemeState purple = previewTheme(QStringLiteral("#800080"), std::nullopt);
    CHECK(pair.m_context.submit(purple).confirmedRevision() == 2);
    std::unique_ptr<OutlineStyle> candidate = OutlineStyle::create(std::make_unique<QCommonStyle>());
    CHECK(candidate);
    candidate->bind(pair.m_context, pair.m_source);
    CHECK(candidate->bound() && candidate->adoption() && !candidate->state() && !candidate->ready());
    CHECK(candidate->subscriptionCallbackCount() == 1);
    const Adoption fresh = candidate->adoption().value();
    CHECK(fresh.m_status == Adoption::Status::Unavailable && !fresh.m_active);
    CHECK(fresh.m_initialCount == 1 && !fresh.m_previousRevision && fresh.m_changeCount == 0);
    CHECK(fresh.m_attempt.m_source == pair.m_source && fresh.m_attempt.m_revision == 2);
    CHECK(pair.m_outline->adoption() && pair.m_outline->ready());
    const Adoption retained = pair.m_outline->adoption().value();
    CHECK(retained.m_instance != fresh.m_instance && retained.m_status == Adoption::Status::Retained);
    CHECK(retained.m_attempt.m_source == pair.m_source && retained.m_attempt.m_revision == 2);
    CHECK(retained.m_active && retained.m_active->m_revision == 1 && retained.m_active->m_source == pair.m_source);
    CHECK(retained.m_initialCount == 1 && retained.m_changeCount == 2);
    CHECK(candidate->lastDelivery() && pair.m_outline->lastDelivery());
    CHECK(ThemeChangeSet::compare(candidate->lastDelivery()->snapshot(), pair.m_outline->lastDelivery()->snapshot())
              .isEmpty());
    CHECK(pair.m_context.revision() == 2);
    checkAdopted(pair.m_fill.adoption(), pair.m_source, 2, 2);
    ButtonPreview filled(pair.m_fill);
    ButtonPreview outlined(*pair.m_outline);
    checkFill(filled, PURPLE, Qt::white);
    checkOutline(outlined, Qt::green, 2, Qt::white);
    CHECK(outlined.style()->pixelMetric(QStyle::PM_ButtonMargin, nullptr, &outlined) == 8);
    return candidate;
}

void checkOriginalPairAtThree(const GreenPair &pair)
{
    checkAdopted(pair.m_fill.adoption(), pair.m_source, 3, 3);
    CHECK(pair.m_outline->adoption());
    checkAdopted(pair.m_outline->adoption().value(), pair.m_source, 3, 3);
}

void abandonCandidate()
{
    GreenPair pair;
    std::unique_ptr<OutlineStyle> candidate = joinAtMissingWidth(pair);
    QPointer<QStyle> base = candidate->baseStyle();
    // 先放弃候选，暂时保留对象，区分主动取消与接收者销毁。
    candidate->unbind();
    CHECK(!candidate->bound() && base);
    CHECK(pair.m_context.submit(previewTheme(QStringLiteral("#800080"), 4)).confirmedRevision() == 3);
    QCoreApplication::sendPostedEvents(nullptr, QEvent::MetaCall);
    CHECK(candidate->adoption() && !candidate->ready() && !candidate->state());
    CHECK(candidate->subscriptionCallbackCount() == 1);
    const Adoption abandoned = candidate->adoption().value();
    CHECK(abandoned.m_initialCount == 1 && abandoned.m_changeCount == 0 && !abandoned.m_active);
    CHECK(abandoned.m_attempt.m_revision == 2 && abandoned.m_status == Adoption::Status::Unavailable);
    candidate.reset();
    CHECK(!base);
    checkOriginalPairAtThree(pair);
    ButtonPreview filled(pair.m_fill);
    ButtonPreview outlined(*pair.m_outline);
    checkFill(filled, PURPLE, Qt::white);
    checkOutline(outlined, PURPLE, 4, Qt::white);
    CHECK(outlined.style()->pixelMetric(QStyle::PM_ButtonMargin, nullptr, &outlined) == 10);
}

void retainCandidateAfterHostChoice()
{
    GreenPair pair;
    std::unique_ptr<OutlineStyle> candidate = joinAtMissingWidth(pair);
    CHECK(candidate->adoption());
    const QUuid instance = candidate->adoption()->m_instance;
    QPointer<QStyle> selected = new QCommonStyle;
    QApplication::setStyle(selected);
    CHECK(selected && QApplication::style() == selected);
    ThemeStateChangePtr notification;
    QObject observer;
    QObject::connect(&pair.m_context,
                     &ThemeContext::sig_stateChanged,
                     &observer,
                     [&notification](ThemeStateChangePtr change) { notification = change; });
    const ThemeState complete = previewTheme(QStringLiteral("#800080"), 4);
    CHECK(pair.m_context.submit(complete).confirmedRevision() == 3);
    CHECK(notification && notification->previousRevision() == 2 && notification->currentRevision() == 3);
    CHECK(!notification->appearanceChanged() && notification->changes().entries().size() == 1);
    CHECK(notification->changes().kind(WIDTH) == ThemeChangeSet::Kind::Added);
    CHECK(candidate->bound() && candidate->ready() && candidate->adoption());
    CHECK(candidate->subscriptionCallbackCount() == 2);
    const Adoption first = candidate->adoption().value();
    checkAdopted(first, pair.m_source, 3, 1);
    CHECK(first.m_instance == instance && first.m_previousRevision == 2 && first.m_diagnostics.isEmpty());
    CHECK(candidate->state() && candidate->state()->appearance() == EffectiveAppearance::Light);
    CHECK(ThemeChangeSet::compare(complete.snapshot(), candidate->state()->snapshot()).isEmpty());
    CHECK(selected && selected == QApplication::style());
    ButtonPreview preview(*candidate);
    checkOutline(preview, PURPLE, 4, Qt::white);
    CHECK(preview.style()->pixelMetric(QStyle::PM_ButtonMargin, nullptr, &preview) == 10);
    CHECK(pair.m_context.revision() == 3 && selected && selected == QApplication::style());
    checkOriginalPairAtThree(pair);
}

void checkRetainedGreen(const GreenPair &pair, const Adoption &report)
{
    CHECK(report.m_status == Adoption::Status::Retained && report.m_active);
    CHECK(report.m_active->m_source == pair.m_source && report.m_active->m_revision == 1);
    CHECK(report.m_attempt.m_source == pair.m_source && report.m_attempt.m_revision == 2);
    CHECK(report.m_previousRevision == 1 && report.m_initialCount == 1 && report.m_changeCount == 2);
    ButtonPreview outlined(*pair.m_outline);
    checkOutline(outlined, Qt::green, 2, Qt::white);
    CHECK(outlined.style()->pixelMetric(QStyle::PM_ButtonMargin, nullptr, &outlined) == 8);
}

enum class TextInput
{
    White,
    Missing
};

ThemeSnapshot submitWithoutContract(GreenPair &pair, const TokenDefinition &width, TextInput text = TextInput::White)
{
    const TypeId color = previewType(QStringLiteral("Color"));
    std::vector<ThemeDefinition::Entry> entries = {
        {X76C_TOKEN_ID("color.accent"), TokenDefinition::literal(QStringLiteral("#800080"), color)}, {WIDTH, width}};
    if (text == TextInput::White)
    {
        entries.emplace_back(X76C_TOKEN_ID("color.text"), TokenDefinition::literal(QStringLiteral("#ffffff"), color));
    }
    const ThemePreparationResult prepared = ThemePreparation::prepareDeclarations(entries);
    CHECK(prepared.succeeded() && prepared.compatibility() == ContractCompatibility::NotProvided &&
          prepared.snapshot());
    const ThemeSnapshot snapshot = prepared.snapshot().value();
    const ThemeSubmissionResult submitted = pair.m_context.submit(ThemeState(snapshot, EffectiveAppearance::Light));
    CHECK(submitted.status() == ThemeSubmissionResult::Status::Changed && submitted.confirmedRevision() == 2);
    const ThemeSnapshot active = pair.m_context.state().snapshot();
    CHECK(ThemeChangeSet::compare(snapshot, active).isEmpty());
    const Result<DesignType> dimension = TypeRegistry{}.find(previewType(QStringLiteral("Dimension")));
    CHECK(dimension.hasValue());
    CHECK(std::holds_alternative<ThemeSnapshot::TypeMismatch>(active.lookupDesign(WIDTH, dimension.value())));
    return active;
}

void durationIsNotAWidth()
{
    GreenPair pair;
    const TypeId duration = previewType(QStringLiteral("Duration"));
    const ThemeSnapshot snapshot = submitWithoutContract(pair, TokenDefinition::literal(4, duration));
    CHECK(pair.m_outline->adoption());
    const Adoption refused = pair.m_outline->adoption().value();
    checkRetainedGreen(pair, refused);
    CHECK(!refused.m_diagnostics.isEmpty());
    for (const Diagnostic &problem : refused.m_diagnostics)
    {
        const std::optional<ConsumerDiagnostics::TypeMismatchDetails> wrong =
            ConsumerDiagnostics::typeMismatchDetails(problem);
        CHECK(wrong && wrong->m_token == WIDTH && wrong->m_expected == previewType(QStringLiteral("Dimension")));
        CHECK(std::get<TypeId>(wrong->m_actual) == duration);
    }
    const std::optional<DesignValue> width = snapshot.designValue(WIDTH);
    CHECK(width && width->asDuration() && width->asDuration()->milliseconds() == 4);
    CHECK(!width->asDimension() && !snapshot.nativeValue<int>(WIDTH));
    checkAdopted(pair.m_fill.adoption(), pair.m_source, 2, 2);
    ButtonPreview filled(pair.m_fill);
    checkFill(filled, PURPLE, Qt::white);
}

void nativeIntegerIsNotAWidth()
{
    GreenPair pair;
    const ThemeSnapshot snapshot = submitWithoutContract(pair, TokenDefinition::literal(4));
    CHECK(pair.m_outline->adoption());
    const Adoption refused = pair.m_outline->adoption().value();
    checkRetainedGreen(pair, refused);
    CHECK(!refused.m_diagnostics.isEmpty());
    for (const Diagnostic &problem : refused.m_diagnostics)
    {
        const std::optional<ConsumerDiagnostics::TypeMismatchDetails> wrong =
            ConsumerDiagnostics::typeMismatchDetails(problem);
        CHECK(wrong && wrong->m_token == WIDTH && wrong->m_expected == previewType(QStringLiteral("Dimension")));
        CHECK(std::get<ConsumerDiagnostics::NativeType>(wrong->m_actual) == ConsumerDiagnostics::NativeType::Int);
    }
    CHECK(snapshot.nativeValue<int>(WIDTH) == 4 && !snapshot.designValue(WIDTH));
    checkAdopted(pair.m_fill.adoption(), pair.m_source, 2, 2);
    CHECK(pair.m_fill.state() && pair.m_fill.state()->snapshot().nativeValue<int>(WIDTH) == 4);
    ButtonPreview filled(pair.m_fill);
    checkFill(filled, PURPLE, Qt::white);
}

void missingTextAndWrongWidth()
{
    GreenPair pair;
    CHECK(pair.m_outline->adoption());
    const QUuid instance = pair.m_outline->adoption()->m_instance;
    const TypeId duration = previewType(QStringLiteral("Duration"));
    const ThemeSnapshot snapshot =
        submitWithoutContract(pair, TokenDefinition::literal(4, duration), TextInput::Missing);
    CHECK(pair.m_outline->adoption());
    const Adoption refused = pair.m_outline->adoption().value();
    CHECK(!instance.isNull() && refused.m_instance == instance && instance != pair.m_fill.adoption().m_instance);
    checkRetainedGreen(pair, refused);
    bool missingText = false;
    bool wrongWidth = false;
    for (const Diagnostic &problem : refused.m_diagnostics)
    {
        if (problem.id() == ConsumerDiagnostics::missingValue())
        {
            const std::optional<ConsumerDiagnostics::MissingValueDetails> missing =
                ConsumerDiagnostics::missingValueDetails(problem);
            CHECK(missing && missing->m_token == X76C_TOKEN_ID("color.text") &&
                  missing->m_expected == previewType(QStringLiteral("Color")));
            missingText = true;
        }
        else
        {
            const std::optional<ConsumerDiagnostics::TypeMismatchDetails> wrong =
                ConsumerDiagnostics::typeMismatchDetails(problem);
            CHECK(wrong && wrong->m_token == WIDTH && wrong->m_expected == previewType(QStringLiteral("Dimension")));
            CHECK(std::get<TypeId>(wrong->m_actual) == duration);
            wrongWidth = true;
        }
    }
    CHECK(missingText && wrongWidth);
    const Adoption fill = pair.m_fill.adoption();
    CHECK(fill.m_status == Adoption::Status::Retained && fill.m_active && fill.m_active->m_revision == 1);
    CHECK(fill.m_attempt.m_source == pair.m_source && fill.m_attempt.m_revision == 2 && !fill.m_diagnostics.isEmpty());
    for (const Diagnostic &problem : fill.m_diagnostics)
    {
        const std::optional<ConsumerDiagnostics::MissingValueDetails> missing =
            ConsumerDiagnostics::missingValueDetails(problem);
        CHECK(missing && missing->m_token == X76C_TOKEN_ID("color.text") &&
              missing->m_expected == previewType(QStringLiteral("Color")));
    }
    ButtonPreview filled(pair.m_fill);
    checkFill(filled, Qt::green, Qt::white);
    const ThemeSnapshot reader = pair.m_context.state().snapshot();
    CHECK(pair.m_context.revision() == 2 && ThemeChangeSet::compare(snapshot, reader).isEmpty());
    CHECK(!reader.contains(X76C_TOKEN_ID("color.text")));
    const std::optional<DesignValue> width = reader.designValue(WIDTH);
    CHECK(width && width->asDuration() && width->asDuration()->milliseconds() == 4);
    const std::optional<DesignValue> accent = reader.designValue(X76C_TOKEN_ID("color.accent"));
    const Result<Color> purple = Color::from8Bit({128, 0, 128});
    CHECK(accent && accent->asColor() == purple.value());
}

void advanceToFive(ThemeContext &context, const ThemeState &target)
{
    for (quint64 i = 1; i < 5; ++i)
    {
        const ThemeState step = previewTheme(QStringLiteral("#0000ff"), int(i + 2));
        CHECK(context.submit(step).confirmedRevision() == i);
    }
    CHECK(context.submit(target).confirmedRevision() == 5);
}

ThemeState darkPurple(std::optional<int> width)
{
    const ThemeState light = previewTheme(QStringLiteral("#800080"), width);
    return ThemeState(light.snapshot(), EffectiveAppearance::Dark);
}

void checkRefusedSix(const Adoption &report, const QUuid &source, const QUuid &instance)
{
    CHECK(report.m_status == Adoption::Status::Retained && report.m_instance == instance);
    CHECK(report.m_initialCount == 1 && report.m_changeCount == 1 && report.m_previousRevision == 5);
    CHECK(report.m_attempt.m_source == source && report.m_attempt.m_revision == 6);
    CHECK(report.m_active && report.m_active->m_source == source && report.m_active->m_revision == 5);
    CHECK(report.m_diagnostics.size() == 1);
    const std::optional<ConsumerDiagnostics::MissingValueDetails> problem =
        ConsumerDiagnostics::missingValueDetails(report.m_diagnostics.front());
    CHECK(problem && problem->m_token == WIDTH && problem->m_expected == previewType(QStringLiteral("Dimension")));
}

void checkHighlight(ButtonPreview &button, const QColor &color)
{
    const QImage pixels = button.capture();
    const QColor sample = pixels.pixelColor(pixels.width() / 2, qRound(7 * pixels.devicePixelRatio()));
    qInfo("outline highlight=%s", qPrintable(sample.name()));
    CHECK(sample == color);
}

void retainedPresentation()
{
    ThemeContext context(previewTheme(QStringLiteral("#0000ff"), 2));
    const QUuid source = QUuid::createUuid();
    advanceToFive(context, previewTheme(QStringLiteral("#00ff00"), 2, QStringLiteral("#000000")));
    FillStyle fill(context, source);
    std::unique_ptr<OutlineStyle> outline = OutlineStyle::create(std::make_unique<QCommonStyle>());
    CHECK(outline);
    outline->bind(context, source);
    CHECK(outline->ready() && outline->adoption());
    const QUuid instance = outline->adoption()->m_instance;
    ButtonPreview filled(fill);
    ButtonPreview outlined(*outline);
    checkPair(filled, outlined, Qt::green, Qt::black);
    const QColor interior(128, 128, 128);
    checkHighlight(outlined, interior);
    const ThemeSubmissionResult submission = context.submit(darkPurple(std::nullopt));
    CHECK(submission.status() == ThemeSubmissionResult::Status::Changed && submission.confirmedRevision() == 6);
    CHECK(context.revision() == 6 && context.state().appearance() == EffectiveAppearance::Dark);
    CHECK(fill.adoption().m_previousRevision == 5 && fill.state() &&
          fill.state()->appearance() == EffectiveAppearance::Dark);
    checkAdopted(fill.adoption(), source, 6, 1);
    CHECK(outline->adoption());
    const Adoption history = *outline->adoption();
    checkRefusedSix(history, source, instance);
    CHECK(outline->state() && outline->state()->appearance() == EffectiveAppearance::Light);
    checkFill(filled, PURPLE, Qt::white);
    checkOutline(outlined, Qt::green, 2, Qt::black);
    CHECK(outline->pixelMetric(QStyle::PM_ButtonMargin) == 8);
    checkHighlight(outlined, interior);
    CHECK(context.submit(darkPurple(4)).confirmedRevision() == 7);
    CHECK(outline->adoption() && outline->adoption()->m_instance == instance);
    checkAdopted(*outline->adoption(), source, 7, 2);
    CHECK(outline->state() && outline->state()->appearance() == EffectiveAppearance::Dark);
    checkOutline(outlined, PURPLE, 4, Qt::white);
    CHECK(outline->pixelMetric(QStyle::PM_ButtonMargin) == 10);
    checkHighlight(outlined, Qt::white);
    checkRefusedSix(history, source, instance);
}

void bothReject()
{
    ThemeContext context(previewTheme(QStringLiteral("#0000ff"), 2));
    advanceToFive(context, previewTheme(QStringLiteral("#00ff00"), 2, QStringLiteral("#000000")));
    const QUuid source = QUuid::createUuid();
    std::unique_ptr<OutlineStyle> first = OutlineStyle::create(std::make_unique<QCommonStyle>());
    std::unique_ptr<OutlineStyle> second = OutlineStyle::create(std::make_unique<QCommonStyle>());
    CHECK(first && second);
    first->bind(context, source);
    second->bind(context, source, OutlineStyle::Delivery::Queued);
    QCoreApplication::sendPostedEvents(nullptr, QEvent::MetaCall);
    CHECK(first->ready() && second->ready() && first->adoption() && second->adoption());
    const QUuid left = first->adoption()->m_instance;
    const QUuid right = second->adoption()->m_instance;
    CHECK(left != right);
    const ThemeState six = darkPurple(std::nullopt);
    const ThemeSubmissionResult result = context.submit(six);
    CHECK(result.status() == ThemeSubmissionResult::Status::Changed && result.confirmedRevision() == 6);
    CHECK(context.revision() == 6 && context.state().appearance() == EffectiveAppearance::Dark);
    CHECK(first->adoption() && second->adoption());
    checkRefusedSix(*first->adoption(), source, left);
    checkAdopted(*second->adoption(), source, 5, 0);
    QCoreApplication::sendPostedEvents(nullptr, QEvent::MetaCall);
    CHECK(first->adoption() && second->adoption());
    checkRefusedSix(*first->adoption(), source, left);
    checkRefusedSix(*second->adoption(), source, right);
    CHECK(context.revision() == 6 && context.state().appearance() == EffectiveAppearance::Dark);
    CHECK(ThemeChangeSet::compare(context.state().snapshot(), six.snapshot()).isEmpty());
}

const TokenId MATERIAL = X76C_TOKEN_ID("window.material");

ThemeState materialTheme(const TypeRegistry &registry, int noise)
{
    const Result<Dimension> radius = Dimension::fromPixels(8);
    const Result<Color> tint = Color::from8Bit({0, 0, 255});
    const AcrylicInput material{radius.value(), tint.value(), noise};
    const ThemePreparationResult result = ThemePreparation::prepareDeclarations(
        {{X76C_TOKEN_ID("color.accent"), TokenDefinition::literal(QStringLiteral("#00ff00"))},
         {X76C_TOKEN_ID("color.text"), TokenDefinition::literal(QStringLiteral("#000000"))},
         {WIDTH, TokenDefinition::literal(2)},
         {MATERIAL, TokenDefinition::literal(material, acrylicId())}},
        {},
        registry,
        previewOptions());
    CHECK(result.succeeded() && result.snapshot());
    return ThemeState(*result.snapshot(), EffectiveAppearance::Light);
}

void checkMaterial(const std::optional<ThemeState> &state, const DesignType &type, int noise)
{
    CHECK(state);
    const std::optional<DesignValue> value = state->snapshot().designValue(MATERIAL);
    CHECK(value);
    const std::optional<AcrylicMaterial> material = value->asCustom<AcrylicMaterial>(type);
    CHECK(material && material->m_noise == noise && material->m_radius.pixels() == 8);
}

/** @brief 用同一来源绑定两个独立实例，另行记录上下文实际发出的最近一份通知。 */
struct PreviewConsumers final
{
    explicit PreviewConsumers(ThemeContext &context, const ButtonTokens &tokens = {})
        : m_fill(context, m_source, tokens), m_outline(OutlineStyle::create(std::make_unique<QCommonStyle>(), tokens))
    {
        CHECK(m_outline);
        m_outline->bind(context, m_source);
        initConnections(context);
    }

    void initConnections(ThemeContext &context)
    {
        QObject::connect(&context,
                         &ThemeContext::sig_stateChanged,
                         &m_receiver,
                         [this](ThemeStateChangePtr received) { m_change = received; });
    }

    void checkActive(quint64 revision, quint64 changes) const
    {
        CHECK(m_fill.state() && m_outline->state() && m_outline->adoption());
        checkAdopted(m_fill.adoption(), m_source, revision, changes);
        checkAdopted(*m_outline->adoption(), m_source, revision, changes);
    }

    const QUuid m_source = QUuid::createUuid();
    FillStyle m_fill;
    std::unique_ptr<OutlineStyle> m_outline;
    ThemeStateChangePtr m_change;
    QObject m_receiver;
};

void unrelatedMaterial()
{
    const Result<DesignType> type = acrylicType();
    CHECK(type.hasValue());
    TypeRegistryBuilder builder;
    CHECK(builder.registerType(type.value()).hasValue());
    const TypeRegistry registry = builder.build();
    const ThemeState initial = materialTheme(registry, 3);
    const ThemeState changed = materialTheme(registry, 9);
    const ThemeChangeSet delta = ThemeChangeSet::compare(initial.snapshot(), changed.snapshot());
    CHECK(delta.entries().size() == 1 && delta.kind(MATERIAL) == ThemeChangeSet::Kind::Modified);
    ThemeContext context(initial);
    const QUuid source = QUuid::createUuid();
    FillStyle fill(context, source);
    std::unique_ptr<OutlineStyle> outline = OutlineStyle::create(std::make_unique<QCommonStyle>());
    CHECK(outline);
    outline->bind(context, source);
    checkMaterial(fill.state(), type.value(), 3);
    checkMaterial(outline->state(), type.value(), 3);
    CHECK(context.submit(changed).confirmedRevision() == 1);
    checkAdopted(fill.adoption(), source, 1, 1);
    CHECK(outline->adoption());
    checkAdopted(*outline->adoption(), source, 1, 1);
    checkMaterial(fill.state(), type.value(), 9);
    checkMaterial(outline->state(), type.value(), 9);
    ButtonPreview filled(fill);
    ButtonPreview outlined(*outline);
    checkPair(filled, outlined, Qt::green, Qt::black);
}

const TokenId ANIMATION = X76C_TOKEN_ID("animation.duration");

void checkDuration(const std::optional<ThemeState> &state, int milliseconds)
{
    CHECK(state && state->appearance() == EffectiveAppearance::Light);
    const std::optional<DesignValue> value = state->snapshot().designValue(ANIMATION);
    CHECK(value && value->asDuration() && value->asDuration()->milliseconds() == milliseconds);
}

ThemeState timedTheme(int milliseconds, const QString &accent = QStringLiteral("#00ff00"), std::optional<int> width = 2)
{
    std::vector<ThemeDefinition::Entry> entries = {
        {X76C_TOKEN_ID("color.accent"), TokenDefinition::literal(accent)},
        {X76C_TOKEN_ID("color.text"), TokenDefinition::literal(QStringLiteral("#000000"))},
        {ANIMATION, TokenDefinition::literal(milliseconds, previewType(QStringLiteral("Duration")))}};
    if (width)
    {
        entries.emplace_back(WIDTH, TokenDefinition::literal(*width));
    }
    const ThemePreparationResult result = ThemePreparation::prepareDeclarations(entries, {}, {}, previewOptions());
    CHECK(result.succeeded() && result.snapshot());
    return ThemeState(*result.snapshot(), EffectiveAppearance::Light);
}

void durationOnly()
{
    const ThemeState five = timedTheme(120);
    const ThemeState six = timedTheme(180);
    const ThemeChangeSet delta = ThemeChangeSet::compare(five.snapshot(), six.snapshot());
    CHECK(delta.entries().size() == 1 && delta.kind(ANIMATION) == ThemeChangeSet::Kind::Modified);
    ThemeContext context(previewTheme(QStringLiteral("#0000ff"), 2));
    advanceToFive(context, five);
    const QUuid source = QUuid::createUuid();
    FillStyle fill(context, source);
    std::unique_ptr<OutlineStyle> outline = OutlineStyle::create(std::make_unique<QCommonStyle>());
    CHECK(outline);
    outline->bind(context, source);
    checkDuration(fill.state(), 120);
    checkDuration(outline->state(), 120);
    ButtonPreview filled(fill);
    ButtonPreview outlined(*outline);
    checkPair(filled, outlined, Qt::green, Qt::black);
    CHECK(context.submit(six).confirmedRevision() == 6);
    CHECK(outline->adoption());
    checkAdopted(fill.adoption(), source, 6, 1);
    checkAdopted(*outline->adoption(), source, 6, 1);
    checkDuration(fill.state(), 180);
    checkDuration(outline->state(), 180);

    // 不在 6 与 7 之间触发抓图或处理事件，差异起点只取各实例实际采用的版本。
    const Adoption fillAtSix = fill.adoption();
    const Adoption outlineAtSix = *outline->adoption();
    ThemeStateChangePtr change;
    QObject receiver;
    QObject::connect(&context,
                     &ThemeContext::sig_stateChanged,
                     &receiver,
                     [&change](ThemeStateChangePtr received) { change = received; });
    CHECK(context.submit(timedTheme(180, QStringLiteral("#800080"))).confirmedRevision() == 7);
    CHECK(change && change->previousRevision() == 6 && change->currentRevision() == 7);
    CHECK(!change->appearanceChanged() && change->changes().entries().size() == 1);
    CHECK(change->changes().kind(X76C_TOKEN_ID("color.accent")) == ThemeChangeSet::Kind::Modified);
    for (const Adoption *before : {&fillAtSix, &outlineAtSix})
    {
        using namespace ThemeStateReconciliation;
        CHECK(before->m_active && before->m_active->m_source == source);
        const AdoptedRevision baseline{Source::Same, before->m_active->m_revision};
        CHECK(assess(*change, Delivery::Current, baseline) == Continuity::Continuous);
    }
    CHECK(outline->adoption());
    checkAdopted(fill.adoption(), source, 7, 2);
    checkAdopted(*outline->adoption(), source, 7, 2);
    CHECK(fill.adoption().m_previousRevision == 6 && outline->adoption()->m_previousRevision == 6);
    checkPair(filled, outlined, PURPLE, Qt::black);
}

void appearanceOnly()
{
    ThemeContext context(previewTheme(QStringLiteral("#0000ff"), 2));
    advanceToFive(context, timedTheme(120));
    const quint64 bindingRevision = context.revision();
    PreviewConsumers pair(context);
    const ThemeState six = timedTheme(180);
    CHECK(context.submit(six).confirmedRevision() == 6);
    ButtonPreview filled(pair.m_fill);
    ButtonPreview outlined(*pair.m_outline);
    checkPair(filled, outlined, Qt::green, Qt::black);
    const QColor interior(128, 128, 128);
    checkHighlight(outlined, interior);
    quint64 revision = 6;
    for (const EffectiveAppearance appearance : {EffectiveAppearance::Dark, EffectiveAppearance::Unspecified})
    {
        const ThemeSubmissionResult result = context.submit(ThemeState(six.snapshot(), appearance));
        ++revision;
        CHECK(result.status() == ThemeSubmissionResult::Status::Changed && result.confirmedRevision() == revision);
        CHECK(context.state().appearance() == appearance);
        CHECK(pair.m_change && pair.m_change->previousRevision() == revision - 1 &&
              pair.m_change->currentRevision() == revision);
        CHECK(pair.m_change->changes().isEmpty() && pair.m_change->appearanceChanged());
        CHECK(pair.m_change->state().appearance() == appearance);
        pair.checkActive(revision, revision - bindingRevision);
        CHECK(pair.m_fill.state()->appearance() == appearance);
        CHECK(pair.m_outline->state()->appearance() == appearance);
        checkPair(filled, outlined, Qt::green, Qt::black);
        checkHighlight(outlined, appearance == EffectiveAppearance::Dark ? QColor(Qt::white) : interior);
    }
}

const TokenId RADIUS = X76C_TOKEN_ID("button.radius");

ThemeState radiusTheme(int pixels)
{
    const ThemePreparationResult result = ThemePreparation::prepareDeclarations(
        {{X76C_TOKEN_ID("color.accent"), TokenDefinition::literal(QStringLiteral("#00ff00"))},
         {X76C_TOKEN_ID("color.text"), TokenDefinition::literal(QStringLiteral("#000000"))},
         {WIDTH, TokenDefinition::literal(2)},
         {RADIUS, TokenDefinition::literal(pixels, previewType(QStringLiteral("Dimension")))}},
        {},
        {},
        previewOptions());
    CHECK(result.succeeded() && result.snapshot());
    return ThemeState(*result.snapshot(), EffectiveAppearance::Light);
}

void radiusOnly()
{
    ThemeContext context(radiusTheme(0));
    PreviewConsumers pair(context);
    ButtonPreview filled(pair.m_fill);
    ButtonPreview outlined(*pair.m_outline);
    checkPair(filled, outlined, Qt::green, Qt::black);
    const QImage square = filled.capture();
    const int margin = pair.m_fill.pixelMetric(QStyle::PM_ButtonMargin, nullptr, &filled);
    const QSize hint = filled.sizeHint();
    CHECK(context.submit(radiusTheme(16)).confirmedRevision() == 1);
    pair.checkActive(1, 1);
    const QImage smaller = filled.capture();
    CHECK(context.submit(radiusTheme(24)).confirmedRevision() == 2);
    CHECK(pair.m_change && !pair.m_change->appearanceChanged());
    CHECK(pair.m_change->changes().entries().size() == 1 &&
          pair.m_change->changes().kind(RADIUS) == ThemeChangeSet::Kind::Modified);
    pair.checkActive(2, 2);
    checkPair(filled, outlined, Qt::green, Qt::black);
    const QImage rounded = filled.capture();
    CHECK(square.size() == rounded.size() && smaller.size() == rounded.size());
    // 左上角对角线进入填充区域的位置分别约为 4.69 和 7.03。取两条弧线之间的像素。
    const int between = qRound(5 * square.devicePixelRatio());
    CHECK(smaller.pixelColor(between, between) == QColor(Qt::green));
    CHECK(rounded.pixelColor(between, between) != QColor(Qt::green));
    const int inset = qRound(3 * square.devicePixelRatio());
    for (int x : {inset, square.width() - 1 - inset})
    {
        for (int y : {inset, square.height() - 1 - inset})
        {
            CHECK(square.pixelColor(x, y) == QColor(Qt::green));
            CHECK(rounded.pixelColor(x, y) != QColor(Qt::green));
        }
        CHECK(rounded.pixelColor(x, rounded.height() / 2) == QColor(Qt::green));
    }
    CHECK(pair.m_fill.pixelMetric(QStyle::PM_ButtonMargin, nullptr, &filled) == margin);
    CHECK(filled.sizeHint() == hint);
}

const TokenId PREVIEW_ACCENT = X76C_TOKEN_ID("color.accent");

void checkRejectedStep(PreviewConsumers &pair, quint64 bindingRevision, quint64 revision, const QColor &accent)
{
    CHECK(pair.m_change && pair.m_change->previousRevision() == revision - 1 &&
          pair.m_change->currentRevision() == revision);
    const quint64 changes = revision - bindingRevision;
    checkAdopted(pair.m_fill.adoption(), pair.m_source, revision, changes);
    checkDuration(pair.m_fill.state(), 180);
    CHECK(pair.m_outline->adoption() && pair.m_outline->state());
    const Adoption report = *pair.m_outline->adoption();
    CHECK(report.m_attempt.m_source == pair.m_source && report.m_attempt.m_revision == revision);
    CHECK(report.m_previousRevision == revision - 1 && report.m_changeCount == changes);
    CHECK(report.m_status == Adoption::Status::Retained && report.m_active &&
          report.m_active->m_revision == bindingRevision);
    CHECK(report.m_active->m_source == pair.m_source &&
          pair.m_outline->state()->appearance() == EffectiveAppearance::Dark);
    CHECK(report.m_diagnostics.size() == 1);
    const std::optional<ConsumerDiagnostics::MissingValueDetails> missing =
        ConsumerDiagnostics::missingValueDetails(report.m_diagnostics.front());
    CHECK(missing && missing->m_token == WIDTH);
    ButtonPreview filled(pair.m_fill);
    ButtonPreview outlined(*pair.m_outline);
    checkFill(filled, accent, Qt::black);
    checkOutline(outlined, Qt::green, 2, Qt::black);
    checkHighlight(outlined, Qt::white);
    CHECK(pair.m_outline->pixelMetric(QStyle::PM_ButtonMargin) == 8);
}

enum class RecoveryCase
{
    Compare,
    Refresh,
    Equivalent
};

void checkRecoveryDrawing(PreviewConsumers &pair, const ThemeState &expected)
{
    const std::optional<ThemeState> state = pair.m_outline->state();
    CHECK(state && state->appearance() == expected.appearance());
    CHECK(ThemeChangeSet::compare(state->snapshot(), expected.snapshot()).isEmpty());
    ButtonPreview outlined(*pair.m_outline);
    if (expected.appearance() == EffectiveAppearance::Dark)
    {
        checkOutline(outlined, Qt::green, 2, Qt::black);
        checkHighlight(outlined, Qt::white);
        CHECK(pair.m_outline->pixelMetric(QStyle::PM_ButtonMargin) == 8);
    }
    else
    {
        checkDuration(state, 180);
        checkOutline(outlined, PURPLE, 4, Qt::black);
        checkHighlight(outlined, QColor(128, 128, 128));
        CHECK(pair.m_outline->pixelMetric(QStyle::PM_ButtonMargin) == 10);
    }
}

void endpointRecovery(RecoveryCase recovery)
{
    using namespace ThemeStateReconciliation;
    ThemeContext context(previewTheme(QStringLiteral("#0000ff"), 2));
    advanceToFive(context, timedTheme(120));
    const ThemeState six = timedTheme(180);
    CHECK(context.submit(six).confirmedRevision() == 6);
    const ThemeState seven(six.snapshot(), EffectiveAppearance::Dark);
    CHECK(context.submit(seven).confirmedRevision() == 7);
    const quint64 bindingRevision = context.revision();
    PreviewConsumers pair(context);
    pair.checkActive(bindingRevision, 0);
    const Adoption start = pair.m_fill.adoption();
    CHECK(context.submit(timedTheme(180, QStringLiteral("#0000ff"), std::nullopt)).confirmedRevision() == 8);
    checkRejectedStep(pair, bindingRevision, 8, Qt::blue);
    CHECK(start.m_active && start.m_active->m_source == pair.m_source);
    const AdoptedRevision baseline{Source::Same, start.m_active->m_revision};
    CHECK(assess(*pair.m_change, Delivery::Current, baseline) == Continuity::Continuous);
    const ThemeChangeSet changes = pair.m_change->changes();
    CHECK(pair.m_change->appearanceChanged() && changes.entries().size() == 2);
    CHECK(changes.kind(PREVIEW_ACCENT) == ThemeChangeSet::Kind::Modified &&
          changes.kind(WIDTH) == ThemeChangeSet::Kind::Removed);
    CHECK(context.submit(timedTheme(180, QStringLiteral("#800080"), std::nullopt)).confirmedRevision() == 9);
    checkRejectedStep(pair, bindingRevision, 9, PURPLE);
    const ThemeStateChangePtr nine = pair.m_change;
    const Adoption retained = *pair.m_outline->adoption();
    CHECK(retained.m_active && retained.m_active->m_source == pair.m_source);
    const AdoptedRevision outlineStart{Source::Same, retained.m_active->m_revision};
    pair.m_outline->setRecovery(recovery == RecoveryCase::Refresh ? OutlineStyle::Recovery::Refresh
                                                                  : OutlineStyle::Recovery::CompareEndpoints);
    const ThemeState purple = timedTheme(180, QStringLiteral("#800080"), 4);
    const ThemeState target = recovery == RecoveryCase::Equivalent ? seven : purple;
    const ThemeSubmissionResult result = context.submit(target);
    CHECK(result.status() == ThemeSubmissionResult::Status::Changed && result.confirmedRevision() == 10);
    pair.checkActive(10, 3);
    const ThemeStateChangePtr notification = pair.m_change;
    CHECK(notification && notification->previousRevision() == 9 && notification->currentRevision() == 10);
    CHECK(assess(*notification, Delivery::Current, outlineStart) == Continuity::Gap);
    const std::optional<Difference> local = pair.m_outline->recoveryDifference();
    if (recovery == RecoveryCase::Equivalent)
    {
        CHECK(local && !local->m_appearanceChanged && local->m_changes.isEmpty());
        CHECK(notification->appearanceChanged() && notification->changes().entries().size() == 2);
        CHECK(notification->changes().kind(PREVIEW_ACCENT) == ThemeChangeSet::Kind::Modified);
    }
    else if (recovery == RecoveryCase::Refresh)
    {
        CHECK(!local);
    }
    else
    {
        CHECK(local && local->m_appearanceChanged && local->m_changes.entries().size() == 2);
        CHECK(local->m_changes.kind(PREVIEW_ACCENT) == ThemeChangeSet::Kind::Modified);
        CHECK(local->m_changes.kind(WIDTH) == ThemeChangeSet::Kind::Modified);
    }
    if (recovery != RecoveryCase::Equivalent)
    {
        CHECK(!notification->appearanceChanged() && notification->changes().entries().size() == 1);
    }
    CHECK(notification->changes().kind(WIDTH) == ThemeChangeSet::Kind::Added);
    CHECK(context.revision() == 10);
    checkRecoveryDrawing(pair, target);

    // 只把已经交付过的通知交给该实例判断，不向真实订阅伪造乱序信号。
    CHECK(nine && pair.m_outline->assessCurrent(*nine) == Continuity::Stale);
    CHECK(pair.m_outline->assessCurrent(*notification) == Continuity::Duplicate);
    pair.checkActive(10, 3);
    CHECK(context.revision() == 10 && pair.m_outline->subscriptionCallbackCount() == 4);
    checkRecoveryDrawing(pair, target);

    const Adoption adopted = *pair.m_outline->adoption();
    CHECK(adopted.m_active && adopted.m_active->m_source == pair.m_source);
    const AdoptedRevision ten{Source::Same, adopted.m_active->m_revision};
    // 紫色 10 之后由宿主显式重新提交版本 7 的内容；等值恢复分支则从绿色切到紫色。
    const ThemeState next = recovery == RecoveryCase::Equivalent ? purple : seven;
    const ThemeSubmissionResult submitted = context.submit(next);
    CHECK(submitted.status() == ThemeSubmissionResult::Status::Changed && submitted.confirmedRevision() == 11);
    CHECK(pair.m_change && pair.m_change->previousRevision() == 10 && pair.m_change->currentRevision() == 11);
    CHECK(assess(*pair.m_change, Delivery::Current, ten) == Continuity::Continuous);
    pair.checkActive(11, 4);
    CHECK(context.revision() == 11 && pair.m_outline->subscriptionCallbackCount() == 5);
    CHECK(!pair.m_outline->recoveryDifference());
    checkRecoveryDrawing(pair, next);
    pair.m_outline->unbind();
    CHECK(pair.m_outline->assessCurrent(*pair.m_change) == Continuity::Inapplicable);
}

struct MaterialLifetime final
{
    std::weak_ptr<int> m_implementation;
};

struct RetainedMaterial final
{
    std::shared_ptr<const AcrylicMaterial> m_value;
    std::shared_ptr<bool> m_cleaned;
};

TypeRegistry trackedRegistry(MaterialLifetime &lifetime)
{
    const std::shared_ptr<int> implementation = std::make_shared<int>(1);
    lifetime.m_implementation = implementation;
    const auto parse = [implementation](const AcrylicInput &input)
    {
        const Result<AcrylicMaterial> parsed = parseAcrylic(input);
        if (!parsed.hasValue())
        {
            return Result<RetainedMaterial>::failure(*parsed.failureReason());
        }
        // 每个解析结果有独立的清理记录。清理器只观察实现，不延长其寿命。
        const std::shared_ptr<bool> cleaned = std::make_shared<bool>(false);
        const auto release = [cleaned, marker = std::weak_ptr<int>(implementation)](const AcrylicMaterial *material)
        {
            delete material;
            CHECK(!marker.expired());
            *cleaned = true;
        };
        return Result<RetainedMaterial>::success(
            {std::shared_ptr<const AcrylicMaterial>(new AcrylicMaterial(parsed.value()), release), cleaned});
    };
    const auto equal = [](const RetainedMaterial &left, const RetainedMaterial &right)
    { return equalAcrylic(*left.m_value, *right.m_value); };
    const Result<DesignType> type = DesignType::custom<AcrylicInput, RetainedMaterial>(acrylicId(), parse, equal);
    TypeRegistryBuilder builder;
    CHECK(type.hasValue() && builder.registerType(type.value()).hasValue());
    return builder.build();
}

std::shared_ptr<bool> readTrackedMaterial(const DesignValue &value)
{
    const std::optional<RetainedMaterial> material = value.asCustom<RetainedMaterial>(value.type());
    CHECK(material && material->m_value && material->m_value->m_noise == 9);
    CHECK(material->m_value->m_radius.pixels() == 8 && material->m_value->m_tint.blue() == 65535);
    return material->m_cleaned;
}

void releaseAfterPublisher()
{
    MaterialLifetime lifetime;
    std::unique_ptr<OutlineStyle> style = OutlineStyle::create(std::make_unique<QCommonStyle>());
    CHECK(style);
    {
        ThemeContext context(materialTheme(trackedRegistry(lifetime), 9));
        style->bind(context, QUuid::createUuid());
        CHECK(style->ready());
    }
    CHECK(!style->bound() && !lifetime.m_implementation.expired());
    std::optional<ThemeState> state = style->state();
    CHECK(state && state->appearance() == EffectiveAppearance::Light);
    {
        ButtonPreview button(*style);
        checkOutline(button, Qt::green, 2, Qt::black);
    }
    style.reset();
    std::optional<DesignValue> retained = state->snapshot().designValue(MATERIAL);
    state.reset();
    CHECK(retained && !lifetime.m_implementation.expired());
    const std::shared_ptr<bool> cleaned = readTrackedMaterial(*retained);
    CHECK(cleaned && !*cleaned);
    retained.reset();
    CHECK(*cleaned && lifetime.m_implementation.expired());
}

enum class ServicePolicy
{
    Optional,
    Required
};

enum class ServiceEvent
{
    Measure,
    Begin,
    Finish,
    ReleaseStyle,
    Exit
};

class MenuService final : public QObject
{
public:
    explicit MenuService(std::vector<ServiceEvent> &events) : m_events(events) {}

    ~MenuService() override
    {
        m_events.push_back(ServiceEvent::Exit);
    }

    int spacing(ServiceEvent event)
    {
        m_events.push_back(event);
        return 11;
    }

    void releaseStyle()
    {
        m_events.push_back(ServiceEvent::ReleaseStyle);
    }

private:
    std::vector<ServiceEvent> &m_events;
};

// 基础样式借用菜单服务。仅 Optional 可在服务退出前明确切换到本地间距。
class ServiceBase final : public QCommonStyle
{
public:
    ServiceBase(MenuService &service, ServicePolicy policy) : m_service(&service), m_policy(policy) {}

    ~ServiceBase() override
    {
        if (!m_local)
        {
            CHECK(m_service);
            m_service->releaseStyle();
        }
    }

    bool useLocalSpacing()
    {
        if (m_policy == ServicePolicy::Required || !m_service)
        {
            return false;
        }
        m_service->releaseStyle();
        m_service.clear();
        m_local = true;
        return true;
    }

    int pixelMetric(PixelMetric metric, const QStyleOption *option, const QWidget *widget) const override
    {
        if (metric != PM_MenuVMargin)
        {
            return QCommonStyle::pixelMetric(metric, option, widget);
        }
        if (m_local)
        {
            return 3;
        }
        CHECK(m_service);
        return m_service->spacing(ServiceEvent::Measure);
    }

private:
    QPointer<MenuService> m_service;
    ServicePolicy m_policy;
    bool m_local = false;
};

// 已经开始计算双侧间距；服务退出后不可凭保存的单侧数值擅自补齐结果。
class MenuWork final
{
public:
    explicit MenuWork(MenuService &service) : m_service(&service), m_first(service.spacing(ServiceEvent::Begin)) {}

    std::optional<int> finish()
    {
        if (!m_service)
        {
            return std::nullopt;
        }
        const int total = m_first + m_service->spacing(ServiceEvent::Finish);
        m_service.clear();
        return total;
    }

private:
    QPointer<MenuService> m_service;
    int m_first;
};

struct ServiceHost final
{
    explicit ServiceHost(ServicePolicy policy)
    {
        std::unique_ptr<ServiceBase> base = std::make_unique<ServiceBase>(*m_service, policy);
        m_base = base.get();
        m_style = OutlineStyle::create(std::move(base));
        CHECK(m_style);
        m_style->bind(*m_context, QUuid::createUuid());
        CHECK(m_style->ready());
    }

    void destroyPublisher()
    {
        CHECK(m_style->bound());
        m_context.reset();
        CHECK(!m_style->bound() && m_style->ready() && m_service && m_base);
    }

    std::unique_ptr<ThemeContext> m_context =
        std::make_unique<ThemeContext>(previewTheme(QStringLiteral("#00ff00"), 2, QStringLiteral("#000000")));
    std::vector<ServiceEvent> m_events;
    std::unique_ptr<MenuService> m_service = std::make_unique<MenuService>(m_events);
    QPointer<ServiceBase> m_base;
    std::unique_ptr<OutlineStyle> m_style;
};

void withdrawOptionalService()
{
    ServiceHost host(ServicePolicy::Optional);
    CHECK(host.m_style->pixelMetric(QStyle::PM_MenuVMargin) == 11);
    MenuWork completed(*host.m_service);
    MenuWork late(*host.m_service);
    host.destroyPublisher();
    CHECK(completed.finish() == 22);
    CHECK(host.m_base->useLocalSpacing());
    CHECK(host.m_style->pixelMetric(QStyle::PM_MenuVMargin) == 3);
    host.m_service.reset();
    const std::vector<ServiceEvent> expected{ServiceEvent::Measure,
                                             ServiceEvent::Begin,
                                             ServiceEvent::Begin,
                                             ServiceEvent::Finish,
                                             ServiceEvent::ReleaseStyle,
                                             ServiceEvent::Exit};
    CHECK(host.m_events == expected);
    CHECK(!late.finish() && !completed.finish());
    CHECK(host.m_style->pixelMetric(QStyle::PM_MenuVMargin) == 3);
    {
        ButtonPreview button(*host.m_style);
        checkOutline(button, Qt::green, 2, Qt::black);
        CHECK(host.m_style->pixelMetric(QStyle::PM_ButtonMargin) == 8);
    }
    host.m_style.reset();
    CHECK(!host.m_base && host.m_events == expected);
}

void releaseBeforeRequiredService()
{
    ServiceHost host(ServicePolicy::Required);
    {
        MenuWork pending(*host.m_service);
        host.destroyPublisher();
        CHECK(!host.m_base->useLocalSpacing());
        CHECK(host.m_style->pixelMetric(QStyle::PM_MenuVMargin) == 11);
        CHECK(pending.finish() == 22);
    }
    CHECK(host.m_base && host.m_service);
    host.m_style.reset();
    CHECK(!host.m_base && host.m_service);
    host.m_service.reset();
    const std::vector<ServiceEvent> expected{ServiceEvent::Begin,
                                             ServiceEvent::Measure,
                                             ServiceEvent::Finish,
                                             ServiceEvent::ReleaseStyle,
                                             ServiceEvent::Exit};
    CHECK(host.m_events == expected);
}

const TokenId BRAND = X76C_TOKEN_ID("brand");
const TokenId ON_BRAND = X76C_TOKEN_ID("onBrand");
const TokenId STROKE = X76C_TOKEN_ID("stroke");

ThemeState brandTheme(const QString &brand, const QString &onBrand, int stroke)
{
    const TypeId color = previewType(QStringLiteral("Color"));
    TokenContract contract;
    contract.m_items[BRAND] = {color, true};
    contract.m_items[ON_BRAND] = {color, true};
    contract.m_items[STROKE] = {previewType(QStringLiteral("Dimension")), false};
    ThemePreparationOptions options;
    options.m_contract = contract;
    const ThemePreparationResult prepared =
        ThemePreparation::prepareDeclarations({{BRAND, TokenDefinition::literal(brand)},
                                               {ON_BRAND, TokenDefinition::literal(onBrand)},
                                               {STROKE, TokenDefinition::literal(stroke)}},
                                              {},
                                              {},
                                              options);
    CHECK(prepared.succeeded() && prepared.compatibility() == ContractCompatibility::Compatible && prepared.snapshot());
    const ThemeSnapshot snapshot = *prepared.snapshot();
    CHECK(snapshot.tokenIds().size() == 3 && snapshot.designValue(BRAND) && snapshot.designValue(ON_BRAND) &&
          snapshot.designValue(STROKE));
    return ThemeState(snapshot, EffectiveAppearance::Light);
}

void checkLegacyOutline(const OutlineStyle &style, const QUuid &source, quint64 revision)
{
    CHECK(style.bound() && !style.ready() && !style.state());
    const std::optional<Adoption> result = style.adoption();
    CHECK(result && result->m_status == Adoption::Status::Unavailable && !result->m_active);
    CHECK(result->m_attempt.m_source == source && result->m_attempt.m_revision == revision);
    CHECK(result->m_initialCount == 1 && result->m_changeCount == revision);
    std::vector<TokenId> missing{X76C_TOKEN_ID("color.accent"), X76C_TOKEN_ID("color.text"), WIDTH};
    for (const Diagnostic &diagnostic : result->m_diagnostics)
    {
        const std::optional<ConsumerDiagnostics::MissingValueDetails> details =
            ConsumerDiagnostics::missingValueDetails(diagnostic);
        CHECK(details);
        const auto item = std::find(missing.begin(), missing.end(), details->m_token);
        CHECK(item != missing.end());
        CHECK(details->m_expected ==
              previewType(*item == WIDTH ? QStringLiteral("Dimension") : QStringLiteral("Color")));
        missing.erase(item);
    }
    CHECK(missing.empty());
}

void brandContract()
{
    ThemeContext context(brandTheme(QStringLiteral("#0000ff"), QStringLiteral("#ffffff"), 2));
    const ButtonTokens tokens{BRAND, ON_BRAND, STROKE};
    PreviewConsumers pair(context, tokens);
    std::unique_ptr<OutlineStyle> legacy = OutlineStyle::create(std::make_unique<QCommonStyle>());
    CHECK(legacy);
    legacy->bind(context, pair.m_source);
    checkLegacyOutline(*legacy, pair.m_source, 0);
    pair.checkActive(0, 0);
    ButtonPreview filled(pair.m_fill);
    ButtonPreview outlined(*pair.m_outline);
    checkPair(filled, outlined, Qt::blue);
    const Adoption fillBefore = pair.m_fill.adoption();
    const Adoption outlineBefore = *pair.m_outline->adoption();
    const ThemeState changed = brandTheme(QStringLiteral("#800080"), QStringLiteral("#000000"), 4);
    CHECK(context.submit(changed).confirmedRevision() == 1);
    CHECK(pair.m_change && pair.m_change->previousRevision() == 0 && pair.m_change->currentRevision() == 1);
    CHECK(pair.m_change->changes().entries().size() == 3);
    for (const TokenId &token : {BRAND, ON_BRAND, STROKE})
    {
        CHECK(pair.m_change->changes().kind(token) == ThemeChangeSet::Kind::Modified);
    }
    for (const Adoption *before : {&fillBefore, &outlineBefore})
    {
        using namespace ThemeStateReconciliation;
        CHECK(before->m_active && before->m_active->m_source == pair.m_source);
        const AdoptedRevision baseline{Source::Same, before->m_active->m_revision};
        CHECK(assess(*pair.m_change, Delivery::Current, baseline) == Continuity::Continuous);
    }
    checkLegacyOutline(*legacy, pair.m_source, 1);
    CHECK(context.revision() == 1 && ThemeChangeSet::compare(context.state().snapshot(), changed.snapshot()).isEmpty());
    pair.checkActive(1, 1);
    CHECK(ThemeChangeSet::compare(changed.snapshot(), pair.m_fill.state()->snapshot()).isEmpty());
    CHECK(ThemeChangeSet::compare(changed.snapshot(), pair.m_outline->state()->snapshot()).isEmpty());
    checkFill(filled, PURPLE, Qt::black);
    checkOutline(outlined, PURPLE, 4, Qt::black);
    CHECK(pair.m_outline->pixelMetric(QStyle::PM_ButtonMargin) == 10);
}
enum class LeavePreview
{
    Cancel,
    Destroy
};

struct ExitPreview final
{
    ExitPreview()
    {
        CHECK(m_outline);
        m_outline->bind(m_context, m_source);
        CHECK(m_outline->ready() && m_outline->adoption());
        checkAdopted(*m_outline->adoption(), m_source, 0, 0);
        checkAdopted(m_fill->adoption(), m_source, 0, 0);
    }

    void submitGreen()
    {
        const ThemeState green = previewTheme(QStringLiteral("#00ff00"), 4, QStringLiteral("#000000"));
        CHECK(m_context.submit(green).confirmedRevision() == 1);
    }

    const QUuid m_source = QUuid::createUuid();
    ThemeContext m_context{previewTheme(QStringLiteral("#0000ff"), 2)};
    std::unique_ptr<FillStyle> m_fill = std::make_unique<FillStyle>(m_context, m_source);
    std::unique_ptr<OutlineStyle> m_outline = OutlineStyle::create(std::make_unique<QCommonStyle>());
};

void removeFill(LeavePreview action)
{
    ExitPreview pair;
    std::unique_ptr<FillStyle> &fill = pair.m_fill;
    std::unique_ptr<OutlineStyle> &outline = pair.m_outline;
    const QPointer<FillStyle> observed(fill.get());
    if (action == LeavePreview::Cancel)
    {
        fill->unbind();
        CHECK(observed);
    }
    else
    {
        fill.reset();
        CHECK(!observed);
    }
    pair.submitGreen();
    CHECK(outline->adoption());
    checkAdopted(*outline->adoption(), pair.m_source, 1, 1);
    ButtonPreview button(*outline);
    checkOutline(button, Qt::green, 4, Qt::black);
    CHECK(outline->pixelMetric(QStyle::PM_ButtonMargin) == 10);
    if (fill)
    {
        checkAdopted(fill->adoption(), pair.m_source, 0, 0);
        ButtonPreview detached(*fill);
        checkFill(detached, Qt::blue, Qt::white);
    }
}

void removeOutline(LeavePreview action)
{
    ExitPreview pair;
    std::unique_ptr<FillStyle> &fill = pair.m_fill;
    std::unique_ptr<OutlineStyle> &outline = pair.m_outline;
    const QPointer<OutlineStyle> observed(outline.get());
    if (action == LeavePreview::Cancel)
    {
        outline->unbind();
        CHECK(observed && !outline->bound());
    }
    else
    {
        outline.reset();
        CHECK(!observed);
    }
    pair.submitGreen();
    checkAdopted(fill->adoption(), pair.m_source, 1, 1);
    ButtonPreview button(*fill);
    checkFill(button, Qt::green, Qt::black);
    if (outline)
    {
        CHECK(outline->adoption() && outline->subscriptionCallbackCount() == 1);
        checkAdopted(*outline->adoption(), pair.m_source, 0, 0);
        ButtonPreview detached(*outline);
        checkOutline(detached, Qt::blue, 2, Qt::white);
    }
}

void independentExits()
{
    removeFill(LeavePreview::Cancel);
    removeFill(LeavePreview::Destroy);
    removeOutline(LeavePreview::Cancel);
    removeOutline(LeavePreview::Destroy);
}
} // namespace

int main(int argc, char **argv)
{
    QApplication application(argc, argv);
    {
        PreviewAppearance probe;
        probe.establish();
        sharedPreview(probe);
        probe.verify("dispose");
        independentExits();
        probe.verify("independent-exits");
    }
    highlightOnly();
    textOnly();
    lowerWidthRemains();
    preparationStopsBeforeSubmission();
    oneAccentContract();
    abandonCandidate();
    retainCandidateAfterHostChoice();
    durationIsNotAWidth();
    nativeIntegerIsNotAWidth();
    missingTextAndWrongWidth();
    retainedPresentation();
    bothReject();
    unrelatedMaterial();
    durationOnly();
    appearanceOnly();
    radiusOnly();
    endpointRecovery(RecoveryCase::Compare);
    endpointRecovery(RecoveryCase::Refresh);
    endpointRecovery(RecoveryCase::Equivalent);
    releaseAfterPublisher();
    withdrawOptionalService();
    releaseBeforeRequiredService();
    brandContract();
    return 0;
}
