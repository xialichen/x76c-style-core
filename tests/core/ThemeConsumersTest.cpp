#include "FailingAccent.h"
#include "ThemeContextSamples.h"
#include "ThemeSubscriptionSamples.h"

#include <cstddef>
#include <initializer_list>
#include <optional>
#include <utility>
#include <x76c/style/Color.h>
#include <x76c/style/Dimension.h>

namespace
{
using namespace x76c::style;
using namespace x76c::style::tests::subscriptionSamples;
namespace ctx = x76c::style::tests::contextSamples;
using Status = ThemeSubmissionResult::Status;
using Failure = ThemeSubmissionResult::Failure;
const TokenId ACCENT = X76C_TOKEN_ID("accent");
using Kind = ThemeChangeSet::Kind;

void checkSuccess(const ThemeSubmissionResult &result, Status status, quint64 revision)
{
    CHECK(result.status() == status);
    CHECK(!result.failure());
    CHECK(result.confirmedRevision() == revision);
}

struct Consumers final
{
    Consumers(ThemeContext &context, const ThemeState &initial, quint64 start = 0)
        : m_context(context), m_initial(initial), m_start(start)
    {
        checkCurrent(initial, start);
    }

    void checkCurrent(const ThemeState &state, quint64 revision) const
    {
        deliverQueuedCalls();
        CHECK(m_context.revision() == revision);
        checkState(m_context.state(), state);
        for (const Record *record : {&m_first, &m_second})
        {
            checkStart(*record, m_initial, m_start);
            CHECK(record->m_changes.size() == revision - m_start);
        }
    }

    void checkChanged(const ThemeState &state,
                      quint64 revision,
                      bool appearanceChanged,
                      std::initializer_list<std::pair<TokenId, Kind>> tokens) const
    {
        checkCurrent(state, revision);
        for (const Record *record : {&m_first, &m_second})
        {
            CHECK(!record->m_changes.empty());
            const ThemeStateChangePtr change = record->m_changes.back();
            CHECK(change && change->previousRevision() == revision - 1 && change->currentRevision() == revision);
            checkState(change->state(), state);
            CHECK(change->appearanceChanged() == appearanceChanged);
            const ThemeChangeSet changes = change->changes();
            CHECK(static_cast<std::size_t>(changes.entries().size()) == tokens.size());
            for (const std::pair<TokenId, Kind> &token : tokens)
            {
                CHECK(changes.kind(token.first) == token.second);
            }
        }
    }

