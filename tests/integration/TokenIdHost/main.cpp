#include <x76c/style/TokenId.h>

int main()
{
    const x76c::style::TokenId id = X76C_TOKEN_ID("color.primary");
    return id.toString() == QStringLiteral("color.primary") && id.toByteArray() == QByteArrayLiteral("color.primary")
               ? 0
               : 1;
}
