#ifndef X76C_STYLE_EXAMPLES_BUTTONSHADOW_H
#define X76C_STYLE_EXAMPLES_BUTTONSHADOW_H

#include <QColor>
#include <QImage>
#include <QLinearGradient>
#include <QObject>
#include <QPainter>
#include <QPoint>
#include <QPointer>
#include <QRect>
#include <QSize>
#include <QUuid>

namespace x76c::style::examples
{
/** @brief 宿主在 GUI 线程提供的当前绘制条件。提供方是借用的有效期标记，不延长其存活。 */
struct ShadowTarget final
{
    QSize m_size; ///< 逻辑尺寸。
    qreal m_devicePixelRatio = 0;
    QPointer<QObject> m_provider;
    bool m_authorized = false;        ///< 当前是否有权使用阴影。
    bool m_allowOtherSources = false; ///< 当前来源是否明确接受其他来源的独立资源。
};

/** @brief 描边示例的单份内阴影计算，不持有样式、主题或订阅。只在 GUI 线程使用。 */
class ButtonShadow final
{
public:
    /** @brief 在已经生成的独立透明度遮罩上着色。完成不等于允许投入当前绘制。 */
    void finish()
    {
        if (!m_finished && !m_image.isNull())
        {
            QPainter painter(&m_image);
            painter.setCompositionMode(QPainter::CompositionMode_SourceIn);
            painter.fillRect(QRect(QPoint(), m_inputs.m_target.m_size), m_inputs.m_color);
            m_finished = true;
        }
    }

private:
    friend class OutlineStyle;

    struct Inputs final
    {
        ShadowTarget m_target;
        QUuid m_source;
        QColor m_color;
        double m_radius;
    };

    explicit ButtonShadow(const Inputs &inputs)
        : m_inputs(inputs),
          m_image(inputs.m_target.m_size * inputs.m_target.m_devicePixelRatio, QImage::Format_ARGB32_Premultiplied)
    {
        if (m_image.isNull())
        {
            return;
        }
        m_image.setDevicePixelRatio(inputs.m_target.m_devicePixelRatio);
        m_image.fill(Qt::transparent);
        const int height = inputs.m_target.m_size.height();
        QLinearGradient falloff(0, height - inputs.m_radius, 0, height);
        falloff.setColorAt(0, Qt::transparent);
        falloff.setColorAt(1, Qt::black);
        QPainter painter(&m_image);
        painter.fillRect(QRect(QPoint(), inputs.m_target.m_size), falloff);
    }

    bool matches(const Inputs &current) const
    {
        const ShadowTarget &target = current.m_target;
        return m_finished && m_inputs.m_target.m_provider == target.m_provider &&
               (m_inputs.m_source == current.m_source || target.m_allowOtherSources) &&
               m_inputs.m_target.m_size == target.m_size &&
               m_inputs.m_target.m_devicePixelRatio == target.m_devicePixelRatio &&
               m_inputs.m_color == current.m_color && m_inputs.m_radius == current.m_radius;
    }

    Inputs m_inputs;
    QImage m_image;
    bool m_finished = false;
};
} // namespace x76c::style::examples
#endif // X76C_STYLE_EXAMPLES_BUTTONSHADOW_H
