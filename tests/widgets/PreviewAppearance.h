#ifndef X76C_STYLE_TESTS_PREVIEWAPPEARANCE_H
#define X76C_STYLE_TESTS_PREVIEWAPPEARANCE_H

#include "ButtonPreview.h"

#include <QApplication>
#include <QBrush>
#include <QColor>
#include <QCommonStyle>
#include <QCoreApplication>
#include <QEvent>
#include <QFont>
#include <QImage>
#include <QPalette>
#include <QPointer>
#include <QStyle>
#include <QWidget>
#include <QtGlobal>

namespace x76c::style::tests
{
/** @brief 只记录应用调色板处理及应用样式卸载，不把预览控件的 polish 计入全局操作。 */
class PreviewBusinessStyle final : public QCommonStyle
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

    int m_paletteCalls = 0;
    int m_removals = 0;
};

/** @brief 独立业务窗口；只观察全局外观事件，窗口曝光、普通重绘和预览按钮的局部事件不属于写入。 */
class PreviewAppearance final : public QWidget
{
public:
    void establish()
    {
        setAttribute(Qt::WA_ShowWithoutActivating);
        show();
        QApplication::setStyle(new QCommonStyle());
        m_styleChanges = 0;
        m_style = new PreviewBusinessStyle();
        QApplication::setStyle(m_style);
        CHECK(m_styleChanges > 0 && QApplication::style() == m_style);

        QFont font = QApplication::font();
        font.setPixelSize(19);
        QApplication::setFont(font);
        prepareButtonPalette();
        QImage texture(2, 2, QImage::Format_RGB32);
        texture.fill(Qt::magenta);
        texture.setPixelColor(0, 0, Qt::cyan);
        QPalette palette = QApplication::palette();
        palette.setBrush(QPalette::Disabled, QPalette::Button, QBrush(texture));
        palette.setColor(QPalette::Inactive, QPalette::Highlight, Qt::darkYellow);
        QApplication::setPalette(palette);
        flushChanges();
        m_font = QApplication::font();
        m_palette = QApplication::palette();
        CHECK(m_font.pixelSize() == 19 && m_palette == palette);
        checkControls();
        m_styleChanges = m_fontChanges = m_paletteChanges = 0;
        m_style->m_paletteCalls = 0;
        m_refreshes = 0;
        verify("baseline");
        for (QEvent::Type type : {QEvent::StyleChange, QEvent::ApplicationFontChange, QEvent::ApplicationPaletteChange})
        {
            QEvent refresh(type);
            QCoreApplication::sendEvent(this, &refresh);
        }
        verify("refresh-only");
        CHECK(m_refreshes >= 3);
        m_refreshes = 0;
    }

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

    void checkControls()
    {
        m_fontChanges = m_paletteChanges = 0;
        m_style->m_paletteCalls = 0;
        QFont other = m_font;
        other.setPixelSize(24);
        QPalette altered = m_palette;
        altered.setColor(QPalette::Active, QPalette::Highlight, Qt::red);
        QApplication::setFont(other);
        QApplication::setPalette(altered);
        flushChanges();
        CHECK(QApplication::font() != m_font && QApplication::palette() != m_palette);
        QApplication::setFont(m_font);
        QApplication::setPalette(m_palette);
        flushChanges();
        qInfo("isolation control: style=%d font=%d palette=%d polish=%d",
              m_styleChanges,
              m_fontChanges,
              m_paletteChanges,
              m_style->m_paletteCalls);
        CHECK(m_fontChanges >= 2 && m_paletteChanges >= 2 && m_style->m_paletteCalls >= 2);
    }

    QPointer<PreviewBusinessStyle> m_style;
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
} // namespace x76c::style::tests

#endif // X76C_STYLE_TESTS_PREVIEWAPPEARANCE_H
