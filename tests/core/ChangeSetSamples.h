#ifndef X76C_TESTS_CHANGESETSAMPLES_H
#define X76C_TESTS_CHANGESETSAMPLES_H

#include <x76c/style/ThemePreparation.h>

#include <vector>

namespace x76c::style::tests::samples
{
inline const TokenId ACCENT = X76C_TOKEN_ID("accent");
inline const TokenId BACKGROUND = X76C_TOKEN_ID("button.background");
inline const TokenId RADIUS = X76C_TOKEN_ID("button.radius");
inline const TokenId ANIMATION = X76C_TOKEN_ID("animation.duration");
inline const TokenId BORDER = X76C_TOKEN_ID("border.width");

inline TypeId builtIn(const QString &name)
{
    const Result<TypeId> type = TypeId::create(QStringLiteral("x76c.style"), name);
    return type.value();
}

inline std::vector<ThemeDefinition::Entry> declarationsA()
{
    return {{ACCENT, TokenDefinition::literal(QStringLiteral("#0000ff"), builtIn(QStringLiteral("Color")))},
            {BACKGROUND, TokenDefinition::reference(ACCENT)},
            {RADIUS, TokenDefinition::literal(6, builtIn(QStringLiteral("Dimension")))},
            {ANIMATION, TokenDefinition::literal(150, builtIn(QStringLiteral("Duration")))}};
}

inline ThemeSnapshot snapshotA(const std::vector<std::vector<ThemeLayer::Entry>> &layers = {})
{
    return ThemePreparation::prepareDeclarations(declarationsA(), layers).snapshot().value();
}

inline std::vector<ThemeDefinition::Entry> declarationsB()
{
    const TypeId dimension = builtIn(QStringLiteral("Dimension"));
    return {{ACCENT, TokenDefinition::literal(QStringLiteral("#800080"), builtIn(QStringLiteral("Color")))},
            {BACKGROUND, TokenDefinition::reference(ACCENT)},
            {RADIUS, TokenDefinition::literal(6.0, dimension)},
            {BORDER, TokenDefinition::literal(2, dimension)}};
}

inline ThemeSnapshot snapshotB(const std::vector<std::vector<ThemeLayer::Entry>> &layers = {})
{
    return ThemePreparation::prepareDeclarations(declarationsB(), layers).snapshot().value();
}
} // namespace x76c::style::tests::samples
#endif // X76C_TESTS_CHANGESETSAMPLES_H
