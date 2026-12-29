#include <x76c/style/Result.h>
#include <x76c/style/ThemeChangeSet.h>
#include <x76c/style/ThemeContext.h>
#include <x76c/style/ThemeDefinition.h>
#include <x76c/style/ThemePreparation.h>
#include <x76c/style/ThemeState.h>
#include <x76c/style/ThemeStateChange.h>
#include <x76c/style/ThemeStateReconciliation.h>
#include <x76c/style/ThemeSubmissionResult.h>
#include <x76c/style/TokenId.h>
#include <x76c/style/TypeRegistry.h>

#include <QObject>
#include <QString>
#include <QtGlobal>

#include <optional>
#include <vector>

#define CHECK(condition)                                                                                               \
    do                                                                                                                 \
    {                                                                                                                  \
        if (!(condition))                                                                                              \
        {                                                                                                              \
            qFatal("%s:%d: %s", __FILE__, __LINE__, #condition);                                                       \
        }                                                                                                              \
    } while (false)

namespace
{
using namespace x76c::style;
using namespace x76c::style::ThemeStateReconciliation;
using Kind = ThemeChangeSet::Kind;
const TokenId ACCENT = X76C_TOKEN_ID("color.accent");
const TokenId WIDTH = X76C_TOKEN_ID("border.width");

ThemeState state(const QString &accent, std::optional<int> width, EffectiveAppearance appearance)
{
    const Result<TypeId> color = TypeId::create(QStringLiteral("x76c.style"), QStringLiteral("Color"));
    std::vector<ThemeDefinition::Entry> entries{{ACCENT, TokenDefinition::literal(accent, color.value())}};
    if (width)
    {
        const Result<TypeId> dimension = TypeId::create(QStringLiteral("x76c.style"), QStringLiteral("Dimension"));
        entries.emplace_back(WIDTH, TokenDefinition::literal(*width, dimension.value()));
    }
    return ThemeState(ThemePreparation::prepareDeclarations(entries).snapshot().value(), appearance);
}

void checkContinuity()
{
    const ThemeState green = state(QStringLiteral("#00ff00"), 2, EffectiveAppearance::Dark);
    const ThemeState blue = state(QStringLiteral("#0000ff"), std::nullopt, EffectiveAppearance::Light);
    ThemeContext context(blue);
    for (int i = 0; i < 7; ++i)
    {
        CHECK(context.submit(i % 2 == 0 ? green : blue).status() == ThemeSubmissionResult::Status::Changed);
    }
    QObject receiver;
    std::vector<ThemeStateChangePtr> notifications;
    const ThemeSubscription subscription = context.subscribe(
        receiver,
        [](ThemeState, quint64 revision) { CHECK(revision == 7); },
        [&notifications](ThemeStateChangePtr change) { notifications.push_back(change); });
    const AdoptedRevision adopted{Source::Same, context.revision()};
    CHECK(context.submit(blue).confirmedRevision() == 8);
    CHECK(notifications.size() == 1);
    const ThemeStateChange &first = *notifications.front();
    CHECK(assess(first, Delivery::Current, adopted) == Continuity::Continuous);
    CHECK(first.changes().kind(ACCENT) == Kind::Modified);
    CHECK(first.changes().kind(WIDTH) == Kind::Removed);
    CHECK(first.appearanceChanged());
    CHECK(assess(first, Delivery::Unverified, adopted) == Continuity::Inapplicable);
    CHECK(assess(first, Delivery::Current, std::nullopt) == Continuity::NoAdoption);
    CHECK(assess(first, Delivery::Current, AdoptedRevision{Source::Different, 7}) == Continuity::DifferentSource);
    CHECK(assess(first, Delivery::Current, AdoptedRevision{Source::Different, 8}) == Continuity::DifferentSource);
    CHECK(assess(first, Delivery::Current, AdoptedRevision{Source::Unknown, 7}) == Continuity::UnknownBaseline);
    CHECK(assess(first, Delivery::Current, AdoptedRevision{Source::Same, std::nullopt}) == Continuity::UnknownBaseline);

    const ThemeState missingWidth = state(QStringLiteral("#800080"), std::nullopt, EffectiveAppearance::Light);
    const ThemeState purple = state(QStringLiteral("#800080"), 4, EffectiveAppearance::Light);
    CHECK(context.submit(missingWidth).confirmedRevision() == 9);
    CHECK(context.submit(purple).confirmedRevision() == 10);
    CHECK(notifications.size() == 3);
    const ThemeStateChange &last = *notifications.back();
    const AdoptedRevision current{Source::Same, 10};
    CHECK(assess(first, Delivery::Current, current) == Continuity::Stale);
    CHECK(assess(last, Delivery::Current, current) == Continuity::Duplicate);
    CHECK(assess(last, Delivery::Current, adopted) == Continuity::Gap);
    CHECK(last.previousRevision() == 9 && last.currentRevision() == 10);
    CHECK(!last.appearanceChanged() && last.changes().kind(WIDTH) == Kind::Added);
    const Difference recovery = compare(green, last.state());
    CHECK(recovery.m_changes.entries().size() == 2);
    CHECK(recovery.m_changes.kind(ACCENT) == Kind::Modified);
    CHECK(recovery.m_changes.kind(WIDTH) == Kind::Modified);
    CHECK(recovery.m_appearanceChanged);
    CHECK(green.appearance() == EffectiveAppearance::Dark);
    CHECK(last.state().appearance() == EffectiveAppearance::Light);
    CHECK(last.changes().entries().size() == 1);
    CHECK(last.changes().kind(WIDTH) == Kind::Added && !last.appearanceChanged());
    CHECK(context.revision() == 10 && notifications.size() == 3);
    CHECK(adopted.m_revision == 7);
    const Difference appearanceOnly = compare(green, ThemeState(green.snapshot(), EffectiveAppearance::Light));
    CHECK(appearanceOnly.m_changes.isEmpty() && appearanceOnly.m_appearanceChanged);
    const Difference tokensOnly = compare(missingWidth, purple);
    CHECK(!tokensOnly.m_appearanceChanged && tokensOnly.m_changes.kind(WIDTH) == Kind::Added);
}
} // namespace

int main()
{
    checkContinuity();
    return 0;
}
