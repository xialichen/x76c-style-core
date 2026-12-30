#ifndef X76C_STYLE_EXAMPLES_FILLSTYLE_H
#define X76C_STYLE_EXAMPLES_FILLSTYLE_H

#include "Adoption.h"
#include "ButtonTokens.h"

#include <x76c/style/ThemeContext.h>
#include <x76c/style/ThemeState.h>

#include <QColor>
#include <QCommonStyle>
#include <QUuid>
#include <QtGlobal>

#include <optional>

class QPainter;
class QStyleOption;
class QWidget;

namespace x76c::style::examples
{
/** @brief 只要求强调色和文字色的普通按钮预览样式。可选 button.radius 仅影响绘制，不是布局约束。 */
class FillStyle final : public QCommonStyle
{
public:
    /** @brief 与上下文同在 GUI 线程。source 为宿主分配的上下文标识。初始同步不保证采用成功。 */
    FillStyle(ThemeContext &context, const QUuid &source, const ButtonTokens &tokens = {});

    /** @brief 取消本实例的订阅。可重复调用，不清除最近成功采用的状态和绘制依据。 */
    void unbind() noexcept
    {
        m_subscription.cancel();
    }

    /** @brief 取得本次采用或拒绝的完整结论。 */
    [[nodiscard]] Adoption adoption() const
    {
        return m_adoption;
    }

    /** @brief 取得最近实际采用的完整状态；首次采用前不得用于按钮预览。 */
    [[nodiscard]] std::optional<ThemeState> state() const
    {
        return m_state;
    }

    /** @brief 按已采用的强调色填充普通按钮，以文字色居中绘制标签。其他控件按 QCommonStyle 绘制。 */
    void drawControl(ControlElement element,
                     const QStyleOption *option,
                     QPainter *painter,
                     const QWidget *widget = nullptr) const override;

private:
    void consider(const ThemeState &state,
                  const QUuid &source,
                  quint64 revision,
                  const ThemeStateChange *change = nullptr);

    const ButtonTokens m_tokens;
    Adoption m_adoption;
    std::optional<ThemeState> m_state;
    QColor m_background;
    QColor m_text;
    double m_radius = 0.0;
    ThemeSubscription m_subscription;
};
} // namespace x76c::style::examples
#endif // X76C_STYLE_EXAMPLES_FILLSTYLE_H