    ThemeContext &m_context;
    ThemeState m_initial;
    quint64 m_start;
    Record m_first;
    Record m_second;
    QObject m_left;
    QObject m_right;
    ThemeSubscription m_one = m_first.subscribe(m_context, m_left);
    ThemeSubscription m_two = m_second.subscribe(m_context, m_right);
};

// 原始 CTX-05/12 只有三项。检查消费者实际使用的值，不向契约补入预览按钮的文字色。
void checkRadiusInputs(const ThemeState &state)
{
    const ThemeSnapshot snapshot = state.snapshot();
    const Result<Color> blue = Color::from8Bit({0, 0, 255});
    const Result<Color> white = Color::from8Bit({255, 255, 255});
    CHECK(state.appearance() == EffectiveAppearance::Light && snapshot.tokenIds().size() == 3);
    CHECK(snapshot.designValue(ctx::ACCENT).value().asColor() == blue.value());
    CHECK(snapshot.designValue(ctx::BACKGROUND).value().asColor() == white.value());
    CHECK(snapshot.designValue(ctx::RADIUS).value().asDimension().value().pixels() == 6);
    CHECK(!snapshot.designValue(ctx::BORDER));
}

void checkBorderInputs(const ThemeState &state)
{
    const ThemeSnapshot snapshot = state.snapshot();
    const Result<Color> green = Color::from8Bit({0, 255, 0});
    const Result<Color> white = Color::from8Bit({255, 255, 255});
    CHECK(state.appearance() == EffectiveAppearance::Light && snapshot.tokenIds().size() == 3);
    CHECK(snapshot.designValue(ctx::ACCENT).value().asColor() == green.value());
    CHECK(snapshot.designValue(ctx::BACKGROUND).value().asColor() == white.value());
    CHECK(snapshot.designValue(ctx::BORDER).value().asDimension().value().pixels() == 2);
    CHECK(!snapshot.designValue(ctx::RADIUS));
}

void adoptionIsIndependent()
{
    const ThemeState a(ctx::snapshotA(), EffectiveAppearance::Light);
    const ThemeState b(ctx::snapshotB(), EffectiveAppearance::Light);
    ThemeContext context(a);
    Consumers consumers(context, a);
    ThemeState strict = consumers.m_first.m_initial.front().m_state;
    ThemeState flexible = consumers.m_second.m_initial.front().m_state;
    checkRadiusInputs(strict);
    checkRadiusInputs(flexible);
    bool rejected = false;
    consumers.m_first.m_onChange = [&consumers, &strict, &rejected]()
    {
        CHECK(consumers.m_first.m_changes.back());
        const ThemeState candidate = consumers.m_first.m_changes.back()->state();
        rejected = !candidate.snapshot().designValue(ctx::RADIUS);
        if (!rejected)
        {
            strict = candidate;
        }
    };
    consumers.m_second.m_onChange = [&consumers, &flexible]()
    {
        CHECK(consumers.m_second.m_changes.back());
        flexible = consumers.m_second.m_changes.back()->state();
    };

    checkSuccess(context.submit(b), Status::Changed, 1);
    consumers.checkChanged(
        b, 1, false, {{ctx::ACCENT, Kind::Modified}, {ctx::RADIUS, Kind::Removed}, {ctx::BORDER, Kind::Added}});
    CHECK(rejected);
    checkState(strict, a);
    checkState(flexible, b);
    checkRadiusInputs(strict);
    checkBorderInputs(flexible);
    checkBorderInputs(context.state());
}

void bothReadCommittedStateSynchronously()
{
    const ThemeState blue(accentSnapshot(QStringLiteral("#0000ff")), EffectiveAppearance::Light);
    const ThemeState purple(accentSnapshot(QStringLiteral("#800080")), EffectiveAppearance::Dark);
    ThemeContext context(blue);
    Consumers consumers(context, blue);
    for (Record *record : {&consumers.m_first, &consumers.m_second})
    {
        record->m_onChange = [&context, record]()
        {
            const ThemeStateChangePtr change = record->m_changes.back();
            CHECK(change && context.revision() == change->currentRevision());
            checkState(context.state(), change->state());
        };
    }
    checkSuccess(context.submit(purple), Status::Changed, 1);
    CHECK(consumers.m_first.m_changes.size() == 1 && consumers.m_second.m_changes.size() == 1);
    consumers.checkChanged(purple, 1, true, {{ACCENT, Kind::Modified}});
}

void checkFailure(const ThemeSubmissionResult &result, Failure reason)
{
    CHECK(result.status() == Status::Failed);
    CHECK(result.failure() == reason);
    CHECK(!result.confirmedRevision());
}

void submissionResultsAndNotifications()
{
    tests::FailingAccent accent;
    const ThemeState blue(accent.snapshot({0, 0, 255}), EffectiveAppearance::Light);
    const ThemeState green(accent.snapshot({0, 255, 0}), EffectiveAppearance::Light);
    const ThemeState equivalent(accent.snapshot({0, 255, 0}), EffectiveAppearance::Light);
    const ThemeState dark(green.snapshot(), EffectiveAppearance::Dark);
    ThemeContext context(blue);
    Consumers consumers(context, blue);

    checkSuccess(context.submit(green), Status::Changed, 1);
    consumers.checkChanged(green, 1, false, {{ACCENT, Kind::Modified}});
    checkSuccess(context.submit(green), Status::Unchanged, 1);
    consumers.checkCurrent(green, 1);
    checkSuccess(context.submit(equivalent), Status::Unchanged, 1);
    consumers.checkCurrent(green, 1);
    checkSuccess(context.submit(dark), Status::Changed, 2);
    consumers.checkChanged(dark, 2, true, {});
    checkSuccess(context.submit(blue), Status::Changed, 3);
    consumers.checkChanged(blue, 3, true, {{ACCENT, Kind::Modified}});
    accent.failNextComparison();
    checkFailure(context.submit(dark), Failure::InternalError);
    consumers.checkCurrent(blue, 3);
}

void typographyFollowsFailedSubmission()
{
    tests::FailingAccent accent;
    const TokenId size = X76C_TOKEN_ID("font.size");
    const Result<TypeId> dimension = TypeId::create(QStringLiteral("x76c.style"), QStringLiteral("Dimension"));
    const ThemeDefinition::Entry normal{size, TokenDefinition::literal(14, dimension.value())};
    const ThemeDefinition::Entry large{size, TokenDefinition::literal(18, dimension.value())};
    const ThemeState blue(accent.snapshot({0, 0, 255}, {normal}), EffectiveAppearance::Light);
    const ThemeState green(accent.snapshot({0, 255, 0}, {normal}), EffectiveAppearance::Light);
    const ThemeState dark(green.snapshot(), EffectiveAppearance::Dark);
    const ThemeState enlarged(accent.snapshot({0, 255, 0}, {large}), EffectiveAppearance::Dark);
    ThemeContext context(blue);
    Consumers consumers(context, blue);

    checkSuccess(context.submit(green), Status::Changed, 1);
    consumers.checkChanged(green, 1, false, {{ACCENT, Kind::Modified}});
    checkSuccess(context.submit(dark), Status::Changed, 2);
    consumers.checkChanged(dark, 2, true, {});
    checkSuccess(context.submit(dark), Status::Unchanged, 2);
    consumers.checkCurrent(dark, 2);
    accent.failNextComparison();
    checkFailure(context.submit(blue), Failure::InternalError);
    consumers.checkCurrent(dark, 2);
    checkSuccess(context.submit(enlarged), Status::Changed, 3);
    consumers.checkChanged(enlarged, 3, false, {{size, Kind::Modified}});
}

void advanceTo(ThemeContext &context, quint64 revision, const ThemeState &odd, const ThemeState &even)
{
    for (quint64 step = 1; step <= revision; ++step)
    {
        checkSuccess(context.submit(step % 2 == 0 ? even : odd), Status::Changed, step);
    }
}

void initialStateOutlivesSubscription()
{
    Record record;
    {
        Preview preview;
        QObject receiver;
        {
            ThemeSubscription subscription = record.subscribe(preview.m_context, receiver);
            checkStart(record, preview.m_blue, 10);
            subscription.cancel();
        }
        preview.submit(preview.m_green, 11);
        deliverQueuedCalls();
    }
    CHECK(record.m_changes.empty());
    checkStart(record, ThemeState(accentSnapshot(QStringLiteral("#0000ff")), EffectiveAppearance::Light), 10);
}

void notificationAndResultsOutliveContext()
{
    tests::FailingAccent accent;
    ThemeStateChangePtr retained;
    std::optional<ThemeSubmissionResult> changed;
    std::optional<ThemeSubmissionResult> failed;
    {
        const ThemeState blue(accent.snapshot({0, 0, 255}), EffectiveAppearance::Light);
        const ThemeState green(accent.snapshot({0, 255, 0}), EffectiveAppearance::Light);
        ThemeContext context(blue);
        advanceTo(context, 10, green, blue);
        Record record;
        QObject receiver;
        ThemeSubscription subscription = record.subscribe(context, receiver);
        checkStart(record, blue, 10);
        changed = context.submit(green);
        checkSuccess(changed.value(), Status::Changed, 11);
        CHECK(context.revision() == 11);
        checkState(context.state(), green);
        CHECK(record.m_changes.size() == 1);
        retained = record.m_changes.front();

        accent.failNextComparison();
        failed = context.submit(blue);
        checkFailure(failed.value(), Failure::InternalError);
        deliverQueuedCalls();
        CHECK(context.revision() == 11);
        checkState(context.state(), green);
        CHECK(record.m_changes.size() == 1);
        subscription.cancel();
    }
    checkChange(retained, ThemeState(accent.snapshot({0, 255, 0}), EffectiveAppearance::Light), 11);
    checkSuccess(changed.value(), Status::Changed, 11);
    checkFailure(failed.value(), Failure::InternalError);
}

void onlyRealChangesAfterTen()
{
    tests::FailingAccent accent;
    const ThemeState blue(accent.snapshot({0, 0, 255}), EffectiveAppearance::Light);
    const ThemeState green(accent.snapshot({0, 255, 0}), EffectiveAppearance::Light);
    const ThemeState dark(green.snapshot(), EffectiveAppearance::Dark);
    ThemeContext context(blue);
    advanceTo(context, 10, green, blue);
    Consumers consumers(context, blue, 10);

    checkSuccess(context.submit(green), Status::Changed, 11);
    consumers.checkChanged(green, 11, false, {{ACCENT, Kind::Modified}});
    checkSuccess(context.submit(green), Status::Unchanged, 11);
    consumers.checkCurrent(green, 11);
    accent.failNextComparison();
    checkFailure(context.submit(blue), Failure::InternalError);
    consumers.checkCurrent(green, 11);
    checkSuccess(context.submit(dark), Status::Changed, 12);
    consumers.checkCurrent(dark, 12);
    for (const Record *record : {&consumers.m_first, &consumers.m_second})
    {
        checkChange(record->m_changes.front(), green, 11);
        checkChange(record->m_changes.back(), dark, 12);
    }
}

void reentryDoesNotInterruptDelivery(bool repeatCurrent)
{
    const ThemeState a(ctx::snapshotA(), EffectiveAppearance::Light);
    const ThemeState b(ctx::snapshotB(), EffectiveAppearance::Light);
    const ThemeState c(a.snapshot(), EffectiveAppearance::Dark);
    ThemeContext context(b);
    advanceTo(context, 5, a, b);
    std::optional<ThemeSubmissionResult> inner;
    Consumers consumers(context, a, 5);
    consumers.m_first.m_onChange = [&context, &inner, &b, &c, repeatCurrent]()
    {
        CHECK(!inner);
        inner.emplace(context.submit(repeatCurrent ? b : c));
    };
    checkSuccess(context.submit(b), Status::Changed, 6);
    CHECK(inner);
    checkFailure(inner.value(), Failure::ReentrantSubmission);
    consumers.checkChanged(
        b, 6, false, {{ctx::ACCENT, Kind::Modified}, {ctx::RADIUS, Kind::Removed}, {ctx::BORDER, Kind::Added}});
}
} // namespace

int main(int argc, char **argv)
{
    QCoreApplication application(argc, argv);
    adoptionIsIndependent();
    bothReadCommittedStateSynchronously();
    submissionResultsAndNotifications();
    typographyFollowsFailedSubmission();
    onlyRealChangesAfterTen();
    initialStateOutlivesSubscription();
    notificationAndResultsOutliveContext();
    reentryDoesNotInterruptDelivery(true);
    reentryDoesNotInterruptDelivery(false);
    return 0;
}
