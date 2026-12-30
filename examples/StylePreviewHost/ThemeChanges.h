#ifndef X76C_STYLE_EXAMPLES_THEMECHANGES_H
#define X76C_STYLE_EXAMPLES_THEMECHANGES_H

#include <x76c/style/ThemeContext.h>

#include <QObject>

namespace x76c::style::examples
{
/** @brief 持续观察同线程上下文的实际变更通知，不依赖候选是否仍然存在。 */
class ThemeChanges final : public QObject
{
public:
    explicit ThemeChanges(ThemeContext &context)
    {
        initConnections(context);
    }

    int count() const
    {
        return m_count;
    }

private:
    void initConnections(ThemeContext &context)
    {
        QObject::connect(&context, &ThemeContext::sig_stateChanged, this, [this]() { ++m_count; });
    }

    int m_count = 0;
};
} // namespace x76c::style::examples

#endif // X76C_STYLE_EXAMPLES_THEMECHANGES_H
