#ifndef X76C_TESTS_FAILINGACCENT_H
#define X76C_TESTS_FAILINGACCENT_H

#include <x76c/style/ThemePreparation.h>

#include <atomic>
#include <functional>
#include <memory>
#include <utility>
#include <vector>

namespace x76c::style::tests
{
// 同一类型定义按真实颜色判等；仅在指定的一次比较中模拟实现异常。
class FailingAccent final
{
public:
    explicit FailingAccent(const std::function<void()> &onCompare = {})
    {
        const auto equal = [fail = m_fail, onCompare](const Color &left, const Color &right)
        {
            if (onCompare)
            {
                onCompare();
            }
            if (fail->exchange(false))
            {
                throw ComparisonFailure{};
            }
            return left == right;
        };
        const Result<DesignType> type =
            DesignType::custom<ColorInput<ColorInteger>, Color>(m_id.value(), Color::from8Bit, equal);
        const Result<DesignType> registered = m_builder.registerType(type.value());
        if (!registered.hasValue())
        {
            qFatal("Failed to register accent color");
        }
    }

    ThemeSnapshot snapshot(const ColorInput<ColorInteger> &color, std::vector<ThemeDefinition::Entry> other = {}) const
    {
        other.push_back({X76C_TOKEN_ID("accent"), TokenDefinition::literal(color, m_id.value())});
        return ThemePreparation::prepareDeclarations(std::move(other), {}, m_builder.build()).snapshot().value();
    }

    void failNextComparison()
    {
        m_fail->store(true);
    }

private:
    struct ComparisonFailure final
    {
    };

    std::shared_ptr<std::atomic_bool> m_fail = std::make_shared<std::atomic_bool>(false);
    Result<TypeId> m_id = TypeId::create(QStringLiteral("example"), QStringLiteral("AccentColor"));
    TypeRegistryBuilder m_builder;
};
} // namespace x76c::style::tests
#endif // X76C_TESTS_FAILINGACCENT_H
