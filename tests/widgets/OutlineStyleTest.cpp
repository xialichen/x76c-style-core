#include "OutlineStyle.h"
#include "ButtonPixels.h"
#include "ButtonPreview.h"
#include "MenuBase.h"
#include "PreviewTheme.h"
#include <QColor>
#include <QSize>
#include <QString>
#include <QStyleOptionButton>
#include <QStyleOptionMenuItem>
#include <QUuid>
#include <optional>
#include <x76c/style/ThemeContext.h>
#include <x76c/style/ThemeSubmissionResult.h>

#include <QApplication>
#include <QCommonStyle>
#include <QCoreApplication>
#include <QEvent>
#include <QImage>
#include <QPainter>
#include <QPalette>
#include <QPointer>
#include <QStyle>
#include <x76c/style/ConsumerCheck.h>
#include <x76c/style/ThemeChangeSet.h>
#include <x76c/style/TokenId.h>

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

void menuDelegation()
{
    // 宿主只安装 A，代理只用于局部按钮预览。
    QPointer<MenuBase> installed = new MenuBase(MenuBase::Density::Standard);
    QApplication::setStyle(installed);
    QStyleOptionMenuItem menu;
    menu.text = QStringLiteral("Open");
    const QSize input(96, 16);
    CHECK(QApplication::style()->sizeFromContents(QStyle::CT_MenuItem, &menu, input, nullptr) == QSize(96, 32));
    std::unique_ptr<MenuBase> base = std::make_unique<MenuBase>(MenuBase::Density::Compact);
    QPointer<MenuBase> compact = base.get();
    std::unique_ptr<OutlineStyle> proxy = OutlineStyle::create(std::move(base));
    CHECK(proxy && compact && compact != installed && proxy->baseStyle() == compact);
    ThemeContext context(previewTheme(QStringLiteral("#0000ff"), 2));
    proxy->bind(context, QUuid::createUuid());
    CHECK(proxy->ready());
    const quint64 previous = compact->lastMenuCall().m_count;
    const quint64 standardCalls = installed->lastMenuCall().m_count;
    const QSize measured = proxy->sizeFromContents(QStyle::CT_MenuItem, &menu, input, nullptr);
    const MenuBase::Call record = compact->lastMenuCall();
    CHECK(record.m_count == previous + 1 && record.m_label == menu.text && record.m_input == input);
    CHECK(record.m_output == QSize(96, 24) && measured == record.m_output);
    CHECK(installed && installed->lastMenuCall().m_count == standardCalls);
    CHECK(QApplication::style() == installed);
    CHECK(QApplication::style()->sizeFromContents(QStyle::CT_MenuItem, &menu, input, nullptr) == QSize(96, 32));
    qInfo("ADOPT-94 CT_MenuItem input=%dx%d A=%d P=%d B=%d B-calls=%llu",
          input.width(),
          input.height(),
          installed->lastMenuCall().m_output.height(),
          measured.height(),
          record.m_output.height(),
          static_cast<unsigned long long>(record.m_count - previous));
    // 同一 B 遇到更高的内容时不再返回 24，排除代理只转发调用却写死返回值。
    const QSize tall(96, 37);
    CHECK(proxy->sizeFromContents(QStyle::CT_MenuItem, &menu, tall, nullptr) == tall);
    CHECK(compact->lastMenuCall().m_input == tall && compact->lastMenuCall().m_output == tall);
    CHECK(record.m_input == input && record.m_output == measured);

    ButtonPreview button(*proxy);
    checkOutline(button, Qt::blue, 2, Qt::white);
    CHECK(button.style()->pixelMetric(QStyle::PM_ButtonMargin, nullptr, &button) == 8);
    CHECK(context.submit(previewTheme(QStringLiteral("#00ff00"), 4)).confirmedRevision() == 1);
    checkOutline(button, Qt::green, 4, Qt::white);
    CHECK(button.style()->pixelMetric(QStyle::PM_ButtonMargin, nullptr, &button) == 10);
    CHECK(proxy->sizeFromContents(QStyle::CT_MenuItem, &menu, input, nullptr) == QSize(96, 24));
    CHECK(installed && QApplication::style() == installed && compact && proxy->baseStyle() == compact);
}

