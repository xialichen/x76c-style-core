#include <x76c/style/ThemeStateReconciliation.h>

#include <x76c/style/ThemeState.h>
#include <x76c/style/ThemeStateChange.h>

namespace x76c::style::ThemeStateReconciliation
{
Continuity assess(const ThemeStateChange &change, Delivery delivery, std::optional<AdoptedRevision> adopted) noexcept
{
    if (delivery != Delivery::Current)
    {
        return Continuity::Inapplicable;
    }
    if (!adopted)
    {
        return Continuity::NoAdoption;
    }
    if (adopted->m_source == Source::Different)
    {
        return Continuity::DifferentSource;
    }
    if (adopted->m_source != Source::Same || !adopted->m_revision)
    {
        return Continuity::UnknownBaseline;
    }
    if (change.currentRevision() < *adopted->m_revision)
    {
        return Continuity::Stale;
    }
    if (change.currentRevision() == *adopted->m_revision)
    {
        return Continuity::Duplicate;
    }
    return *adopted->m_revision == change.previousRevision() ? Continuity::Continuous : Continuity::Gap;
}

Difference compare(const ThemeState &adopted, const ThemeState &target)
{
    return {ThemeChangeSet::compare(adopted.snapshot(), target.snapshot()),
            adopted.appearance() != target.appearance()};
}
} // namespace x76c::style::ThemeStateReconciliation
