#include "Inspector.h"
#include <cstdio>
#include <optional>
#include <typeindex>
#include <variant>

namespace inspector
{
using namespace x76c::style;

namespace
{
QString display(const ThemeSnapshot &snapshot, const TokenId &id, const std::optional<ThemeSnapshot::ActualType> &type)
{
    if (!type)
    {
        return QStringLiteral("-");
    }
    if (const std::type_index *native = std::get_if<std::type_index>(&*type))
    {
        if (*native == std::type_index(typeid(int)))
        {
            return QString::number(snapshot.nativeValue<int>(id).value());
        }
        return QString::fromLatin1(native->name());
    }
    const DesignValue value = snapshot.designValue(id).value();
    if (const std::optional<Color> color = value.asColor())
    {
        const QChar zero = QLatin1Char('0');
        return QStringLiteral("#%1%2%3")
            .arg(color->red() / 257, 2, 16, zero)
            .arg(color->green() / 257, 2, 16, zero)
            .arg(color->blue() / 257, 2, 16, zero);
    }
    if (const std::optional<Dimension> dimension = value.asDimension())
    {
        return QString::number(dimension->pixels()) + QStringLiteral(" px");
    }
    if (const std::optional<Duration> duration = value.asDuration())
    {
        return QString::number(duration->milliseconds()) + QStringLiteral(" ms");
    }
    const TypeId &design = std::get<TypeId>(*type);
    return design.nameSpace() + QStringLiteral("::") + design.localName();
}

const char *label(std::optional<ThemeChangeSet::Kind> kind)
{
    if (!kind)
    {
        return "-";
    }
    switch (*kind)
    {
        case ThemeChangeSet::Kind::Added:
            return "Added";
        case ThemeChangeSet::Kind::Removed:
            return "Removed";
        case ThemeChangeSet::Kind::Modified:
            return "Modified";
    }
    return "?";
}
} // namespace

Report inspect(const ThemeSnapshot &before, const ThemeSnapshot &after)
{
    Report report{{}, ThemeChangeSet::compare(before, after)};
    for (const ThemeSnapshot *snapshot : {&before, &after})
    {
        for (const TokenId &id : snapshot->tokenIds())
        {
            report.m_rows.try_emplace(id);
        }
    }
    std::puts("Token | Before | After | Change");
    for (auto &[id, row] : report.m_rows)
    {
        row.m_beforeType = before.actualType(id);
        row.m_afterType = after.actualType(id);
        row.m_before = display(before, id, row.m_beforeType);
        row.m_after = display(after, id, row.m_afterType);
        std::printf("%s | %s | %s | %s\n",
                    id.toByteArray().constData(),
                    qPrintable(row.m_before),
                    qPrintable(row.m_after),
                    label(report.m_changes.kind(id)));
    }
    return report;
}
} // namespace inspector