void checkMissingWidth(const Adoption &received)
{
    CHECK(received.m_diagnostics.size() == 1);
    const std::optional<ConsumerDiagnostics::MissingValueDetails> cause =
        ConsumerDiagnostics::missingValueDetails(received.m_diagnostics.front());
    CHECK(cause && cause->m_token == X76C_TOKEN_ID("border.width") &&
          cause->m_expected == previewType(QStringLiteral("Dimension")));
}

void advanceToMissingWidth(ThemeContext &context)
{
    CHECK(context.submit(previewTheme(QStringLiteral("#00ff00"), 2)).confirmedRevision() == 1);
    CHECK(context.submit(previewTheme(QStringLiteral("#800080"), std::nullopt)).confirmedRevision() == 2);
}

void delayedFirstDelivery()
{
    ThemeContext context(previewTheme(QStringLiteral("#0000ff"), 2));
    advanceToMissingWidth(context);
    QPointer<QStyle> installed = QApplication::style();
    const QUuid source = QUuid::createUuid();
    std::unique_ptr<OutlineStyle> candidate = OutlineStyle::create(std::make_unique<QCommonStyle>());
    CHECK(candidate && !candidate->bound());
    candidate->bind(context, source, OutlineStyle::Delivery::Queued);
    CHECK(candidate->bound() && !candidate->adoption() && !candidate->lastDelivery());
    CHECK(!candidate->state() && !candidate->ready());
    CHECK(candidate->pixelMetric(QStyle::PM_ButtonMargin) == -1);
    CHECK(installed && QApplication::style() == installed);
    QCoreApplication::sendPostedEvents(nullptr, QEvent::MetaCall);
    CHECK(candidate->bound() && candidate->adoption());
    const std::optional<ThemeState> delivered = candidate->lastDelivery();
    CHECK(delivered && delivered->appearance() == EffectiveAppearance::Light);
    const ThemeState expected = previewTheme(QStringLiteral("#800080"), std::nullopt);
    CHECK(ThemeChangeSet::compare(expected.snapshot(), delivered->snapshot()).isEmpty());
    const Adoption received = candidate->adoption().value();
    CHECK(received.m_initialCount == 1 && received.m_changeCount == 0 && !received.m_previousRevision);
    CHECK(received.m_attempt.m_source == source && received.m_attempt.m_revision == 2);
    CHECK(received.m_status == Adoption::Status::Unavailable && !received.m_active);
    CHECK(!candidate->state() && !candidate->ready());
    checkMissingWidth(received);
    CHECK(candidate->pixelMetric(QStyle::PM_ButtonMargin) == -1);
    CHECK(installed && QApplication::style() == installed);
    CHECK(context.submit(previewTheme(QStringLiteral("#ff0000"), std::nullopt)).confirmedRevision() == 3);
    CHECK(candidate->adoption() && candidate->adoption()->m_changeCount == 0);
    QCoreApplication::sendPostedEvents(nullptr, QEvent::MetaCall);
    CHECK(candidate->bound() && candidate->adoption());
    CHECK(candidate->lastDelivery());
    CHECK(ThemeChangeSet::compare(context.state().snapshot(), candidate->lastDelivery()->snapshot()).isEmpty());
    CHECK(ThemeChangeSet::compare(expected.snapshot(), delivered->snapshot()).isEmpty());
    const Adoption repeated = candidate->adoption().value();
    CHECK(repeated.m_instance == received.m_instance && repeated.m_initialCount == 1 && repeated.m_changeCount == 1);
    CHECK(repeated.m_previousRevision == 2 && repeated.m_attempt.m_revision == 3 &&
          repeated.m_attempt.m_source == source);
    CHECK(repeated.m_status == Adoption::Status::Unavailable && !repeated.m_active);
    checkMissingWidth(repeated);
    CHECK(!candidate->ready() && !candidate->state() && candidate->pixelMetric(QStyle::PM_ButtonMargin) == -1);
    CHECK(installed && QApplication::style() == installed);
}

