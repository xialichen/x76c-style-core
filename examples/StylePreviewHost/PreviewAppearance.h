#ifndef X76C_STYLE_EXAMPLES_PREVIEWAPPEARANCE_H
#define X76C_STYLE_EXAMPLES_PREVIEWAPPEARANCE_H

#include "ButtonPreview.h"
#include "MenuBase.h"

#include <QApplication>
#include <QCommonStyle>
#include <QCoreApplication>
#include <QEvent>
#include <QFont>
#include <QPalette>
#include <QPointer>
#include <QStyle>
#include <QWidget>
#include <QtGlobal>

namespace x76c::style::examples
{
/** @brief 单独的宿主选区色对照，不由预览样式发起。 */
void setHostControlPalette(const QPalette &palette);
/** @brief 由宿主主动改选样式，返回由 QApplication 持有的安装实例。 */
[[nodiscard]] QPointer<QStyle> installHostAlternative();

/** @brief 独立业务窗口；只观察全局外观事件，窗口曝光、普通重绘和预览按钮的局部事件不属于写入。 */
class PreviewAppearance final : public QWidget
{
public:
    /** @brief 由宿主安装指定密度的 A 并固定外观，返回非拥有式观测。 */
    QPointer<MenuBase> establish(MenuBase::Density density = MenuBase::Density::Standard)
    {
        return establish(MenuBase::Settings{density});
    }

    QPointer<MenuBase> establish(MenuBase::Settings settings);

    /** @brief 只在隔离专项中校验观察能力，不穿插进正常预览。 */
    void exerciseControls();

    /** @brief 独立宿主反例：换回同名新样式不能恢复原实例。执行后原基线失效。 */
    void exerciseStyleControl();

    void verify(const char *stage) const
    {
        flushChanges();
        CHECK(m_style && QApplication::style() == m_style && style() == m_style);
        CHECK(QApplication::font() == m_font && QApplication::palette() == m_palette);
        qInfo("isolation %s: style=%d font=%d palette=%d polish=%d uninstall=%d refresh=%d",
              stage,
              m_styleChanges,
              m_fontChanges,
              m_paletteChanges,
              m_style->m_paletteCalls,
              m_style->m_removals,
              m_refreshes);
        CHECK(m_styleChanges == 0 && m_fontChanges == 0 && m_paletteChanges == 0);
        CHECK(m_style->m_paletteCalls == 0 && m_style->m_removals == 0);
    }

protected:
    bool event(QEvent *event) override
    {
        if (event->type() == QEvent::StyleChange)
        {
            observe(QPointer<QStyle>(QApplication::style()), m_lastStyle, m_styleChanges);
        }
        else if (event->type() == QEvent::ApplicationFontChange)
        {
            observe(QApplication::font(), m_lastFont, m_fontChanges);
        }
        else if (event->type() == QEvent::ApplicationPaletteChange)
        {
            observe(QApplication::palette(), m_lastPalette, m_paletteChanges);
        }
        return QWidget::event(event);
    }

private:
    // 通知只触发采样；与前一次观察到的实际值比较，既识别中途改写也保留无变化刷新。
    template <typename T> void observe(const T &current, T &previous, int &transitions)
    {
        if (current == previous)
        {
            ++m_refreshes;
            return;
        }
        previous = current;
        ++transitions;
    }

    static void flushChanges()
    {
        QCoreApplication::sendPostedEvents(nullptr, QEvent::StyleChange);
        QCoreApplication::sendPostedEvents(nullptr, QEvent::ApplicationFontChange);
        QCoreApplication::sendPostedEvents(nullptr, QEvent::ApplicationPaletteChange);
    }

    void checkControls();

    QPointer<MenuBase> m_style;
    QFont m_font;
    QPalette m_palette;
    QPointer<QStyle> m_lastStyle;
    QFont m_lastFont;
    QPalette m_lastPalette;
    int m_refreshes = 0;
    int m_styleChanges = 0;
    int m_fontChanges = 0;
    int m_paletteChanges = 0;
};
} // namespace x76c::style::examples

#endif // X76C_STYLE_EXAMPLES_PREVIEWAPPEARANCE_H
