#include "Runtime.h"
#include <x76c/style/ThemePreparation.h>

#include <QCoreApplication>
#include <QtGlobal>

#include <atomic>
#include <utility>
#include <vector>

namespace
{
using namespace x76c::style;
std::atomic<int> parseCalls{0};

ThemeSnapshot prepare(std::vector<ThemeDefinition::Entry> entries, const TypeRegistry &registry = {})
{
    const ThemePreparationResult result = ThemePreparation::prepareDeclarations(std::move(entries), {}, registry);
    if (!result.succeeded() || !result.snapshot())
    {
        qFatal("Color preparation failed");
    }
    return result.snapshot().value();
}

std::pair<ThemeSnapshot, ThemeSnapshot> prepareColors(const TypeId &color)
{
    const Result<TypeId> elevation = TypeId::create(QStringLiteral("host.panel"), QStringLiteral("Elevation"));
    if (!elevation.hasValue())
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
    const auto preparePanel = [&registry, &color, &elevation](const QString &accent)
    {
        return prepare({{X76C_TOKEN_ID("color.accent"), TokenDefinition::literal(accent, color)},
                        {X76C_TOKEN_ID("panel.elevation"), TokenDefinition::literal(3, elevation.value())}},
                       registry);
    };
    return {preparePanel(QStringLiteral("#0000ff")), preparePanel(QStringLiteral("#00ff00"))};
}
} // namespace

int main(int argc, char **argv)
{
    QCoreApplication application(argc, argv);
    const Result<TypeId> color = TypeId::create(QStringLiteral("x76c.style"), QStringLiteral("Color"));
    if (!color.hasValue())
    {
        qFatal("Invalid color identifier");
    }
    const std::pair<ThemeSnapshot, ThemeSnapshot> colors = prepareColors(color.value());
    const ThemeSnapshot blue =
        prepare({{X76C_TOKEN_ID("accent"), TokenDefinition::literal(QStringLiteral("#0000ff"), color.value())}});
    const ThemeSnapshot green =
        prepare({{X76C_TOKEN_ID("accent"), TokenDefinition::literal(QStringLiteral("#00ff00"), color.value())}});
    const int prepared = parseCalls.load();
    runtime::run(colors.first, colors.second, x76c::style::EffectiveAppearance::Light);
    runtime::verifySlowCancellation(blue, green);
    if (prepared <= 0 || parseCalls.load() != prepared)
    {
        qFatal("Expected parsing only during preparation");
    }
    return 0;
}