void firstDeliveryAtSix()
{
    const ThemeState blue = previewTheme(QStringLiteral("#0000ff"), 2);
    const ThemeState green = previewTheme(QStringLiteral("#00ff00"), 2, QStringLiteral("#000000"));
    ThemeContext context(blue);
    for (quint64 revision = 1; revision <= 5; ++revision)
    {
        CHECK(context.submit(revision % 2 == 1 ? green : blue).confirmedRevision() == revision);
    }
    const QUuid source = QUuid::createUuid();
    std::unique_ptr<OutlineStyle> existing = OutlineStyle::create(std::make_unique<QCommonStyle>());
    CHECK(existing);
    existing->bind(context, source);
    CHECK(existing->ready());
    const ThemeState purple = previewTheme(QStringLiteral("#800080"), std::nullopt);
    CHECK(context.submit(ThemeState(purple.snapshot(), EffectiveAppearance::Dark)).confirmedRevision() == 6);
    std::unique_ptr<OutlineStyle> candidate = OutlineStyle::create(std::make_unique<QCommonStyle>());
    CHECK(candidate);
    candidate->bind(context, source);
    CHECK(existing->adoption() && candidate->adoption() && candidate->bound());
    CHECK(candidate->lastDelivery() && candidate->lastDelivery()->appearance() == EffectiveAppearance::Dark);
    CHECK(ThemeChangeSet::compare(purple.snapshot(), candidate->lastDelivery()->snapshot()).isEmpty());
    const Adoption older = existing->adoption().value();
    const Adoption first = candidate->adoption().value();
    CHECK(older.m_active && older.m_active->m_revision == 5 && older.m_status == Adoption::Status::Retained);
    CHECK(first.m_instance != older.m_instance && first.m_initialCount == 1 && first.m_changeCount == 0);
    CHECK(first.m_attempt.m_source == source && first.m_attempt.m_revision == 6 && !first.m_previousRevision);
    CHECK(first.m_status == Adoption::Status::Unavailable && !first.m_active);
    checkMissingWidth(first);
    CHECK(!candidate->state() && !candidate->ready() && candidate->pixelMetric(QStyle::PM_ButtonMargin) == -1);
}

void destroyBeforeFirstAdoption()
{
    ThemeContext fallback(previewTheme(QStringLiteral("#0000ff"), 2));
    const QUuid source = QUuid::createUuid();
    QPointer<QStyle> installed = QApplication::style();
    std::unique_ptr<OutlineStyle> candidate = OutlineStyle::create(std::make_unique<QCommonStyle>());
    CHECK(candidate);
    {
        ThemeContext context(previewTheme(QStringLiteral("#0000ff"), 2));
        advanceToMissingWidth(context);
        candidate->bind(context, source, OutlineStyle::Delivery::Queued);
        QCoreApplication::sendPostedEvents(nullptr, QEvent::MetaCall);
        CHECK(candidate->bound() && candidate->adoption() && !candidate->ready());
        checkMissingWidth(candidate->adoption().value());
        // 兼容状态已排队，但接收关系将先于交付失效。
        CHECK(context.submit(previewTheme(QStringLiteral("#800080"), 4)).confirmedRevision() == 3);
    }
    CHECK(!candidate->bound());
    CHECK(fallback.submit(previewTheme(QStringLiteral("#ff0000"), 4)).confirmedRevision() == 1);
    QCoreApplication::sendPostedEvents(nullptr, QEvent::MetaCall);
    CHECK(!candidate->bound() && !candidate->ready() && !candidate->state() && candidate->adoption());
    const Adoption last = candidate->adoption().value();
    CHECK(last.m_initialCount == 1 && last.m_changeCount == 0 && !last.m_active);
    CHECK(last.m_attempt.m_source == source && last.m_attempt.m_revision == 2);
    CHECK(last.m_status == Adoption::Status::Unavailable);
    checkMissingWidth(last);
    CHECK(installed && QApplication::style() == installed);
}
} // namespace

int main(int argc, char **argv)
{
    QApplication application(argc, argv);
    independentBase();
    initialStroke();
    paintAndMeasure();
    menuDelegation();
    delayedFirstDelivery();
    firstDeliveryAtSix();
    destroyBeforeFirstAdoption();
    return 0;
}
