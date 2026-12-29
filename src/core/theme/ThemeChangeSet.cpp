#include <x76c/style/ThemeChangeSet.h>
#include <x76c/style/ThemeSnapshot.h>

#include "NativeEquality.h"

#include <algorithm>
#include <memory>
#include <variant>

namespace x76c::style
{
ThemeChangeSet ThemeChangeSet::compare(const ThemeSnapshot &from, const ThemeSnapshot &to)
{
    // 扩展比较器可能重入并释放两个快照，遍历期间独立保留两端。
    const std::shared_ptr<const ThemeSnapshot::Values> left = from.m_values;
    const std::shared_ptr<const ThemeSnapshot::Values> right = to.m_values;
    ThemeChangeSet changes;
    if (left == right)
    {
        return changes;
    }

    using Value = ThemeSnapshot::Values::mapped_type;
    const auto equal = [](const Value &a, const Value &b)
    {
        if (a.index() != b.index())
        {
            return false;
        }
        if (const DesignValue *design = std::get_if<DesignValue>(&a))
        {
            return *design == std::get<DesignValue>(b);
        }
        return detail::sameNativeValue(*std::get<ThemeSnapshot::Native>(a), *std::get<ThemeSnapshot::Native>(b));
    };

    ThemeSnapshot::Values::const_iterator before = left->begin();
    ThemeSnapshot::Values::const_iterator after = right->begin();
    while (before != left->end() || after != right->end())
    {
        if (after == right->end() || (before != left->end() && before->first < after->first))
        {
            changes.m_entries.emplace_back(before->first, Kind::Removed);
            ++before;
        }
        else if (before == left->end() || after->first < before->first)
        {
            changes.m_entries.emplace_back(after->first, Kind::Added);
            ++after;
        }
        else
        {
            if (!equal(before->second, after->second))
            {
                changes.m_entries.emplace_back(before->first, Kind::Modified);
            }
            ++before;
            ++after;
        }
    }
    return changes;
}

std::optional<ThemeChangeSet::Kind> ThemeChangeSet::kind(const TokenId &id) const
{
    // 两端按标识归并，记录内部保持有序。
    const std::vector<Entry>::const_iterator found =
        std::lower_bound(m_entries.begin(),
                         m_entries.end(),
                         id,
                         [](const Entry &entry, const TokenId &key) { return entry.first < key; });
    if (found == m_entries.end() || found->first != id)
    {
        return std::nullopt;
    }
    return found->second;
}
} // namespace x76c::style
