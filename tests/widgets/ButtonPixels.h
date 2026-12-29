#ifndef X76C_STYLE_TESTS_BUTTONPIXELS_H
#define X76C_STYLE_TESTS_BUTTONPIXELS_H

#include "ButtonPreview.h"

#include <QApplication>
#include <QColor>
#include <QImage>
#include <QString>
#include <QtGlobal>

namespace x76c::style::tests
{
/** @brief 在中央字形查找完全覆盖的像素，避开抗锯齿边缘。 */
inline void checkText(const QImage &pixels, const QColor &expected)
{
    int foreground = 0;
    for (int y = pixels.height() / 4; y < 3 * pixels.height() / 4; ++y)
    {
        for (int x = pixels.width() * 2 / 5; x < pixels.width() * 3 / 5; ++x)
        {
            if (pixels.pixelColor(x, y) == expected)
            {
                ++foreground;
            }
        }
    }
    qInfo("text=%s opaque pixels=%d", qPrintable(expected.name()), foreground);
    CHECK(foreground > 0);
}

/** @brief 以物理像素核对四边和内沿，不能用样式自报的度量作为预期值。 */
inline void checkOutline(ButtonPreview &button, const QColor &accent, int logicalWidth, const QColor &text)
{
    const QImage pixels = button.capture();
    const int x = pixels.width() / 4;
    const int y = pixels.height() / 2;
    const int width = qRound(logicalWidth * pixels.devicePixelRatio());
    qInfo("Qt=%s platform=%s exposed=1 dpr=%g edge=%s logical=%d physical=%d",
          qVersion(),
          qPrintable(QApplication::platformName()),
          pixels.devicePixelRatio(),
          qPrintable(pixels.pixelColor(0, y).name()),
          logicalWidth,
          width);
    for (int offset = 0; offset <= width; ++offset)
    {
        const bool painted = offset < width;
        CHECK((pixels.pixelColor(offset, y) == accent) == painted);
        CHECK((pixels.pixelColor(pixels.width() - 1 - offset, y) == accent) == painted);
        CHECK((pixels.pixelColor(x, offset) == accent) == painted);
        CHECK((pixels.pixelColor(x, pixels.height() - 1 - offset) == accent) == painted);
    }
    CHECK(pixels.pixelColor(x, y) != accent);
    checkText(pixels, text);
}
} // namespace x76c::style::tests
#endif // X76C_STYLE_TESTS_BUTTONPIXELS_H
