#ifndef X76C_STYLE_EXAMPLES_LIFETIME_H
#define X76C_STYLE_EXAMPLES_LIFETIME_H

#include <QObject>

namespace x76c::style::examples
{
/** @brief 按实例观察 Qt 销毁通知；不持有被观察对象，也不依赖多个对象的销毁顺序。 */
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
} // namespace x76c::style::examples

#endif // X76C_STYLE_EXAMPLES_LIFETIME_H
