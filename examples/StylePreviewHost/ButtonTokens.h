#ifndef X76C_STYLE_EXAMPLES_BUTTONTOKENS_H
#define X76C_STYLE_EXAMPLES_BUTTONTOKENS_H

#include <x76c/style/TokenId.h>

namespace x76c::style::examples
{
/** @brief 示例样式显式约定的按钮标识，不是通用别名。填充只读取颜色，描边另要求宽度。 */
struct ButtonTokens final
{
    TokenId m_accent = X76C_TOKEN_ID("color.accent");
    TokenId m_text = X76C_TOKEN_ID("color.text");
    TokenId m_width = X76C_TOKEN_ID("border.width");
};
} // namespace x76c::style::examples
#endif // X76C_STYLE_EXAMPLES_BUTTONTOKENS_H
