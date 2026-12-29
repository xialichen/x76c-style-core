#include "Runtime.h"
#include <x76c/style/ThemePreparation.h>

#include <QCoreApplication>
#include <QtGlobal>

#include <atomic>
#include <utility>

namespace
{
using namespace x76c::style;
std::atomic<int> parseCalls{0};

std::pair<ThemeSnapshot, ThemeSnapshot> prepareColors()
{
    const Result<TypeId> elevation = TypeId::create(QStringLiteral("host.panel"), QStringLiteral("Elevation"));
    const Result<TypeId> color = TypeId::create(QStringLiteral("x76c.style"), QStringLiteral("Color"));
    if (!elevation.hasValue() || !color.hasValue())
    {
        qFatal("Invalid design type identifier");
    }
    const Result<DesignType> type = DesignType::custom<int, int>(
        elevation.value(),
        [](int value)
        {
            ++parseCalls;
            return Result<int>::success(value);
        },
        [](int left, int right) { return left == right; });
    TypeRegistryBuilder builder;
    if (!type.hasValue() || !builder.registerType(type.value()).hasValue())
    {
        qFatal("Elevation registration failed");
    }
    const TypeRegistry registry = builder.build();
    const auto prepare = [&registry, &color, &elevation](const QString &accent)
    {
        const ThemePreparationResult result = ThemePreparation::prepareDeclarations(
            {{X76C_TOKEN_ID("color.accent"), TokenDefinition::literal(accent, color.value())},
             {X76C_TOKEN_ID("panel.elevation"), TokenDefinition::literal(3, elevation.value())}},
            {},
            registry);
        if (!result.succeeded() || !result.snapshot())
        {
            qFatal("Color preparation failed");
        }
        return result.snapshot().value();
    };
    return {prepare(QStringLiteral("#0000ff")), prepare(QStringLiteral("#00ff00"))};
}
} // namespace

int main(int argc, char **argv)
{
    QCoreApplication application(argc, argv);
    const std::pair<x76c::style::ThemeSnapshot, x76c::style::ThemeSnapshot> colors = prepareColors();
    const int prepared = parseCalls.load();
    runtime::run(colors.first, colors.second, x76c::style::EffectiveAppearance::Light);
    if (prepared <= 0 || parseCalls.load() != prepared)
    {
        qFatal("Expected parsing only during preparation");
    }
    return 0;
}
