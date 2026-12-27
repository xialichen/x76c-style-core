#include <x76c/style/TokenId.h>

namespace x76c::style
{
TokenId::TokenId(const char *name, QByteArray::size_type length) : m_name(name, length) {}

QString TokenId::toString() const
{
    return QString::fromLatin1(m_name.constData(), m_name.size());
}

QByteArray TokenId::toByteArray() const
{
    return m_name;
}
} // namespace x76c::style
