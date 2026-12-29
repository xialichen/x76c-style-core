#include "Adoption.h"
#include "ButtonPixels.h"
#include "ButtonPreview.h"
#include "FillStyle.h"
#include "OutlineStyle.h"
#include "PreviewTheme.h"

#include <x76c/style/ThemeContext.h>
#include <x76c/style/ThemeState.h>

#include <QApplication>
#include <QColor>
#include <QCommonStyle>
#include <QPalette>
#include <QString>
#include <QStyle>
#include <QUuid>
#include <QtGlobal>
#include <x76c/style/ThemeSubmissionResult.h>

#include <memory>

namespace
{
using namespace x76c::style;
using namespace x76c::style::examples;
using namespace x76c::style::tests;

void checkAdopted(const Adoption &received, const QUuid &source, quint64 version, quint64 changes)
{
    CHECK(received.m_initialCount == 1 && received.m_changeCount == changes);
    CHECK(received.m_attempt.m_source == source && received.m_attempt.m_revision == version);
    CHECK(received.m_status == Adoption::Status::Adopted && received.m_active);
    CHECK(received.m_active->m_source == source && received.m_active->m_revision == version);
}

void checkPair(ButtonPreview &filled, ButtonPreview &outlined, const QColor &accent)
{
    CHECK(filled.isEnabled() && outlined.isEnabled() && filled.size() == outlined.size());
    CHECK(filled.text() == outlined.text() && filled.font() == outlined.font());
    checkFill(filled, accent, Qt::white);
    checkOutline(outlined, accent, 2, Qt::white);
    CHECK(outlined.style()->pixelMetric(QStyle::PM_ButtonMargin, nullptr, &outlined) == 8);
}

void sharedPreview()
{
    prepareButtonPalette();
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
    CHECK(fill.adoption().m_instance != outline->adoption()->m_instance);
    CHECK(fill.state() && fill.state()->appearance() == EffectiveAppearance::Light);
    CHECK(outline->state()->appearance() == EffectiveAppearance::Light);
    ButtonPreview filled(fill);
    ButtonPreview outlined(*outline);
    CHECK(context.revision() == 0);
    checkPair(filled, outlined, Qt::blue);
    CHECK(QApplication::palette() == palette);

    const ThemeSubmissionResult submitted = context.submit(previewTheme(QStringLiteral("#00ff00"), 2));
    CHECK(submitted.status() == ThemeSubmissionResult::Status::Changed && submitted.confirmedRevision() == 1);
    checkAdopted(fill.adoption(), source, 1, 1);
    checkAdopted(outline->adoption().value(), source, 1, 1);
    CHECK(fill.state()->appearance() == EffectiveAppearance::Light);
    CHECK(outline->state()->appearance() == EffectiveAppearance::Light);
    checkPair(filled, outlined, Qt::green);
    CHECK(QApplication::palette() == palette);
}
} // namespace

int main(int argc, char **argv)
{
    QApplication application(argc, argv);
    sharedPreview();
    return 0;
}
