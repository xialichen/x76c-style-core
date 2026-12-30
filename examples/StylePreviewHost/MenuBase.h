#ifndef X76C_STYLE_EXAMPLES_MENUBASE_H
#define X76C_STYLE_EXAMPLES_MENUBASE_H

#include <QCommonStyle>
#include <QIcon>
#include <QPainter>
#include <QRect>
#include <QSize>
#include <QString>
#include <QStyleOptionMenuItem>
#include <QtGlobal>

#include <algorithm>

class QWidget;

namespace x76c::style::examples
{
/** @brief 预览宿主的业务样式。每个实例独立选择菜单密度、记录普通菜单项度量。 */
class MenuBase final : public QCommonStyle
{
public:
    using QCommonStyle::polish;
    using QCommonStyle::unpolish;

    void polish(QPalette &palette) override
    {
        ++m_paletteCalls;
        QCommonStyle::polish(palette);
    }

    void unpolish(QApplication *application) override
    {
        ++m_removals;
        QCommonStyle::unpolish(application);
    }

    enum class Density
    {
        Standard,
        Compact
    };

    /** @brief 保留值而非借用菜单选项。计数为零时尚未收到菜单度量调用。 */
    struct Call final
    {
        quint64 m_count = 0;
        QString m_label;
        QSize m_input;
        QSize m_output;
    };

    struct Settings final
    {
        Density m_density = Density::Standard;
        bool m_animations = true;
        bool m_icons = true;
    };

    explicit MenuBase(Density density) : MenuBase(Settings{density}) {}

    explicit MenuBase(Settings settings, const QIcon &openIcon = {}) : m_settings(settings), m_openIcon(openIcon) {}

    QIcon standardIcon(StandardPixmap icon,
                       const QStyleOption *option = nullptr,
                       const QWidget *widget = nullptr) const override
    {
        if (icon == SP_DialogOpenButton && !m_openIcon.isNull())
        {
            return m_openIcon;
        }
        return QCommonStyle::standardIcon(icon, option, widget);
    }

    [[nodiscard]] Settings settings() const noexcept
    {
        return m_settings;
    }

    /** @brief 宿主只调整当前实例后续的度量，不改写其他样式或触发应用级刷新。 */
    void setDensity(Density density) noexcept
    {
        m_settings.m_density = density;
    }

    int styleHint(StyleHint hint,
                  const QStyleOption *option = nullptr,
                  const QWidget *widget = nullptr,
                  QStyleHintReturn *result = nullptr) const override
    {
        if (hint == SH_Widget_Animation_Duration)
        {
            return m_settings.m_animations ? 180 : 0;
        }
        return QCommonStyle::styleHint(hint, option, widget, result);
    }

    void drawControl(ControlElement element,
                     const QStyleOption *option,
                     QPainter *painter,
                     const QWidget *widget = nullptr) const override
    {
        const QStyleOptionMenuItem *item = qstyleoption_cast<const QStyleOptionMenuItem *>(option);
        if (element != CE_MenuItem || !item || item->menuItemType != QStyleOptionMenuItem::Normal ||
            item->icon.isNull())
        {
            QCommonStyle::drawControl(element, option, painter, widget);
            return;
        }
        QStyleOptionMenuItem text(*item);
        text.icon = QIcon();
        if (!m_settings.m_icons)
        {
            QCommonStyle::drawControl(element, &text, painter, widget);
            return;
        }
        const int extent = std::min({16, item->rect.height(), item->rect.width()});
        const QRect slot(item->rect.topLeft(), QSize(extent, item->rect.height()));
        text.rect = visualRect(item->direction, item->rect, item->rect.adjusted(extent, 0, 0, 0));
        QCommonStyle::drawControl(element, &text, painter, widget);
        item->icon.paint(painter,
                         visualRect(item->direction, item->rect, slot),
                         Qt::AlignCenter,
                         item->state & State_Enabled ? QIcon::Normal : QIcon::Disabled);
    }

    [[nodiscard]] Call lastMenuCall() const
    {
        return m_last;
    }

    /** @brief 保留内容宽度，标准和紧凑菜单项的最小高度分别为 32、24 个逻辑像素。 */
    QSize sizeFromContents(ContentsType type,
                           const QStyleOption *option,
                           const QSize &contents,
                           const QWidget *widget = nullptr) const override
    {
        const QStyleOptionMenuItem *menu = qstyleoption_cast<const QStyleOptionMenuItem *>(option);
        if (type != CT_MenuItem || !menu)
        {
            return QCommonStyle::sizeFromContents(type, option, contents, widget);
        }
        const int minimum = m_settings.m_density == Density::Compact ? 24 : 32;
        const QSize result(contents.width(), std::max(contents.height(), minimum));
        m_last = {m_last.m_count + 1, menu->text, contents, result};
        return result;
    }

    int m_paletteCalls = 0; ///< 只记录全局调色板处理，不计局部控件。
    int m_removals = 0;

private:
    Settings m_settings;
    QIcon m_openIcon;
    mutable Call m_last;
};
} // namespace x76c::style::examples
#endif // X76C_STYLE_EXAMPLES_MENUBASE_H
