#ifndef X76C_STYLE_EXAMPLES_FILLPREVIEW_H
#define X76C_STYLE_EXAMPLES_FILLPREVIEW_H

#include "Adoption.h"
#include "ButtonPixels.h"
#include "ButtonPreview.h"
#include "FillStyle.h"

#include <QApplication>
#include <QColor>
#include <QPalette>
#include <QString>
#include <QStyle>
#include <QUuid>
#include <QtGlobal>

#include <x76c/style/Result.h>
#include <x76c/style/ThemeContext.h>
#include <x76c/style/ThemeDefinition.h>
#include <x76c/style/ThemePreparation.h>
#include <x76c/style/ThemeSnapshot.h>
#include <x76c/style/ThemeState.h>
#include <x76c/style/ThemeSubmissionResult.h>
#include <x76c/style/TokenId.h>
#include <x76c/style/TypeRegistry.h>

namespace x76c::style::examples
{
/** @brief 独立填充只约定两项颜色，契约不声明边框宽度。 */
inline ThemeState fillColors(const QString &accent)
{
    const TokenId accentId = X76C_TOKEN_ID("color.accent");
    const TokenId textId = X76C_TOKEN_ID("color.text");
    const Result<TypeId> color = TypeId::create(QStringLiteral("x76c.style"), QStringLiteral("Color"));
    TokenContract contract;
    contract.m_items[accentId] = {color.value(), true};
    contract.m_items[textId] = {color.value(), true};
    ThemePreparationOptions options;
    options.m_contract = contract;
    const ThemePreparationResult ready = ThemePreparation::prepareDeclarations(
        {{accentId, TokenDefinition::literal(accent)}, {textId, TokenDefinition::literal(QStringLiteral("#ffffff"))}},
        {},
        {},
        options);
    CHECK(ready.succeeded());
    return ThemeState(ready.snapshot().value(), EffectiveAppearance::Light);
}

/** @brief 从蓝色提交到绿色，使用同一实例和按钮检查填充。 */
inline void previewFill(ThemeContext &context, const QUuid &source, FillStyle &style, ButtonPreview &button)
{
    QStyle *const original = QApplication::style();
    const QPalette palette = QApplication::palette();
    CHECK(palette.color(QPalette::Active, QPalette::Highlight) == QColor(255, 165, 0));
    CHECK(palette.color(QPalette::Active, QPalette::Button) == QColor(128, 128, 128));
    const Adoption initial = style.adoption();
    CHECK(initial.m_status == Adoption::Status::Adopted);
    CHECK(!initial.m_instance.isNull());
    CHECK(initial.m_attempt.m_source == source && initial.m_attempt.m_revision == 0);
    CHECK(initial.m_active && initial.m_active->m_source == source && initial.m_active->m_revision == 0);
    CHECK(style.state() && style.state()->appearance() == EffectiveAppearance::Light);
    CHECK(!style.state()->snapshot().designValue(X76C_TOKEN_ID("border.width")));
    checkFill(button, Qt::blue, Qt::white);
    CHECK(context.submit(fillColors(QStringLiteral("#00ff00"))).confirmedRevision() == 1);
    const Adoption changed = style.adoption();
    CHECK(changed.m_instance == initial.m_instance && changed.m_status == Adoption::Status::Adopted);
    CHECK(changed.m_attempt.m_source == source && changed.m_attempt.m_revision == 1);
    CHECK(changed.m_active && changed.m_active->m_source == source && changed.m_active->m_revision == 1);
    checkFill(button, Qt::green, Qt::white);

    CHECK(QApplication::style() == original && QApplication::palette() == palette);
    qInfo("C2 independent fill: width absent, blue -> green");
}
} // namespace x76c::style::examples
#endif // X76C_STYLE_EXAMPLES_FILLPREVIEW_H
