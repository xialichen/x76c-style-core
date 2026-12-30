#ifndef X76C_STYLE_EXAMPLES_MENUPREVIEW_H
#define X76C_STYLE_EXAMPLES_MENUPREVIEW_H

#include "Adoption.h"
#include "BaseDelivery.h"
#include "ButtonPixels.h"
#include "ButtonPreview.h"
#include "Lifetime.h"
#include "MenuBase.h"
#include "OutlineStyle.h"
#include "PreviewTheme.h"
#include "ThemeChanges.h"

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
#include <optional>
#include <utility>

namespace x76c::style::examples
{
/** @brief 每次度量都要求 P 仅调用当前独立的 B 一次，并原样返回结果。 */
inline QSize measureCompactMenu(QPointer<MenuBase> installed,
                                OutlineStyle &proxy,
                                QPointer<MenuBase> compact,
                                const QStyleOptionMenuItem &menu,
                                const QSize &input)
{
    CHECK(installed && QApplication::style() == installed && compact && compact != installed &&
          proxy.baseStyle() == compact);
    const quint64 previous = compact->lastMenuCall().m_count;
    const quint64 standardCalls = installed->lastMenuCall().m_count;
    const QSize measured = proxy.sizeFromContents(QStyle::CT_MenuItem, &menu, input, nullptr);
    CHECK(installed && installed->lastMenuCall().m_count == standardCalls && QApplication::style() == installed);
    CHECK(compact && proxy.baseStyle() == compact);
    const MenuBase::Call record = compact->lastMenuCall();
    CHECK(record.m_count == previous + 1 && record.m_label == menu.text && record.m_input == input);
    CHECK(record.m_output == measured);
    return measured;
}

/** @brief 常规和高内容对照在主题切换前后都执行，排除仅转发调用却写死返回值。 */
inline void checkCompactMenu(QPointer<MenuBase> installed,
                             OutlineStyle &proxy,
                             QPointer<MenuBase> compact,
                             const QStyleOptionMenuItem &menu,
                             const QSize &input)
{
    CHECK(installed && compact);
    const quint64 previous = compact->lastMenuCall().m_count;
    const QSize measured = measureCompactMenu(installed, proxy, compact, menu, input);
    const MenuBase::Call record = compact->lastMenuCall();
    CHECK(measured == QSize(96, 24));
    const QSize standard = installed->sizeFromContents(QStyle::CT_MenuItem, &menu, input, nullptr);
    CHECK(standard == QSize(96, 32));
    const QSize tall(96, 37);
    CHECK(measureCompactMenu(installed, proxy, compact, menu, tall) == tall);
    CHECK(record.m_input == input && record.m_output == measured);
    qInfo("ADOPT-94 CT_MenuItem input=%dx%d A=%d P=%d B=%d B-calls=%llu",
          input.width(),
          input.height(),
          standard.height(),
          measured.height(),
          record.m_output.height(),
          static_cast<unsigned long long>(record.m_count - previous));
}

/** @brief 此预览从版本 0 起持续观察，每次真实发布应恰好收到一次通知。 */
inline void checkPreviewState(const ThemeContext &context,
                              const ThemeChanges &changes,
                              const ThemeState &expected,
                              quint64 revision)
{
    CHECK(context.revision() == revision);
    checkPreviewTheme(context, expected);
    CHECK(static_cast<quint64>(changes.count()) == revision);
}

/** @brief 由有权者交付独立紧凑实例 B；对照 A、B 的实际调用后，单独预览描边。 */
inline void previewProxy(QPointer<MenuBase> installed)
{
    CHECK(installed && installed == QApplication::style());
    Lifetime original(*installed);
    QStyleOptionMenuItem menu;
    menu.text = QStringLiteral("Open");
    const QSize input(96, 16);
    CHECK(QApplication::style()->sizeFromContents(QStyle::CT_MenuItem, &menu, input, nullptr) == QSize(96, 32));
    std::unique_ptr<MenuBase> base = std::make_unique<MenuBase>(MenuBase::Density::Compact);
    QPointer<MenuBase> compact = base.get();
    Lifetime baseLife(*compact);
    BaseDelivery delivery = deliverBase(std::move(base));
    CHECK(!base && delivery.m_report.qualified() && delivery.m_report.accepted());
    CHECK(delivery.m_report.delivered() && !delivery.m_report.diagnostic());
    std::unique_ptr<OutlineStyle> proxy = std::move(delivery.m_candidate);
    CHECK(proxy && compact && compact != installed && proxy->baseStyle() == compact);
    Lifetime proxyLife(*proxy);
    const ThemeState blue = previewTheme(QStringLiteral("#0000ff"), 2);
    ThemeContext context(blue);
    ThemeChanges changes(context);
    proxy->bind(context, QUuid::createUuid());
    CHECK(proxy->ready() && context.revision() == 0 && proxy->subscriptionCallbackCount() == 1);
    CHECK(proxy->adoption() && !proxy->adoption()->m_previousRevision);
    checkCompactMenu(installed, *proxy, compact, menu, input);

    qInfo("C1 menu delegation confirmed; independent outline");
    const ThemeState green = previewTheme(QStringLiteral("#00ff00"), 4);
    {
        ButtonPreview button(*proxy);
        checkOutline(button, Qt::blue, 2, Qt::white);
        CHECK(button.style()->pixelMetric(QStyle::PM_ButtonMargin, nullptr, &button) == 8);
        checkPreviewState(context, changes, blue, 0);
        // 宿主在独立预览中主动切换一次，不属于交接或清理。
        const ThemeSubmissionResult submitted = context.submit(green);
        CHECK(submitted.status() == ThemeSubmissionResult::Status::Changed && submitted.confirmedRevision() == 1);
        checkOutline(button, Qt::green, 4, Qt::white);
        CHECK(button.style()->pixelMetric(QStyle::PM_ButtonMargin, nullptr, &button) == 10);
        checkCompactMenu(installed, *proxy, compact, menu, input);
        CHECK(installed && QApplication::style() == installed && compact && proxy->baseStyle() == compact);
    }
    checkPreviewState(context, changes, green, 1);
    CHECK(original.count() == 0 && proxyLife.count() == 0 && baseLife.count() == 0);
    const std::optional<Adoption> active = proxy->adoption();
    CHECK(active && active->m_initialCount == 1 && active->m_changeCount == 1 && active->m_previousRevision == 0);
    CHECK(active->m_status == Adoption::Status::Adopted && active->m_active && active->m_active->m_revision == 1);
    // 关闭局部窗口不代表放弃。此时仍持有 P，交接事实和处置责任不会自动撤销。
    proxy.reset();
    CHECK(!compact && proxyLife.count() == 1 && baseLife.count() == 1);
    CHECK(delivery.m_report.accepted() && delivery.m_report.delivered());
    checkPreviewState(context, changes, green, 1);
    CHECK(installed && QApplication::style() == installed && original.count() == 0);
    CHECK(installed->sizeFromContents(QStyle::CT_MenuItem, &menu, input, nullptr) == QSize(96, 32));
    qInfo("C1 released A=%d P=%d B=%d revision=%llu changes=%d",
          original.count(),
          proxyLife.count(),
          baseLife.count(),
          static_cast<unsigned long long>(context.revision()),
          changes.count());
}
} // namespace x76c::style::examples
#endif // X76C_STYLE_EXAMPLES_MENUPREVIEW_H
