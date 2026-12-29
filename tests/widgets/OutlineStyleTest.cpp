#include "OutlineStyle.h"
#include "ButtonPixels.h"
#include "ButtonPreview.h"
#include "PreviewTheme.h"
#include <QColor>
#include <QString>
#include <QStyleOptionButton>
#include <QUuid>
#include <optional>
#include <x76c/style/ThemeContext.h>
#include <x76c/style/ThemeSubmissionResult.h>

#include <QApplication>
#include <QCommonStyle>
#include <QImage>
#include <QPainter>
#include <QPalette>
#include <QPointer>
#include <QStyle>

#include <memory>
#include <utility>

namespace
{
using namespace x76c::style;
using namespace x76c::style::examples;
using namespace x76c::style::tests;

void independentBase()
{
    QStyle *const installed = QApplication::style();
    std::unique_ptr<QStyle> missing;
    CHECK(!OutlineStyle::create(std::move(missing)));
    std::unique_ptr<QCommonStyle> owned = std::make_unique<QCommonStyle>();
    QPointer<QStyle> observed = owned.get();
    {
        std::unique_ptr<OutlineStyle> style = OutlineStyle::create(std::move(owned));
        CHECK(!owned && style && !style->ready());
        CHECK(observed && observed != installed && style->baseStyle() == observed);
        CHECK(observed->parent() == style.get());
    }
    CHECK(!observed && QApplication::style() == installed);
}

void initialStroke()
{
    const QUuid source = QUuid::createUuid();
    ThemeContext context(previewTheme(QStringLiteral("#0000ff"), 2));
    std::unique_ptr<OutlineStyle> style = OutlineStyle::create(std::make_unique<QCommonStyle>());
    CHECK(style && !style->ready() && !style->adoption());
    style->bind(context, source);
    CHECK(style->ready());
    const Adoption initial = style->adoption().value();
    CHECK(initial.m_status == Adoption::Status::Adopted && !initial.m_instance.isNull());
    CHECK(initial.m_attempt.m_source == source && initial.m_attempt.m_revision == 0);
    CHECK(initial.m_active && initial.m_active->m_source == source && initial.m_active->m_revision == 0);
    CHECK(style->state()->appearance() == EffectiveAppearance::Light);

    CHECK(context.submit(previewTheme(QStringLiteral("#0000ff"), std::nullopt)).confirmedRevision() == 1);
    std::unique_ptr<OutlineStyle> other = OutlineStyle::create(std::make_unique<QCommonStyle>());
    CHECK(other && other->baseStyle() != style->baseStyle());
    other->bind(context, source);
    CHECK(!other->ready() && !other->state());
    const Adoption refused = other->adoption().value();
    CHECK(refused.m_instance != initial.m_instance && refused.m_status == Adoption::Status::Unavailable);
    CHECK(!refused.m_active && !refused.m_diagnostics.isEmpty());
    CHECK(style->ready() && style->adoption()->m_status == Adoption::Status::Retained);
}

void paintAndMeasure()
{
    prepareButtonPalette();
    ThemeContext context(previewTheme(QStringLiteral("#0000ff"), 2));
    std::unique_ptr<OutlineStyle> style = OutlineStyle::create(std::make_unique<QCommonStyle>());
    CHECK(style);
    style->bind(context, QUuid::createUuid());
    CHECK(style->ready());
    ButtonPreview button(*style);
    QStyleOptionButton option;
    option.initFrom(&button);
    checkOutline(button, Qt::blue, 2, Qt::white);
    CHECK(button.style()->pixelMetric(QStyle::PM_ButtonMargin, &option, &button) == 8);

    CHECK(context.submit(previewTheme(QStringLiteral("#0000ff"), 4)).confirmedRevision() == 1);
    checkOutline(button, Qt::blue, 4, Qt::white);
    CHECK(button.style()->pixelMetric(QStyle::PM_ButtonMargin, &option, &button) == 10);

    // 半透明底色不能遮住错误的整块蓝色填充，改用透明画布核对内部。
    option.rect = button.rect();
    const QColor inside(0, 0, 0, 128);
    option.palette.setColor(QPalette::Button, inside);
    QImage canvas(button.size(), QImage::Format_ARGB32_Premultiplied);
    canvas.fill(Qt::transparent);
    QPainter painter(&canvas);
    button.style()->drawControl(QStyle::CE_PushButton, &option, &painter, &button);
    painter.end();
    CHECK(canvas.pixelColor(0, 40) == QColor(Qt::blue));
    CHECK(canvas.pixelColor(50, 40) == inside);
}
} // namespace

int main(int argc, char **argv)
{
    QApplication application(argc, argv);
    independentBase();
    initialStroke();
    paintAndMeasure();
    return 0;
}
