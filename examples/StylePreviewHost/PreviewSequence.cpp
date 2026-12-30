#include "PreviewSequence.h"
#include "Adoption.h"
#include "ButtonPixels.h"
#include "ButtonPreview.h"
#include "FillStyle.h"
#include "MenuBase.h"
#include "OutlineStyle.h"
#include "PreviewAppearance.h"
#include "PreviewTheme.h"
#include "ThemeChanges.h"

#include <x76c/style/Color.h>
#include <x76c/style/ConsumerCheck.h>
#include <x76c/style/Dimension.h>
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
#include <x76c/style/TypeRegistry.h>

#include <QApplication>
#include <QColor>
#include <QFont>
#include <QObject>
#include <QPalette>
#include <QString>
#include <QStyle>
#include <QUuid>
#include <QtGlobal>
#include <memory>
#include <optional>
#include <vector>

namespace x76c::style::examples
{
namespace
{
const TokenId WIDTH = X76C_TOKEN_ID("border.width");
const QColor PURPLE(128, 0, 128);

// 保存真实的 2 → 3 通知，独立于描边样式从版本 1 恢复所使用的数据。
class RecoveryObserver final : public QObject
{
public:
    explicit RecoveryObserver(ThemeContext &context)
    {
        initConnections(context);
    }

    [[nodiscard]] ThemeStateChangePtr received() const
    {
        return m_received;
    }

private:
    void initConnections(ThemeContext &context)
    {
        connect(&context,
                &ThemeContext::sig_stateChanged,
                this,
                [this](ThemeStateChangePtr change) { m_received = change; });
    }

    ThemeStateChangePtr m_received;
};

struct Step final
{
    const QColor m_fill;
    const QColor m_outline;
    int m_width;
    int m_margin;
};

void checkEquivalent(const ButtonPreview &filled, const ButtonPreview &outlined)
{
    CHECK(filled.isEnabled() && outlined.isEnabled() && filled.size() == outlined.size());
    CHECK(filled.text() == outlined.text() && filled.font() == outlined.font());
}

QString outlineDiagnostic(const Adoption &stroke)
{
    if (stroke.m_status == Adoption::Status::Adopted)
    {
        CHECK(stroke.m_diagnostics.isEmpty());
        return QStringLiteral("none");
    }
    CHECK(stroke.m_status == Adoption::Status::Retained && stroke.m_diagnostics.size() == 1);
    const std::optional<ConsumerDiagnostics::MissingValueDetails> missing =
        ConsumerDiagnostics::missingValueDetails(stroke.m_diagnostics.front());
    CHECK(missing && missing->m_token == WIDTH && missing->m_expected == previewType(QStringLiteral("Dimension")));
    return QStringLiteral("missing:") + missing->m_token.toString();
}

// 主序列持续使用同一对按钮。样式由宿主拥有，存活期覆盖两个预览控件。
class SharedButtons final
{
public:
    SharedButtons(const ThemeContext &context, FillStyle &fill, OutlineStyle &outline)
        : m_context(context), m_fill(fill), m_outline(outline), m_buttonPreviewFill(fill),
          m_buttonPreviewOutline(outline)
    {
    }

    /** @brief 两个独立对照各自从一对绿色白字按钮开始，不复用主序列的上下文。 */
    explicit SharedButtons(GreenPair &pair) : SharedButtons(pair.m_context, pair.m_fill, *pair.m_outline)
    {
        checkGreen();
    }

    void checkGreen(const QColor &text = Qt::white)
    {
        checkPair(m_buttonPreviewFill, m_buttonPreviewOutline, Qt::green, text);
    }

