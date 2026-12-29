#ifndef X76C_STYLE_THEMESTATECHANGE_H
#define X76C_STYLE_THEMESTATECHANGE_H

#include <x76c/style/ThemeChangeSet.h>
#include <x76c/style/ThemeState.h>

#include <QMetaType>
#include <QtGlobal>

#include <memory>
#include <utility>

namespace x76c::style
{
/** @brief 一次真实变更的只读记录。内容固定于提交时刻，不保留完整旧状态。 */
class ThemeStateChange final
{
public:
    /** @brief 本次差异所依据的版本。 */
    [[nodiscard]] quint64 previousRevision() const
    {
        return m_previousRevision;
    }

    /** @brief 本次提交生效的版本，不随后续提交变化。 */
    [[nodiscard]] quint64 currentRevision() const
    {
        return m_previousRevision + 1;
    }

    /** @brief 按值取得该版本的完整新状态，无需回查上下文。 */
    [[nodiscard]] ThemeState state() const
    {
        return m_state;
    }

    /** @brief 取得可独立保留的 Token 变更集副本，不包含外观标志。
     *  完整通知持有新状态；仅保留变更集不会延长快照、设计值或类型实现的生命周期。
     */
    [[nodiscard]] ThemeChangeSet changes() const
    {
        return m_changes;
    }

    /** @brief 本次提交是否改变了有效外观。 */
    [[nodiscard]] bool appearanceChanged() const
    {
        return m_appearanceChanged;
    }

private:
    friend class ThemeContext;

    ThemeStateChange(quint64 previousRevision, const ThemeState &state, ThemeChangeSet changes, bool appearanceChanged)
        : m_previousRevision(previousRevision), m_state(state), m_changes(std::move(changes)),
          m_appearanceChanged(appearanceChanged)
    {
    }

    quint64 m_previousRevision;
    ThemeState m_state;
    ThemeChangeSet m_changes;
    bool m_appearanceChanged;
};

/** @brief 可排队交付的不可变通知。上下文只发出非空载体，接收者可独立保留。 */
using ThemeStateChangePtr = std::shared_ptr<const ThemeStateChange>;
} // namespace x76c::style

Q_DECLARE_METATYPE(x76c::style::ThemeStateChangePtr)
#endif // X76C_STYLE_THEMESTATECHANGE_H
