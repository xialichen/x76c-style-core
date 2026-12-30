#include "FillStyle.h"
#include "Adoption.h"
#include "ButtonPixels.h"
#include "ButtonPreview.h"
#include "FillPreview.h"

#include <x76c/style/ConsumerCheck.h>
#include <x76c/style/Result.h>
#include <x76c/style/ThemeContext.h>
#include <x76c/style/ThemeDefinition.h>
#include <x76c/style/ThemePreparation.h>
#include <x76c/style/ThemeSnapshot.h>
#include <x76c/style/ThemeState.h>
#include <x76c/style/ThemeSubmissionResult.h>
#include <x76c/style/TokenId.h>
#include <x76c/style/TypeRegistry.h>

#include <QApplication>
#include <QColor>
#include <QImage>
#include <QPalette>
#include <QString>
#include <QStyle>
#include <QUuid>
#include <QtGlobal>

namespace
{
using namespace x76c::style;
using namespace x76c::style::examples;
const TokenId ACCENT = X76C_TOKEN_ID("color.accent");

void fillWithoutWidth()
{
    prepareButtonPalette();
    QStyle *const original = QApplication::style();
    const QPalette palette = QApplication::palette();
    CHECK(palette.color(QPalette::Active, QPalette::Highlight) == QColor(255, 165, 0));
    CHECK(palette.color(QPalette::Active, QPalette::Button) == QColor(128, 128, 128));
    const QUuid source = QUuid::createUuid();
    ThemeContext context(fillColors(QStringLiteral("#0000ff")));
    FillStyle style(context, source);
    ButtonPreview button(style);
    previewFill(context, source, style, button);
    const Adoption changed = style.adoption();
    // 交付不等于采用：当前上下文已经没有颜色，按钮仍使用最近成功采用的完整状态。
    const ThemeSnapshot empty = ThemePreparation::prepareDeclarations({}).snapshot().value();
    CHECK(context.submit(ThemeState(empty, EffectiveAppearance::Dark)).confirmedRevision() == 2);
    const Adoption rejected = style.adoption();
    CHECK(rejected.m_status == Adoption::Status::Retained && rejected.m_instance == changed.m_instance);
    CHECK(rejected.m_attempt.m_source == source && rejected.m_attempt.m_revision == 2);
    CHECK(rejected.m_active && rejected.m_active->m_source == source && rejected.m_active->m_revision == 1);
    CHECK(!rejected.m_diagnostics.isEmpty());
    CHECK(rejected.m_diagnostics.front().id() == ConsumerDiagnostics::missingValue());
    CHECK(style.state()->appearance() == EffectiveAppearance::Light);
    checkFill(button, Qt::green, Qt::white);
    CHECK(QApplication::style() == original && QApplication::palette() == palette);
}

void recoverBothColors()
{
    ThemeContext context(fillColors(QStringLiteral("#00ff00")));
    FillStyle fill(context, QUuid::createUuid());
    ButtonPreview button(fill);
    checkFill(button, Qt::green, Qt::white);
    const Result<TypeId> color = TypeId::create(QStringLiteral("x76c.style"), QStringLiteral("Color"));
    const ThemePreparationResult partial = ThemePreparation::prepareDeclarations(
        {{ACCENT, TokenDefinition::literal(QStringLiteral("#800080"), color.value())}});
    CHECK(partial.succeeded());
    CHECK(context.submit(ThemeState(*partial.snapshot(), EffectiveAppearance::Light)).confirmedRevision() == 1);
    CHECK(fill.adoption().m_status == Adoption::Status::Retained);
    checkFill(button, Qt::green, Qt::white);
    CHECK(context.submit(fillColors(QStringLiteral("#800080"))).confirmedRevision() == 2);
    CHECK(fill.adoption().m_status == Adoption::Status::Adopted && fill.adoption().m_active &&
          fill.adoption().m_active->m_revision == 2);
    checkFill(button, QColor(128, 0, 128), Qt::white);
}
} // namespace

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    fillWithoutWidth();
    recoverBothColors();
    return 0;
}
