#include "Adoption.h"
#include "BaseDelivery.h"
#include "ButtonPixels.h"
#include "ButtonPreview.h"
#include "FillStyle.h"
#include "Lifetime.h"
#include "MenuBase.h"
#include "MenuPreview.h"
#include "OutlineStyle.h"
#include "PaletteChecks.h"
#include "PreviewAppearance.h"
#include "PreviewSequence.h"
#include "PreviewTheme.h"
#include "ThemeChanges.h"

#include <x76c/style/Color.h>
#include <x76c/style/ConsumerCheck.h>
#include <x76c/style/PaletteMapping.h>
#include <x76c/style/Result.h>
#include <x76c/style/ThemeChangeSet.h>
#include <x76c/style/ThemeContext.h>
#include <x76c/style/ThemeDefinition.h>
#include <x76c/style/ThemePreparation.h>
#include <x76c/style/ThemeSnapshot.h>
#include <x76c/style/ThemeState.h>
#include <x76c/style/ThemeSubmissionResult.h>
#include <x76c/style/TokenId.h>
#include <x76c/style/TypeRegistry.h>
#include <x76c/style/widgets/PaletteApplication.h>
#include <x76c/style/widgets/PalettePreflight.h>

#include <QApplication>
#include <QColor>
#include <QFont>
#include <QPalette>
#include <QPointer>
#include <QSize>
#include <QString>
#include <QStyle>
#include <QStyleOptionMenuItem>
#include <QUuid>
#include <QtGlobal>

#include <memory>
#include <optional>
#include <utility>

