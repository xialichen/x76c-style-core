#ifndef X76C_STYLE_EXAMPLES_BUTTONPIXELS_H
#define X76C_STYLE_EXAMPLES_BUTTONPIXELS_H

#include "ButtonPreview.h"

#include <QApplication>
#include <QColor>
#include <QImage>
#include <QString>
#include <QtGlobal>

namespace x76c::style::examples
{
/** @brief 只统计相对无字画面发生变化的完全覆盖像素，排除背景同色和抗锯齿边缘。 */
inline void checkText(ButtonPreview &button, const QImage &pixels, const QColor &expected)
{
    const QString label = button.text();
    CHECK(!label.isEmpty());
    button.setText(QString());
    const QImage blank = button.capture();
    button.setText(label);
    CHECK(blank.size() == pixels.size() && blank.devicePixelRatio() == pixels.devicePixelRatio());

    int foreground = 0;
    for (int y = pixels.height() / 4; y < 3 * pixels.height() / 4; ++y)
    {
        for (int x = pixels.width() * 2 / 5; x < pixels.width() * 3 / 5; ++x)
        {
            if (pixels.pixelColor(x, y) == expected && blank.pixelColor(x, y) != expected)
            {
                ++foreground;
            }
        }
    }
    qInfo("text=%s opaque pixels=%d", qPrintable(expected.name()), foreground);
    CHECK(foreground > 0);
}

/** @brief 在字形之外采样主体，再独立核对文字。 */
inline QColor checkFill(ButtonPreview &button, const QColor &expected, const QColor &text)
{
    const QImage pixels = button.capture();
    const QColor body = pixels.pixelColor(pixels.width() / 4, pixels.height() / 2);
    qInfo("Qt=%s platform=%s exposed=1 body=%s",
          qVersion(),
          qPrintable(QApplication::platformName()),
          qPrintable(body.name()));
    CHECK(body == expected);
    checkText(button, pixels, text);
    return body;
}

/** @brief 以物理像素核对四边和内沿，不能用样式自报的度量作为预期值。 */
inline QColor checkOutline(ButtonPreview &button, const QColor &accent, int logicalWidth, const QColor &text)
{
    const QImage pixels = button.capture();
    const int x = pixels.width() / 4;
    const int y = pixels.height() / 2;
    // 单独转换每条内沿的逻辑坐标。例如 1.25 倍下，2 像素的左右边可能分别占 3、2 个物理像素。
    const qreal scale = pixels.devicePixelRatio();
    const int start = qRound(logicalWidth * scale);
    const int right = qRound((button.width() - logicalWidth) * scale);
    const int bottom = qRound((button.height() - logicalWidth) * scale);
    qInfo("Qt=%s platform=%s exposed=1 dpr=%g edge=%s logical=%d left=%d right=%d top=%d bottom=%d",
          qVersion(),
          qPrintable(QApplication::platformName()),
          scale,
          qPrintable(pixels.pixelColor(0, y).name()),
          logicalWidth,
          start,
          pixels.width() - right,
          start,
          pixels.height() - bottom);
    for (int offset = 0; offset <= start; ++offset)
    {
        CHECK((pixels.pixelColor(offset, y) == accent) == (offset < start));
        CHECK((pixels.pixelColor(x, offset) == accent) == (offset < start));
    }
    for (int column = right - 1; column < pixels.width(); ++column)
    {
        CHECK((pixels.pixelColor(column, y) == accent) == (column >= right));
    }
    for (int row = bottom - 1; row < pixels.height(); ++row)
    {
        CHECK((pixels.pixelColor(x, row) == accent) == (row >= bottom));
    }
    CHECK(pixels.pixelColor(x, y) != accent);
    checkText(button, pixels, text);
    return pixels.pixelColor(0, y);
}
} // namespace x76c::style::examples
#endif // X76C_STYLE_EXAMPLES_BUTTONPIXELS_H
