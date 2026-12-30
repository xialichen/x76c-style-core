#ifndef X76C_STYLE_TESTS_BASEDELIVERYTEST_H
#define X76C_STYLE_TESTS_BASEDELIVERYTEST_H

#include <QObject>
#include <QString>
#include <memory>
#include <x76c/style/ThemeSubmissionResult.h>

class QStyle;

namespace x76c::style
{
class ThemeContext;
class ThemeState;
} // namespace x76c::style

namespace x76c::style::examples
{
/** @brief 仅由宿主调用真正的 Qt 创建途径，便于排除样式侧未授权的工厂调用。 */
[[nodiscard]] std::unique_ptr<QStyle> createHostStyle(const QString &name);

class PreviewAppearance;

/** @brief 由宿主显式计数并提交；不向候选提供此入口。 */
struct HostSubmissions final
{
    [[nodiscard]] ThemeSubmissionResult submit(ThemeContext &context, const ThemeState &state);
    int m_count = 0;
};

class Lifetime final : public QObject
{
public:
    explicit Lifetime(const QObject &instance)
    {
        initConnections(instance);
    }

    int count() const
    {
        return m_count;
    }

private:
    void initConnections(const QObject &instance)
    {
        QObject::connect(&instance, &QObject::destroyed, this, [this]() { ++m_count; });
    }

    int m_count = 0;
};

void testCurrentImplementation();
void testRequiredSettings();
void testIndependentDensity();
void testActiveMenu();
void testBaseDelivery(PreviewAppearance &appearance);
} // namespace x76c::style::examples
#endif // X76C_STYLE_TESTS_BASEDELIVERYTEST_H
