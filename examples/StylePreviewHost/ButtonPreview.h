#ifndef X76C_STYLE_EXAMPLES_BUTTONPREVIEW_H
#define X76C_STYLE_EXAMPLES_BUTTONPREVIEW_H

#include <QApplication>
#include <QColor>
#include <QCoreApplication>
#include <QEventLoop>
#include <QFont>
#include <QImage>
#include <QPaintEvent>
#include <QPalette>
#include <QPixmap>
#include <QPushButton>
#include <QString>
#include <QStyle>
#include <QTimer>
#include <QWindow>
#include <QtGlobal>

#define CHECK(condition)                                                                                               \
    do                                                                                                                 \
    {                                                                                                                  \
        if (!(condition))                                                                                              \
        {                                                                                                              \
            qFatal("%s:%d: %s", __FILE__, __LINE__, #condition);                                                       \
        }                                                                                                              \
    } while (false)

namespace x76c::style::examples
{
inline void prepareButtonPalette()
{
    QPalette palette = QApplication::palette();
    palette.setColor(QPalette::Highlight, QColor(255, 165, 0));
    palette.setColor(QPalette::Button, QColor(128, 128, 128));
    palette.setColor(QPalette::ButtonText, Qt::black);
    QApplication::setPalette(palette);
}

/** @brief 仅把借用的样式交给这个普通按钮，等待真实窗口绘制后再独立抓取按钮画面。 */
class ButtonPreview final : public QPushButton
{
public:
    explicit ButtonPreview(QStyle &style) : QPushButton(tr("H"))
    {
        setStyle(&style);
        buildUi();
    }

    QImage capture()
    {
        m_painted = false;
        show();
        QTimer timeout;
        timeout.setSingleShot(true);
        timeout.start(5000);
        while (!windowHandle()->isExposed() && timeout.isActive())
        {
            QCoreApplication::processEvents(QEventLoop::WaitForMoreEvents);
        }
        update();
        while (!m_painted && timeout.isActive())
        {
            QCoreApplication::processEvents(QEventLoop::WaitForMoreEvents);
        }
        CHECK(m_painted && windowHandle()->isExposed());
        const QImage pixels = grab().toImage();
        CHECK(!pixels.isNull());
        return pixels;
    }

private:
    void buildUi()
    {
        setAttribute(Qt::WA_ShowWithoutActivating);
        setFocusPolicy(Qt::NoFocus);
        setAttribute(Qt::WA_TransparentForMouseEvents);
        resize(200, 80);
        QFont label = font();
        label.setPixelSize(32);
        label.setBold(true);
        setFont(label);
    }

    void paintEvent(QPaintEvent *event) override
    {
        QPushButton::paintEvent(event);
        m_painted = windowHandle() && windowHandle()->isExposed();
    }

    bool m_painted = false;
};
} // namespace x76c::style::examples
#endif // X76C_STYLE_EXAMPLES_BUTTONPREVIEW_H
