#ifndef X76C_STYLE_EXAMPLES_BUSINESSSTYLEHOST_PALETTECHECKS_H
#define X76C_STYLE_EXAMPLES_BUSINESSSTYLEHOST_PALETTECHECKS_H

#include <QBrush>
#include <QColor>
#include <QColorSpace>
#include <QImage>
#include <QPalette>
#include <QTransform>

#include <optional>

namespace x76c::style::examples
{
// 提交记录独立保存像素，不能用 Qt 的纹理缓存标识判断画刷内容。
inline bool matchesSubmission(const std::optional<QPalette> &submitted, const QPalette &expected)
{
    if (!submitted || submitted->currentColorGroup() != expected.currentColorGroup())
    {
        return false;
    }
    for (int group = QPalette::Active; group < QPalette::NColorGroups; ++group)
    {
        for (int role = QPalette::WindowText; role < QPalette::NColorRoles; ++role)
        {
            const QPalette::ColorGroup colorGroup = static_cast<QPalette::ColorGroup>(group);
            const QPalette::ColorRole colorRole = static_cast<QPalette::ColorRole>(role);
            const QBrush &record = submitted->brush(colorGroup, colorRole);
            const QBrush &original = expected.brush(colorGroup, colorRole);
            if (original.style() != Qt::TexturePattern)
            {
                if (record != original)
                {
                    return false;
                }
                continue;
            }
            const QImage pixels = record.textureImage();
            const QImage source = original.textureImage();
            if (record.style() != Qt::TexturePattern || record.color() != original.color() ||
                record.transform() != original.transform() || pixels != source ||
                pixels.colorSpace() != source.colorSpace() || pixels.devicePixelRatio() != source.devicePixelRatio())
            {
                return false;
            }
        }
    }
    return true;
}
} // namespace x76c::style::examples
#endif // X76C_STYLE_EXAMPLES_BUSINESSSTYLEHOST_PALETTECHECKS_H
