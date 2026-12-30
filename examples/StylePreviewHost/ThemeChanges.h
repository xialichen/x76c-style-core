#ifndef X76C_STYLE_EXAMPLES_THEMECHANGES_H
#define X76C_STYLE_EXAMPLES_THEMECHANGES_H

#include "ButtonPreview.h"
#include "PreviewTheme.h"

#include <x76c/style/ThemeContext.h>
#include <x76c/style/ThemeState.h>

#include <QObject>
#include <QtGlobal>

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

/** @brief 此预览从版本 0 起持续观察，每次真实发布应恰好收到一次通知。 */
inline void checkPreviewState(const ThemeContext &context,
                              const ThemeChanges &changes,
                              const ThemeState &expected,
                              quint64 revision)
{
    CHECK(context.revision() == revision);
    checkPreviewTheme(context, expected);
    CHECK(static_cast<quint64>(changes.count()) == revision);
}
} // namespace x76c::style::examples

#endif // X76C_STYLE_EXAMPLES_THEMECHANGES_H
