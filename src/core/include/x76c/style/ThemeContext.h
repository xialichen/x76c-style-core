#ifndef X76C_STYLE_THEMECONTEXT_H
#define X76C_STYLE_THEMECONTEXT_H

#include <x76c/style/ThemeState.h>

#include <QObject>
#include <QtGlobal>

namespace x76c::style
{
/** @brief 由调用方独立持有的主题上下文。仅在所属线程访问；跨线程请交接已取得的状态值。 */
class ThemeContext final : public QObject
{
public:
    /** @brief 直接采用完整初始状态，不重新准备快照或推断外观。 */
    explicit ThemeContext(const ThemeState &initialState) : m_state(initialState) {}

    /** @brief 取得当前完整状态的副本，可在上下文销毁后继续读取。 */
    [[nodiscard]] ThemeState state() const
    {
        return m_state;
    }

    /** @brief 返回本上下文的状态版本，从零开始，不与其他上下文的版本比较。 */
    [[nodiscard]] quint64 revision() const
    {
        return m_revision;
    }

private:
    ThemeState m_state;
    quint64 m_revision = 0;
};
} // namespace x76c::style
#endif // X76C_STYLE_THEMECONTEXT_H