    /** @brief 核对实际按钮画面并输出采用记录；留白来自样式度量调用而非宽度换算。 */
    void present(const Step &expected);

private:
    const ThemeContext &m_context;
    const FillStyle &m_fill;
    const OutlineStyle &m_outline;
    ButtonPreview m_buttonPreviewFill;
    ButtonPreview m_buttonPreviewOutline;
};

void SharedButtons::present(const Step &expected)
{
    checkEquivalent(m_buttonPreviewFill, m_buttonPreviewOutline);
    CHECK(m_fill.state() && m_fill.state()->appearance() == EffectiveAppearance::Light);
    CHECK(m_outline.state() && m_outline.state()->appearance() == EffectiveAppearance::Light);
    const Adoption solid = m_fill.adoption();
    CHECK(m_outline.adoption());
    const Adoption stroke = *m_outline.adoption();
    CHECK(solid.m_active && stroke.m_active && solid.m_diagnostics.isEmpty());
    const QString reason = outlineDiagnostic(stroke);
    const QColor body = checkFill(m_buttonPreviewFill, expected.m_fill, Qt::white);
    const QColor edge = checkOutline(m_buttonPreviewOutline, expected.m_outline, expected.m_width, Qt::white);
    const int margin =
        m_buttonPreviewOutline.style()->pixelMetric(QStyle::PM_ButtonMargin, nullptr, &m_buttonPreviewOutline);
    CHECK(margin == expected.m_margin);
    qInfo("C%llu context=%llu fill=%llu/%llu outline=%llu/%llu diagnostic=%s body=%s edge=%s width=%d margin=%d "
          "text=white Light",
          static_cast<unsigned long long>(m_context.revision() + 2),
          static_cast<unsigned long long>(m_context.revision()),
          static_cast<unsigned long long>(solid.m_attempt.m_revision),
          static_cast<unsigned long long>(solid.m_active->m_revision),
          static_cast<unsigned long long>(stroke.m_attempt.m_revision),
          static_cast<unsigned long long>(stroke.m_active->m_revision),
          qPrintable(reason),
          qPrintable(body.name()),
          qPrintable(edge.name()),
          expected.m_width,
          margin);
}
} // namespace

void checkAdopted(const Adoption &received, const QUuid &source, quint64 version, quint64 changes)
{
    CHECK(received.m_initialCount == 1 && received.m_changeCount == changes);
    CHECK(received.m_attempt.m_source == source && received.m_attempt.m_revision == version);
    CHECK(received.m_status == Adoption::Status::Adopted && received.m_active);
    CHECK(received.m_diagnostics.isEmpty());
    CHECK(received.m_active->m_source == source && received.m_active->m_revision == version);
}

void checkPair(ButtonPreview &filled, ButtonPreview &outlined, const QColor &accent, const QColor &text)
{
    checkEquivalent(filled, outlined);
    checkFill(filled, accent, text);
    checkOutline(outlined, accent, 2, text);
    CHECK(outlined.style()->pixelMetric(QStyle::PM_ButtonMargin, nullptr, &outlined) == 8);
}

ThemePreparationResult removeUpperWidth(std::optional<int> lowerWidth, ThemePreparationOptions options)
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

namespace
{
ThemeState presentSharedButtons(PreviewAppearance &probe,
                                ThemeContext &context,
                                const ThemeChanges &changes,
                                const ThemeState &blue)
{
    const QPalette palette = QApplication::palette();
    CHECK(palette.color(QPalette::Active, QPalette::Highlight) == QColor(255, 165, 0));
    CHECK(palette.color(QPalette::Active, QPalette::Button) == QColor(128, 128, 128));
    const QUuid source = QUuid::createUuid();
    FillStyle fill(context, source);
    std::unique_ptr<OutlineStyle> outline =
        OutlineStyle::create(std::make_unique<MenuBase>(MenuBase::Density::Compact));
    CHECK(outline);
    outline->bind(context, source);
    CHECK(outline->ready() && outline->adoption());
    checkAdopted(fill.adoption(), source, 0, 0);
    checkAdopted(*outline->adoption(), source, 0, 0);
    CHECK(!fill.adoption().m_previousRevision && !outline->adoption()->m_previousRevision);
    CHECK(fill.adoption().m_instance != outline->adoption()->m_instance);
    CHECK(fill.state() && fill.state()->appearance() == EffectiveAppearance::Light);
    CHECK(outline->state()->appearance() == EffectiveAppearance::Light);
    SharedButtons buttons(context, fill, *outline);
    CHECK(context.revision() == 0);
    buttons.present({Qt::blue, Qt::blue, 2, 8});
    probe.verify("initial");
    checkPreviewState(context, changes, blue, 0);
    CHECK(QApplication::palette() == palette);

    const ThemeState green = previewTheme(QStringLiteral("#00ff00"), 2);
    const ThemeSubmissionResult submitted = context.submit(green);
    CHECK(submitted.status() == ThemeSubmissionResult::Status::Changed && submitted.confirmedRevision() == 1);
    checkAdopted(fill.adoption(), source, 1, 1);
    CHECK(fill.adoption().m_previousRevision == 0 && outline->adoption()->m_previousRevision == 0);
    checkAdopted(outline->adoption().value(), source, 1, 1);
    CHECK(fill.state()->appearance() == EffectiveAppearance::Light);
    CHECK(outline->state()->appearance() == EffectiveAppearance::Light);
    buttons.present({Qt::green, Qt::green, 2, 8});
    probe.verify("adopt");
    checkPreviewState(context, changes, green, 1);
    CHECK(QApplication::palette() == palette);

    const ThemePreparationResult purple = removeUpperWidth();
    CHECK(purple.succeeded() && purple.compatibility() == ContractCompatibility::Compatible);
    CHECK(purple.definition() && !purple.definition()->find(WIDTH));
    CHECK(!purple.snapshot()->contains(WIDTH));
    const ThemeState missingWidth(*purple.snapshot(), EffectiveAppearance::Light);
    const ThemeSubmissionResult changed = context.submit(missingWidth);
    CHECK(changed.status() == ThemeSubmissionResult::Status::Changed && changed.confirmedRevision() == 2);
    checkAdopted(fill.adoption(), source, 2, 2);
    const Adoption retained = outline->adoption().value();
    CHECK(fill.adoption().m_previousRevision == 1 && retained.m_previousRevision == 1);
    CHECK(retained.m_initialCount == 1 && retained.m_changeCount == 2);
    CHECK(retained.m_attempt.m_source == source && retained.m_attempt.m_revision == 2);
    CHECK(retained.m_status == Adoption::Status::Retained && retained.m_active);
    CHECK(retained.m_active->m_source == source && retained.m_active->m_revision == 1);
    buttons.present({PURPLE, Qt::green, 2, 8});
    CHECK(context.revision() == 2 && QApplication::palette() == palette);
    probe.verify("reject");
    checkPreviewState(context, changes, missingWidth, 2);

    RecoveryObserver observer(context);
    const ThemeState recovered = previewTheme(QStringLiteral("#800080"), 4);
    const ThemeSubmissionResult restored = context.submit(recovered);
    CHECK(restored.status() == ThemeSubmissionResult::Status::Changed && restored.confirmedRevision() == 3);
    const ThemeStateChangePtr recovery = observer.received();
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
    buttons.present({PURPLE, PURPLE, 4, 10});
    CHECK(context.revision() == 3 && QApplication::palette() == palette);
    probe.verify("recover");
    checkPreviewState(context, changes, recovered, 3);
    fill.unbind();
    probe.verify("cancel-fill");
    checkPreviewState(context, changes, recovered, 3);
    outline->unbind();
    probe.verify("cancel-outline");
    checkPreviewState(context, changes, recovered, 3);
    return recovered;
}
} // namespace

void sharedPreview(PreviewAppearance &probe)
{
    const ThemeState blue = previewTheme(QStringLiteral("#0000ff"), 2);
    ThemeContext context(blue);
    ThemeChanges changes(context);
    const ThemeState expected = presentSharedButtons(probe, context, changes, blue);
    // 按钮和两款样式均已清理，宿主的观察仍然有效。
    checkPreviewState(context, changes, expected, 3);
    qInfo("C5 released revision=%llu changes=%d", static_cast<unsigned long long>(context.revision()), changes.count());
}

void highlightOnly()
{
    const QPalette original = QApplication::palette();
    CHECK(original.color(QPalette::Active, QPalette::Highlight) == QColor(255, 165, 0));
    GreenPair pair;
    SharedButtons buttons(pair);
    QPalette red = original;
    red.setColor(QPalette::Active, QPalette::Highlight, Qt::red);
    setHostControlPalette(red);
    buttons.checkGreen();
    CHECK(QApplication::palette() == red);
    CHECK(QApplication::palette().color(QPalette::Active, QPalette::Highlight) == Qt::red);
    CHECK(pair.m_context.revision() == 1);
    checkAdopted(pair.m_fill.adoption(), pair.m_source, 1, 1);
    checkAdopted(*pair.m_outline->adoption(), pair.m_source, 1, 1);
    qInfo("control highlight: orange -> red, context=1 body=edge=green");
    setHostControlPalette(original);
    CHECK(QApplication::palette() == original);
}

void textOnly()
{
    const QPalette original = QApplication::palette();
    CHECK(original.color(QPalette::Active, QPalette::ButtonText) == Qt::black);
    GreenPair pair;
    SharedButtons buttons(pair);
    const ThemeState cyanText = previewTheme(QStringLiteral("#00ff00"), 2, QStringLiteral("#00ffff"));
    CHECK(pair.m_context.submit(cyanText).confirmedRevision() == 2);
    checkAdopted(pair.m_fill.adoption(), pair.m_source, 2, 2);
    checkAdopted(*pair.m_outline->adoption(), pair.m_source, 2, 2);
    buttons.checkGreen(Qt::cyan);
    qInfo("control text: white -> cyan, context=2 body=edge=green");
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
    qInfo("control lower width: adopted=2 edge=purple width=4 margin=10");
}

} // namespace x76c::style::examples
