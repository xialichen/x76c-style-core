#ifndef X76C_STYLE_EXAMPLES_PREVIEWTHEME_H
#define X76C_STYLE_EXAMPLES_PREVIEWTHEME_H

#include "ButtonPreview.h"

#include <x76c/style/Result.h>
#include <x76c/style/ThemeChangeSet.h>
#include <x76c/style/ThemeContext.h>
#include <x76c/style/ThemeDefinition.h>
#include <x76c/style/ThemePreparation.h>
#include <x76c/style/ThemeSnapshot.h>
#include <x76c/style/ThemeState.h>
#include <x76c/style/TokenId.h>
#include <x76c/style/TypeRegistry.h>

#include <QString>
#include <optional>
#include <vector>

namespace x76c::style::examples
{
inline TypeId previewType(const QString &name)
{
    const Result<TypeId> type = TypeId::create(QStringLiteral("x76c.style"), name);
    return type.value();
}

/** @brief 两个颜色必需，宽度可以省略；是否接受缺值由各实例决定。 */
inline ThemePreparationOptions previewOptions()
{
    const TokenId accentToken = X76C_TOKEN_ID("color.accent");
    const TokenId text = X76C_TOKEN_ID("color.text");
    const TokenId border = X76C_TOKEN_ID("border.width");
    const TypeId color = previewType(QStringLiteral("Color"));
    const TypeId dimension = previewType(QStringLiteral("Dimension"));
    TokenContract contract;
    contract.m_items[accentToken] = {color, true};
    contract.m_items[text] = {color, true};
    contract.m_items[border] = {dimension, false};
    ThemePreparationOptions options;
    options.m_contract = contract;
    return options;
}

inline ThemeState previewTheme(const QString &accent,
                               std::optional<int> width,
                               const QString &textColor = QStringLiteral("#ffffff"))
{
    const TokenId accentToken = X76C_TOKEN_ID("color.accent");
    const TokenId text = X76C_TOKEN_ID("color.text");
    const TokenId border = X76C_TOKEN_ID("border.width");
    std::vector<ThemeDefinition::Entry> entries = {{accentToken, TokenDefinition::literal(accent)},
                                                   {text, TokenDefinition::literal(textColor)}};
    if (width)
    {
        entries.emplace_back(border, TokenDefinition::literal(*width));
    }
    const ThemePreparationResult result = ThemePreparation::prepareDeclarations(entries, {}, {}, previewOptions());
    CHECK(result.succeeded() && result.snapshot());
    return ThemeState(result.snapshot().value(), EffectiveAppearance::Light);
}

/** @brief 以完整状态核对预览上下文，不把提交结果、候选状态或独立快照当作当前状态。 */
inline void checkPreviewTheme(const ThemeContext &context, const ThemeState &expected)
{
    const ThemeState actual = context.state();
    CHECK(actual.appearance() == expected.appearance());
    CHECK(ThemeChangeSet::compare(actual.snapshot(), expected.snapshot()).isEmpty());
}

} // namespace x76c::style::examples
#endif // X76C_STYLE_EXAMPLES_PREVIEWTHEME_H
