#ifndef X76C_STYLE_EXAMPLES_MENUPREVIEW_H
#define X76C_STYLE_EXAMPLES_MENUPREVIEW_H

#include "BaseDelivery.h"
#include "ButtonPixels.h"
#include "ButtonPreview.h"
#include "MenuBase.h"
#include "OutlineStyle.h"
#include "PreviewTheme.h"

#include <x76c/style/ThemeContext.h>
#include <x76c/style/ThemeState.h>
#include <x76c/style/ThemeSubmissionResult.h>

#include <QApplication>
#include <QColor>
#include <QPointer>
#include <QSize>
#include <QString>
#include <QStyle>
#include <QStyleOptionMenuItem>
#include <QUuid>
#include <QtGlobal>
#include <memory>
#include <utility>

namespace x76c::style::examples
{
/** @brief 由有权者交付独立紧凑实例 B；对照 A、B 的实际调用后，单独预览描边。 */
inline void previewProxy(QPointer<MenuBase> installed)
{
    CHECK(installed && installed == QApplication::style());
    QStyleOptionMenuItem menu;
    menu.text = QStringLiteral("Open");
    const QSize input(96, 16);
    CHECK(QApplication::style()->sizeFromContents(QStyle::CT_MenuItem, &menu, input, nullptr) == QSize(96, 32));
    std::unique_ptr<MenuBase> base = std::make_unique<MenuBase>(MenuBase::Density::Compact);
    QPointer<MenuBase> compact = base.get();
    BaseDelivery delivery = deliverBase(std::move(base));
    CHECK(delivery.m_report.delivered());
    std::unique_ptr<OutlineStyle> proxy = std::move(delivery.m_candidate);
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

    qInfo("C1 menu delegation confirmed; independent outline");
    ButtonPreview button(*proxy);
    checkOutline(button, Qt::blue, 2, Qt::white);
    CHECK(button.style()->pixelMetric(QStyle::PM_ButtonMargin, nullptr, &button) == 8);
    CHECK(context.submit(previewTheme(QStringLiteral("#00ff00"), 4)).confirmedRevision() == 1);
    checkOutline(button, Qt::green, 4, Qt::white);
    CHECK(button.style()->pixelMetric(QStyle::PM_ButtonMargin, nullptr, &button) == 10);
    CHECK(proxy->sizeFromContents(QStyle::CT_MenuItem, &menu, input, nullptr) == QSize(96, 24));
    CHECK(installed && QApplication::style() == installed && compact && proxy->baseStyle() == compact);
}
} // namespace x76c::style::examples
#endif // X76C_STYLE_EXAMPLES_MENUPREVIEW_H
