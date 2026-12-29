#ifndef X76C_STYLE_NATIVEEQUALITY_H
#define X76C_STYLE_NATIVEEQUALITY_H

#include <any>

namespace x76c::style::detail
{
// 仅在原生存储类型一致且内容可确认相等时返回真。共享载荷不代表可判等。
bool sameNativeValue(const std::any &left, const std::any &right);
} // namespace x76c::style::detail
#endif // X76C_STYLE_NATIVEEQUALITY_H