namespace
{
using namespace x76c::style;
using namespace x76c::style::examples;
using namespace x76c::style::widgets;

const TokenId BRAND = X76C_TOKEN_ID("brand.primary");
const TokenId ACCENT = X76C_TOKEN_ID("color.accent");
const TokenId TEXT = X76C_TOKEN_ID("color.text");
const TokenId WIDTH = X76C_TOKEN_ID("border.width");
const QColor PURPLE(128, 0, 128);

template <typename T> T checked(const Result<T> &result)
{
    CHECK(result.hasValue());
    return result.value();
}

// 同一份基础定义让样式和调色板都消费引用，而不是重复设置三份颜色。
ThemePreparationResult prepare(const ThemeLayer &layer)
{
    const TypeId color = previewType(QStringLiteral("Color"));
    const Result<ThemeDefinition> lower =
        ThemeDefinition::create({{BRAND, TokenDefinition::literal(QStringLiteral("#0000ff"), color)},
                                 {ACCENT, TokenDefinition::reference(BRAND)},
                                 {TEXT, TokenDefinition::literal(QStringLiteral("#ffffff"))}});
    CHECK(lower.hasValue());
    ThemePreparationOptions options = previewOptions();
    options.m_contract->m_items[BRAND] = {color, true};
    return ThemePreparation::prepare(lower.value(), {layer}, {}, options);
}

ThemeState ready(const ThemeLayer &layer)
{
    const ThemePreparationResult prepared = prepare(layer);
    CHECK(prepared.succeeded() && prepared.snapshot());
    return ThemeState(*prepared.snapshot(), EffectiveAppearance::Light);
}

PaletteApplicationResult requestHighlight(QApplication &app, const ThemeSnapshot &snapshot, bool granted)
{
    const auto conditions = [&app, granted]()
    {
        PaletteConditions current;
        current.m_current = true;
        if (granted)
        {
            current.m_authorization = PaletteAuthorization{&app, {{QPalette::Active, QPalette::Highlight}}};
        }
        return current;
    };
    return applyPalette(snapshot, {{ACCENT, QPalette::Active, QPalette::Highlight}}, conditions(), conditions);
}

void checkDenied(QApplication &app, const ThemeSnapshot &snapshot, const QPalette &expected)
{
    const PaletteApplicationResult denied = requestHighlight(app, snapshot, false);
    CHECK(denied.m_status == PaletteApplicationResult::Status::Rejected && !denied.wrotePalette());
    CHECK(!denied.m_diagnostics.isEmpty() &&
          denied.m_diagnostics.front().id() == WidgetPaletteDiagnostics::paletteAuthorizationRequired());
    CHECK(QApplication::palette() == expected);
}

// 即使颜色已经满足，上一请求的写入权限也不能延续。
void checkPalette(QApplication &app, const ThemeSnapshot &snapshot, const QPalette &before)
{
    checkDenied(app, snapshot, before);
    QPalette expected = before;
    expected.setColor(QPalette::Active, QPalette::Highlight, PURPLE);
    const PaletteApplicationResult applied = requestHighlight(app, snapshot, true);
    CHECK(applied.m_status == PaletteApplicationResult::Status::Applied && applied.wrotePalette());
    CHECK(applied.m_targets.size() == 1 && applied.m_targets.front().satisfied());
    // 报告冻结了禁用态按钮的纹理，按内容核对报告，另行检查应用保留的原画刷。
    CHECK(matchesSubmission(applied.m_submitted, expected));
    CHECK(applied.m_impacts.empty() && applied.m_fontChanged == false);
    CHECK(QApplication::palette() == expected);
    checkDenied(app, snapshot, expected);
    qInfo("BRIDGE palette=Rejected/Applied/Rejected active=%s other-brushes=preserved",
          qPrintable(QApplication::palette().color(QPalette::Active, QPalette::Highlight).name()));
}

void checkRetained(const OutlineStyle &outline, const QUuid &source)
{
    const std::optional<Adoption> report = outline.adoption();
    CHECK(report);
    const Adoption &retained = *report;
    CHECK(retained.m_initialCount == 1 && retained.m_changeCount == 2);
    CHECK(retained.m_status == Adoption::Status::Retained && retained.m_active);
    CHECK(retained.m_attempt.m_source == source && retained.m_attempt.m_revision == 2);
    CHECK(retained.m_active->m_source == source && retained.m_active->m_revision == 1);
    CHECK(retained.m_diagnostics.size() == 1);
    const std::optional<ConsumerDiagnostics::MissingValueDetails> detail =
        ConsumerDiagnostics::missingValueDetails(retained.m_diagnostics.front());
    CHECK(detail && detail->m_token == WIDTH);
}

ThemeState exercise(
    QApplication &app, ThemeContext &context, const ThemeChanges &changes, ThemeLayer layer, OutlineStyle &outline)
{
    const QUuid source = QUuid::createUuid();
    FillStyle fill(context, source);
    outline.bind(context, source);
    ButtonPreview body(fill);
    ButtonPreview edge(outline);
    checkPair(body, edge, Qt::blue);
    const QPalette original = QApplication::palette();
    CHECK(original.color(QPalette::Active, QPalette::Highlight) == QColor(255, 165, 0));
    const ThemeState blue = context.state();
    checkPreviewState(context, changes, blue, 0);

    CHECK(checked(ThemePatch::set(BRAND, TokenDefinition::literal(QStringLiteral("#00ff00"))).apply(&layer)) ==
          PatchChange::Changed);
    const ThemeState green = ready(layer);
    const ThemeChangeSet followed = ThemeChangeSet::compare(blue.snapshot(), green.snapshot());
    CHECK(followed.entries().size() == 2 && followed.kind(BRAND) == ThemeChangeSet::Kind::Modified &&
          followed.kind(ACCENT) == ThemeChangeSet::Kind::Modified);
    CHECK(context.submit(green).confirmedRevision() == 1);
    checkPair(body, edge, Qt::green);
    checkPreviewState(context, changes, green, 1);
    CHECK(QApplication::palette() == original);

    CHECK(checked(ThemePatch::batch({ThemePatch::set(BRAND, TokenDefinition::literal(QStringLiteral("#800080"))),
                                     ThemePatch::remove(WIDTH)})
                      .apply(&layer)) == PatchChange::Changed);
    const ThemeState purple = ready(layer);
    const ThemeChangeSet removed = ThemeChangeSet::compare(green.snapshot(), purple.snapshot());
    CHECK(removed.entries().size() == 3 && removed.kind(WIDTH) == ThemeChangeSet::Kind::Removed &&
          removed.kind(BRAND) == ThemeChangeSet::Kind::Modified &&
          removed.kind(ACCENT) == ThemeChangeSet::Kind::Modified);
    CHECK(context.submit(purple).confirmedRevision() == 2);
    checkPreviewState(context, changes, purple, 2);
    checkAdopted(fill.adoption(), source, 2, 2);
    checkRetained(outline, source);
    const QColor solid = checkFill(body, PURPLE, Qt::white);
    const QColor stroke = checkOutline(edge, Qt::green, 2, Qt::white);
    CHECK(QApplication::palette() == original);
    qInfo("BRIDGE revision=2 changes=%d body=%s retained=%s missing=border.width highlight=%s",
          changes.count(),
          qPrintable(solid.name()),
          qPrintable(stroke.name()),
          qPrintable(QApplication::palette().color(QPalette::Active, QPalette::Highlight).name()));

    checkPalette(app, purple.snapshot(), original);
    checkRetained(outline, source);
    checkPreviewState(context, changes, purple, 2);
    checkFill(body, PURPLE, Qt::white);
    checkOutline(edge, Qt::green, 2, Qt::white);
    const QPalette authorized = QApplication::palette();

    CHECK(checked(ThemePatch::set(WIDTH, TokenDefinition::literal(4)).apply(&layer)) == PatchChange::Changed);
    const ThemeState restored = ready(layer);
    const ThemeChangeSet delta = ThemeChangeSet::compare(purple.snapshot(), restored.snapshot());
    CHECK(delta.entries().size() == 1 && delta.kind(WIDTH) == ThemeChangeSet::Kind::Added);
    CHECK(context.submit(restored).confirmedRevision() == 3);
    const std::optional<Adoption> recovered = outline.adoption();
    CHECK(recovered);
    checkAdopted(*recovered, source, 3, 3);
    checkAdopted(fill.adoption(), source, 3, 3);
    checkFill(body, PURPLE, Qt::white);
    checkOutline(edge, PURPLE, 4, Qt::white);
    const int margin = outline.pixelMetric(QStyle::PM_ButtonMargin, nullptr, &edge);
    CHECK(margin == 10);

    // 固定等值颜色后再尝试非法草稿。两者都不产生新的实际变更。
    CHECK(checked(ThemePatch::set(ACCENT, TokenDefinition::literal(QStringLiteral("#800080"))).apply(&layer)) ==
          PatchChange::Changed);
    const ThemeState pinned = ready(layer);
    CHECK(ThemeChangeSet::compare(restored.snapshot(), pinned.snapshot()).isEmpty());
    const ThemeSubmissionResult unchanged = context.submit(pinned);
    CHECK(unchanged.status() == ThemeSubmissionResult::Status::Unchanged && unchanged.confirmedRevision() == 3);
    CHECK(checked(ThemePatch::set(BRAND, TokenDefinition::literal(QStringLiteral("invalid"))).apply(&layer)) ==
          PatchChange::Changed);
    const ThemePreparationResult invalid = prepare(layer);
    CHECK(!invalid.succeeded() && !invalid.snapshot() && !invalid.diagnostics().isEmpty());
    checkPreviewState(context, changes, restored, 3);
    CHECK(QApplication::palette() == authorized);
    const std::optional<DesignValue> initial = blue.snapshot().designValue(ACCENT);
    CHECK(initial && initial->asColor() == checked(Color::from8Bit({0, 0, 255})));
    qInfo("BRIDGE revision=3 changes=%d delta=width-only recovered=purple/4 margin=%d pinned=Unchanged "
          "invalid=no-snapshot original=blue",
          changes.count(),
          margin);
    return restored;
}
} // namespace

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    PreviewAppearance host;
    QPointer<MenuBase> installed = host.establish();
    Lifetime owner(*installed);
    const QFont original = QApplication::font();
    const Result<ThemeLayer> layer = ThemeLayer::create({{WIDTH, TokenDefinition::literal(2)}});
    CHECK(layer.hasValue());
    ThemeContext context(ready(layer.value()));
    ThemeChanges changes(context);

    std::unique_ptr<MenuBase> base = std::make_unique<MenuBase>(MenuBase::Density::Compact);
    QPointer<MenuBase> compact = base.get();
    Lifetime baseLife(*compact);
    BaseDelivery supplied = deliverBase(std::move(base));
    CHECK(!base && supplied.m_candidate && supplied.m_report.accepted() && supplied.m_report.delivered());
    Lifetime proxyLife(*supplied.m_candidate);

    QStyleOptionMenuItem item;
    item.text = QStringLiteral("Open");
    checkCompactMenu(installed, *supplied.m_candidate, compact, item, QSize(96, 16));
    const ThemeState restored = exercise(app, context, changes, layer.value(), *supplied.m_candidate);
    const QPalette authorized = QApplication::palette();
    checkCompactMenu(installed, *supplied.m_candidate, compact, item, QSize(96, 16));

    supplied.m_candidate.reset();
    CHECK(owner.count() == 0 && proxyLife.count() == 1 && baseLife.count() == 1 && !compact);
    CHECK(installed && QApplication::style() == installed && QApplication::font() == original);
    CHECK(QApplication::palette() == authorized);
    checkPreviewState(context, changes, restored, 3);
    qInfo("BRIDGE Qt=%s platform=%s released=A0/P1/B1 revision=3 changes=3",
          qVersion(),
          qPrintable(QApplication::platformName()));
    return 0;
}
