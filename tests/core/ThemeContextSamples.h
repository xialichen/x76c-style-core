#ifndef X76C_TESTS_THEMECONTEXTSAMPLES_H
#define X76C_TESTS_THEMECONTEXTSAMPLES_H

#include <x76c/style/ThemePreparation.h>

namespace x76c::style::tests::contextSamples
{
inline const TokenId ACCENT = X76C_TOKEN_ID("color.accent");
inline const TokenId BACKGROUND = X76C_TOKEN_ID("color.background");
inline const TokenId RADIUS = X76C_TOKEN_ID("button.radius");
inline const TokenId BORDER = X76C_TOKEN_ID("border.width");

inline ThemeSnapshot contractedSnapshot(const QString &accent, const TokenId &sizeToken, int pixels)
{
    const Result<TypeId> color = TypeId::create(QStringLiteral("x76c.style"), QStringLiteral("Color"));
    const Result<TypeId> dimension = TypeId::create(QStringLiteral("x76c.style"), QStringLiteral("Dimension"));
    TokenContract contract;
    contract.m_items.emplace(ACCENT, TokenContract::Item{color.value(), true});
    contract.m_items.emplace(BACKGROUND, TokenContract::Item{color.value(), true});
    contract.m_items.emplace(sizeToken, TokenContract::Item{dimension.value(), true});
    return ThemePreparation::prepareDeclarations({{ACCENT, TokenDefinition::literal(accent)},
                                                  {BACKGROUND, TokenDefinition::literal(QStringLiteral("#ffffff"))},
                                                  {sizeToken, TokenDefinition::literal(pixels)}},
                                                 {},
                                                 {},
                                                 {{}, contract})
        .snapshot()
        .value();
}

inline ThemeSnapshot snapshotA()
{
    return contractedSnapshot(QStringLiteral("#0000ff"), RADIUS, 6);
}

inline ThemeSnapshot snapshotB()
{
    return contractedSnapshot(QStringLiteral("#00ff00"), BORDER, 2);
}
} // namespace x76c::style::tests::contextSamples
#endif // X76C_TESTS_THEMECONTEXTSAMPLES_H
