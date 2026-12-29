#include <x76c/style/ThemeChangeSet.h>
#include <x76c/style/ThemeContext.h>

#include "ChangeSetSamples.h"
#include "FailingAccent.h"
#include "ThemeContextSamples.h"

#include <QCoreApplication>
#include <QEvent>
#include <QMetaMethod>
#include <QtGlobal>

#include <algorithm>
#include <atomic>
#include <initializer_list>
#include <optional>
#include <thread>
#include <type_traits>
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
using namespace x76c::style::tests::samples;
namespace ctx = x76c::style::tests::contextSamples;
using Status = ThemeSubmissionResult::Status;

static_assert(!std::is_constructible_v<ThemeState, std::optional<ThemeSnapshot>, EffectiveAppearance>);
static_assert(!std::is_invocable_v<decltype(&ThemeContext::submit), ThemeContext &, EffectiveAppearance>);
static_assert(!std::is_invocable_v<decltype(&ThemeContext::submit), ThemeContext &, std::optional<ThemeState>>);

ThemeState accentState(const ThemeDefinition::Entry &accent)
{
    return ThemeState(ThemePreparation::prepareDeclarations({accent}).snapshot().value(), EffectiveAppearance::Light);
}

struct Observation final
{
    ThemeStateChangePtr m_change;
    ThemeState m_state;
    quint64 m_revision;
};

struct Observer final : QObject
{
    void initConnections(ThemeContext &context)
    {
        CHECK(connect(&context,
                      &ThemeContext::sig_stateChanged,
                      this,
                      [this, &context](ThemeStateChangePtr change)
                      { m_records.push_back({change, context.state(), context.revision()}); }));
    }

    std::vector<Observation> m_records;
};

void confirmsInitialRevision()
{
    const ThemeState blue = accentState(declarationsA().front());
    ThemeContext context(blue);
    Observer observer;
    observer.initConnections(context);
    const ThemeSubmissionResult result = context.submit(accentState(declarationsA().front()));
    CHECK(result.status() == Status::Unchanged);
    CHECK(result.confirmedRevision() == 0);
    CHECK(!result.failure());
    CHECK(context.submit(blue).status() == Status::Unchanged);
    CHECK(context.revision() == 0);
    CHECK(observer.m_records.empty());
    CHECK(context.state().appearance() == EffectiveAppearance::Light);
    CHECK(ThemeChangeSet::compare(blue.snapshot(), context.state().snapshot()).isEmpty());
}

void checkState(const ThemeState &actual, const ThemeState &expected)
{
    CHECK(actual.appearance() == expected.appearance());
    CHECK(ThemeChangeSet::compare(actual.snapshot(), expected.snapshot()).isEmpty());
}

Observation submitChange(ThemeContext &context, const ThemeState &candidate, quint64 previousRevision)
{
    const ThemeState before = context.state();
    CHECK(context.revision() == previousRevision);
    Observer observer;
    observer.initConnections(context);
    const ThemeSubmissionResult result = context.submit(candidate);
    CHECK(result.status() == Status::Changed);
    CHECK(result.confirmedRevision() == previousRevision + 1);
    CHECK(!result.failure());
    CHECK(context.revision() == previousRevision + 1);
    checkState(context.state(), candidate);
    CHECK(observer.m_records.size() == 1);
    const Observation &record = observer.m_records.front();
    CHECK(record.m_revision == previousRevision + 1);
    checkState(record.m_state, candidate);
    const ThemeStateChangePtr change = record.m_change;
    CHECK(change && change->previousRevision() == previousRevision);
    CHECK(change->currentRevision() == previousRevision + 1);
    checkState(change->state(), candidate);
    CHECK(change->appearanceChanged() == (before.appearance() != candidate.appearance()));
    const std::vector<ThemeChangeSet::Entry> actual = change->changes().entries();
    const std::vector<ThemeChangeSet::Entry> expected =
        ThemeChangeSet::compare(before.snapshot(), candidate.snapshot()).entries();
    CHECK(std::is_permutation(actual.begin(), actual.end(), expected.begin(), expected.end()));
    return record;
}

void submitEquivalent(ThemeContext &context, const ThemeState &candidate)
{
    const ThemeState before = context.state();
    Observer observer;
    observer.initConnections(context);
    const ThemeSubmissionResult result = context.submit(candidate);
    CHECK(result.status() == Status::Unchanged);
    CHECK(result.confirmedRevision() == 0);
    CHECK(!result.failure());
    CHECK(context.revision() == 0);
    checkState(context.state(), before);
    CHECK(observer.m_records.empty());
}

void switchesContract()
{
    ThemeContext context(ThemeState(ctx::snapshotA(), EffectiveAppearance::Light));
    const ThemeState candidate(ctx::snapshotB(), EffectiveAppearance::Light);
    const ThemeChangeSet changes = submitChange(context, candidate, 0).m_change->changes();
    CHECK(changes.entries().size() == 3);
    CHECK(changes.kind(ctx::ACCENT) == ThemeChangeSet::Kind::Modified);
    CHECK(changes.kind(ctx::RADIUS) == ThemeChangeSet::Kind::Removed);
    CHECK(changes.kind(ctx::BORDER) == ThemeChangeSet::Kind::Added);
    const ThemeSnapshot current = context.state().snapshot();
    CHECK(current.tokenIds().size() == 3);
    const Result<Color> green = Color::from8Bit({0, 255, 0});
    const Result<Color> white = Color::from8Bit({255, 255, 255});
    CHECK(current.designValue(ctx::ACCENT).value().asColor() == green.value());
    CHECK(current.designValue(ctx::BACKGROUND).value().asColor() == white.value());
    CHECK(current.designValue(ctx::BORDER).value().asDimension().value().pixels() == 2);
}

ThemeDefinition::Entry blueAccent()
{
    return {ctx::ACCENT, TokenDefinition::literal(QStringLiteral("#0000ff"), builtIn(QStringLiteral("Color")))};
}

void dropsContract()
{
    ThemeContext context(ThemeState(ctx::snapshotA(), EffectiveAppearance::Light));
    const ThemeChangeSet changes = submitChange(context, accentState(blueAccent()), 0).m_change->changes();
    CHECK(changes.entries().size() == 2);
    CHECK(changes.kind(ctx::BACKGROUND) == ThemeChangeSet::Kind::Removed);
    CHECK(changes.kind(ctx::RADIUS) == ThemeChangeSet::Kind::Removed);
}

void dropsPreparationRequirement()
{
    const ThemeDefinition::Entry radius{ctx::RADIUS, TokenDefinition::literal(6, builtIn(QStringLiteral("Dimension")))};
    const ThemeSnapshot initial =
        ThemePreparation::prepareDeclarations({blueAccent(), radius}, {}, {}, {{ctx::RADIUS}}).snapshot().value();
    ThemeContext context(ThemeState(initial, EffectiveAppearance::Light));
    const ThemeChangeSet changes = submitChange(context, accentState(blueAccent()), 0).m_change->changes();
    CHECK(changes.entries().size() == 1);
    CHECK(changes.kind(ctx::RADIUS) == ThemeChangeSet::Kind::Removed);
}

ThemeState emptyState()
{
    return ThemeState(ThemePreparation::prepareDeclarations({}).snapshot().value(), EffectiveAppearance::Light);
}

void clearsWithExplicitSnapshot()
{
    ThemeContext context(ThemeState(ctx::snapshotA(), EffectiveAppearance::Light));
    const ThemeChangeSet changes = submitChange(context, emptyState(), 0).m_change->changes();
    CHECK(changes.entries().size() == 3);
    CHECK(changes.kind(ctx::ACCENT) == ThemeChangeSet::Kind::Removed);
    CHECK(changes.kind(ctx::BACKGROUND) == ThemeChangeSet::Kind::Removed);
    CHECK(changes.kind(ctx::RADIUS) == ThemeChangeSet::Kind::Removed);
    CHECK(context.state().snapshot().tokenIds().empty());
}

void keepsEquivalentEmptyState()
{
    ThemeContext context(emptyState());
    submitEquivalent(context, emptyState());
    CHECK(context.state().snapshot().tokenIds().empty());
}

void switchesTypeIdentity()
{
    const TokenId elevation = X76C_TOKEN_ID("panel.elevation");
    const Result<TypeId> id = TypeId::create(QStringLiteral("example"), QStringLiteral("Elevation"));
    std::atomic<int> comparisons{0};
    const auto define = [&id, &comparisons]()
    {
        return DesignType::custom<int, int>(
            id.value(),
            [](int value) { return Result<int>::success(value); },
            [&comparisons](int left, int right)
            {
                ++comparisons;
                return left == right;
            });
    };
    const Result<DesignType> original = define();
    const Result<DesignType> replacement = define();
    CHECK(original.value().id() == replacement.value().id());
    CHECK(!original.value().sameIdentity(replacement.value()));
    const auto prepare = [&elevation](const DesignType &type)
    {
        TypeRegistryBuilder builder;
        CHECK(builder.registerType(type).hasValue());
        const ThemeSnapshot snapshot = ThemePreparation::prepareDeclarations(
                                           {{elevation, TokenDefinition::literal(3, type.id())}}, {}, builder.build())
                                           .snapshot()
                                           .value();
        CHECK(snapshot.designValue(elevation).value().asCustom<int>(type) == 3);
        return ThemeState(snapshot, EffectiveAppearance::Light);
    };
    ThemeContext context(prepare(original.value()));
    const ThemeState candidate = prepare(replacement.value());
    Observer observer;
    observer.initConnections(context);
    comparisons = 0;
    const ThemeSubmissionResult result = context.submit(candidate);
    CHECK(comparisons == 0);
    CHECK(result.status() == Status::Changed && result.confirmedRevision() == 1 && !result.failure());
    CHECK(context.revision() == 1);
    CHECK(observer.m_records.size() == 1);
    const ThemeStateChangePtr change = observer.m_records.front().m_change;
    CHECK(change && change->previousRevision() == 0 && change->currentRevision() == 1);
    CHECK(!change->appearanceChanged());
    CHECK(change->changes().entries().size() == 1);
    CHECK(change->changes().kind(elevation) == ThemeChangeSet::Kind::Modified);
    for (const ThemeState &state : {context.state(), change->state()})
    {
        CHECK(state.appearance() == EffectiveAppearance::Light);
        const ThemeSnapshot snapshot = state.snapshot();
        CHECK(snapshot.tokenIds().size() == 1);
        CHECK(snapshot.designValue(elevation).value().asCustom<int>(replacement.value()) == 3);
        CHECK(!snapshot.designValue(elevation).value().asCustom<int>(original.value()));
    }
}

void comparesAllAppearances()
{
    const ThemeSnapshot original = accentState(declarationsA().front()).snapshot();
    const ThemeSnapshot equivalent = accentState(declarationsA().front()).snapshot();
    constexpr EffectiveAppearance appearances[] = {
        EffectiveAppearance::Light, EffectiveAppearance::Dark, EffectiveAppearance::Unspecified};
    for (const EffectiveAppearance start : appearances)
    {
        for (const EffectiveAppearance end : appearances)
        {
            ThemeContext context(ThemeState(original, start));
            const ThemeState candidate(equivalent, end);
            if (start == end)
            {
                submitEquivalent(context, candidate);
            }
            else
            {
                CHECK(submitChange(context, candidate, 0).m_change->changes().isEmpty());
            }
        }
    }
}

void preservesOrAdoptsEquivalentRotation()
{
    const TokenId rotation = X76C_TOKEN_ID("icon.rotation");
    const Result<TypeId> id = TypeId::create(QStringLiteral("example"), QStringLiteral("Angle"));
    const Result<DesignType> angle = DesignType::custom<int, int>(
        id.value(),
        [](int degrees) { return Result<int>::success(degrees); },
        [](int left, int right) { return (left % 360 + 360) % 360 == (right % 360 + 360) % 360; });
    TypeRegistryBuilder builder;
    CHECK(builder.registerType(angle.value()).hasValue());
    const TypeRegistry types = builder.build();
    const auto prepare = [&rotation, &id, &types](int degrees)
    {
        return ThemePreparation::prepareDeclarations(
                   {{rotation, TokenDefinition::literal(degrees, id.value())}}, {}, types)
            .snapshot()
            .value();
    };
    const auto read = [&rotation, &angle](const ThemeSnapshot &snapshot)
    { return snapshot.designValue(rotation).value().asCustom<int>(angle.value()); };
    const ThemeSnapshot zero = prepare(0);
    const ThemeSnapshot fullTurn = prepare(360);
    CHECK(ThemeChangeSet::compare(zero, fullTurn).isEmpty());
    CHECK(read(zero) == 0 && read(fullTurn) == 360);
    const ThemeState initial(zero, EffectiveAppearance::Light);
    ThemeContext unchanged(initial);
    submitEquivalent(unchanged, ThemeState(fullTurn, EffectiveAppearance::Light));
    CHECK(read(unchanged.state().snapshot()) == 0);

    ThemeContext changed(initial);
    const Observation record = submitChange(changed, ThemeState(fullTurn, EffectiveAppearance::Dark), 0);
    CHECK(record.m_change->changes().isEmpty());
    CHECK(read(record.m_state.snapshot()) == 360);
    CHECK(read(changed.state().snapshot()) == 360);
    CHECK(read(record.m_change->state().snapshot()) == 360);
}

void switchesToDark(quint64 revision)
{
    const ThemeState blue = accentState(declarationsA().front());
    const ThemeState purple = accentState(declarationsB().front());
    for (const bool changeAccent : {false, true})
    {
        ThemeContext context(revision % 2 == 0 ? blue : purple);
        for (quint64 step = 1; step <= revision; ++step)
        {
            CHECK(context.submit((revision - step) % 2 == 0 ? blue : purple).confirmedRevision() == step);
        }
        checkState(context.state(), blue);
        const ThemeState candidate(changeAccent ? purple.snapshot() : blue.snapshot(), EffectiveAppearance::Dark);
        const ThemeStateChangePtr change = submitChange(context, candidate, revision).m_change;
        const ThemeChangeSet changes = change->changes();
        if (changeAccent)
        {
            CHECK(changes.entries().size() == 1);
            CHECK(changes.kind(ACCENT) == ThemeChangeSet::Kind::Modified);
        }
        else
        {
            CHECK(changes.isEmpty());
        }
    }
}

void clearsDarkAppearance()
{
    const ThemeSnapshot blue = accentState(declarationsA().front()).snapshot();
    ThemeContext context(ThemeState(blue, EffectiveAppearance::Dark));
    const ThemeState candidate(blue, EffectiveAppearance::Unspecified);
    CHECK(submitChange(context, candidate, 0).m_change->changes().isEmpty());
}

void doesNotInferAppearanceFromBackground()
{
    ThemeContext context(accentState(declarationsA().front()));
    const ThemeSnapshot black =
        ThemePreparation::prepareDeclarations(
            {{BACKGROUND, TokenDefinition::literal(QStringLiteral("#000000"), builtIn(QStringLiteral("Color")))}})
            .snapshot()
            .value();
    const ThemeState candidate(black, EffectiveAppearance::Unspecified);
    const ThemeStateChangePtr change = submitChange(context, candidate, 0).m_change;
    const Color background = context.state().snapshot().designValue(BACKGROUND).value().asColor().value();
    CHECK(background.red() == 0 && background.green() == 0 && background.blue() == 0);
    CHECK(change->changes().kind(BACKGROUND) == ThemeChangeSet::Kind::Added);
}

void keepsAppearanceTokenIndependent()
{
    const TokenId token = X76C_TOKEN_ID("system.appearance");
    const auto prepare = [&token](const QString &text)
    { return ThemePreparation::prepareDeclarations({{token, TokenDefinition::literal(text)}}).snapshot().value(); };
    const ThemeSnapshot light = prepare(QStringLiteral("Light"));
    ThemeContext context(ThemeState(light, EffectiveAppearance::Light));
    const ThemeStateChangePtr first = submitChange(context, ThemeState(light, EffectiveAppearance::Dark), 0).m_change;
    CHECK(first->changes().isEmpty());
    CHECK(context.state().snapshot().nativeValue<QString>(token) == QStringLiteral("Light"));

    const ThemeState candidate(prepare(QStringLiteral("Unspecified")), EffectiveAppearance::Dark);
    const ThemeStateChangePtr second = submitChange(context, candidate, 1).m_change;
    CHECK(second->changes().entries().size() == 1);
    CHECK(second->changes().kind(token) == ThemeChangeSet::Kind::Modified);
    CHECK(context.state().snapshot().nativeValue<QString>(token) == QStringLiteral("Unspecified"));
}

void changesAccent()
{
    const ThemeState blue = accentState(declarationsA().front());
    const ThemeState purple = accentState(declarationsB().front());
    ThemeContext context(blue);
    Observer observer;
    observer.initConnections(context);
    const ThemeSubmissionResult result = context.submit(purple);
    CHECK(result.status() == Status::Changed);
    CHECK(result.confirmedRevision() == 1);
    CHECK(!result.failure());
    CHECK(context.revision() == 1);
    checkState(context.state(), purple);
    CHECK(observer.m_records.size() == 1);
    const ThemeStateChangePtr change = observer.m_records.front().m_change;
    CHECK(change);
    CHECK(change->previousRevision() == 0);
    CHECK(change->currentRevision() == 1);
    checkState(change->state(), purple);
    CHECK(!change->appearanceChanged());
    const ThemeChangeSet changes = change->changes();
    CHECK(changes.kind(ACCENT) == ThemeChangeSet::Kind::Modified);
    CHECK(changes.entries().size() == 1);
    CHECK(changes.entries() == ThemeChangeSet::compare(blue.snapshot(), purple.snapshot()).entries());
}

struct QueuedObserver final : QObject
{
    void initConnections(ThemeContext &context)
    {
        CHECK(connect(&context, &ThemeContext::sig_stateChanged, this, &QueuedObserver::record, Qt::QueuedConnection));
    }

    void record(ThemeStateChangePtr change)
    {
        m_changes.push_back(change);
    }

    std::vector<ThemeStateChangePtr> m_changes;
};

void deliversQueuedChanges()
{
    const ThemeState blue = accentState(declarationsA().front());
    const ThemeState purple = accentState(declarationsB().front());
    ThemeContext context(blue);
    const QMetaMethod signal = QMetaMethod::fromSignal(&ThemeContext::sig_stateChanged);
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
    CHECK(QMetaType::type(signal.parameterTypes().front()) != QMetaType::UnknownType);
#endif
    CHECK(signal.parameterType(0) != QMetaType::UnknownType);
    QueuedObserver observer;
    observer.initConnections(context);
    const ThemeSubmissionResult first = context.submit(purple);
    const ThemeSubmissionResult second = context.submit(blue);
    CHECK(first.status() == Status::Changed && first.confirmedRevision() == 1);
    CHECK(second.status() == Status::Changed && second.confirmedRevision() == 2);
    CHECK(context.revision() == 2);
    checkState(context.state(), blue);
    CHECK(observer.m_changes.empty());
    QCoreApplication::sendPostedEvents(&observer, QEvent::MetaCall);
    CHECK(observer.m_changes.size() == 2);
    const ThemeStateChangePtr forward = observer.m_changes.front();
    const ThemeStateChangePtr back = observer.m_changes.back();
    CHECK(forward && forward->previousRevision() == 0 && forward->currentRevision() == 1);
    CHECK(back && back->previousRevision() == 1 && back->currentRevision() == 2);
    checkState(forward->state(), purple);
    checkState(back->state(), blue);
}

void retainsConfirmedRevisions()
{
    const ThemeState blue = accentState(declarationsA().front());
    const ThemeState purple = accentState(declarationsB().front());
    ThemeContext context(blue);
    for (quint64 revision = 1; revision <= 5; ++revision)
    {
        CHECK(context.submit(revision % 2 == 1 ? purple : blue).confirmedRevision() == revision);
    }
    Observer observer;
    observer.initConnections(context);
    const ThemeSubmissionResult repeat = context.submit(purple);
    CHECK(repeat.status() == Status::Unchanged && repeat.confirmedRevision() == 5);
    CHECK(observer.m_records.empty());
    CHECK(context.revision() == 5);
    checkState(context.state(), purple);

    const ThemeState darkBlue(blue.snapshot(), EffectiveAppearance::Dark);
    const ThemeSubmissionResult sixth = context.submit(darkBlue);
    CHECK(observer.m_records.size() == 1);
    const ThemeStateChangePtr change = observer.m_records.front().m_change;
    CHECK(change && change->previousRevision() == 5 && change->currentRevision() == 6);
    CHECK(change->appearanceChanged());
    CHECK(change->changes().kind(ACCENT) == ThemeChangeSet::Kind::Modified);
    CHECK(observer.m_records.front().m_revision == change->currentRevision());
    checkState(observer.m_records.front().m_state, change->state());
    checkState(change->state(), darkBlue);
    const ThemeSubmissionResult seventh = context.submit(purple);
    const ThemeSubmissionResult eighth = context.submit(blue);
    CHECK(context.revision() == 8);
    CHECK(observer.m_records.size() == 3);
    CHECK(sixth.status() == Status::Changed && sixth.confirmedRevision() == 6);
    CHECK(seventh.status() == Status::Changed && seventh.confirmedRevision() == 7);
    CHECK(eighth.status() == Status::Changed && eighth.confirmedRevision() == 8);
}

void reportsComparisonFailure()
{
    struct ComparisonFailure final
    {
    };

    const Result<TypeId> id = TypeId::create(QStringLiteral("example"), QStringLiteral("Elevation"));
    const Result<DesignType> type = DesignType::custom<int, int>(
        id.value(),
        [](int level) { return Result<int>::success(level); },
        [](int, int) -> bool { throw ComparisonFailure{}; });
    TypeRegistryBuilder builder;
    CHECK(builder.registerType(type.value()).hasValue());
    const TypeRegistry types = builder.build();
    const auto snapshot = [&id, &types](int level)
    {
        return ThemePreparation::prepareDeclarations(
                   {{X76C_TOKEN_ID("card.elevation"), TokenDefinition::literal(level, id.value())}}, {}, types)
            .snapshot()
            .value();
    };
    const ThemeState initial(snapshot(1), EffectiveAppearance::Light);
    ThemeContext context(initial);
    Observer observer;
    observer.initConnections(context);
    const ThemeSubmissionResult failed = context.submit(ThemeState(snapshot(2), EffectiveAppearance::Dark));
    CHECK(failed.status() == Status::Failed && !failed.confirmedRevision());
    CHECK(failed.failure() == ThemeSubmissionResult::Failure::InternalError);
    CHECK(context.revision() == 0);
    checkState(context.state(), initial);
    CHECK(observer.m_records.empty());
    CHECK(context.submit(accentState(declarationsA().front())).confirmedRevision() == 1);
}

struct RepeatingObserver final : QObject
{
    void initConnections(ThemeContext &context)
    {
        CHECK(connect(&context,
                      &ThemeContext::sig_stateChanged,
                      this,
                      [this, &context]() { m_repeat = context.submit(context.state()); }));
    }

    std::optional<ThemeSubmissionResult> m_repeat;
};

void rejectsRepeatDuringPublication()
{
    ThemeContext context(accentState(declarationsA().front()));
    RepeatingObserver observer;
    observer.initConnections(context);
    CHECK(context.submit(accentState(declarationsB().front())).confirmedRevision() == 1);
    CHECK(observer.m_repeat.has_value());
    const ThemeSubmissionResult repeat = observer.m_repeat.value();
    CHECK(repeat.status() == Status::Failed && !repeat.confirmedRevision());
    CHECK(repeat.failure() == ThemeSubmissionResult::Failure::ReentrantSubmission);
    CHECK(context.submit(context.state()).status() == Status::Unchanged);
}

struct SubmittingObserver final : QObject
{
    void initConnections(ThemeContext &source, ThemeContext &target, const ThemeState &candidate)
    {
        CHECK(connect(&source,
                      &ThemeContext::sig_stateChanged,
                      this,
                      [this, &target, candidate]() { submitOnce(target, candidate); }));
    }

    void submitOnce(ThemeContext &target, const ThemeState &candidate)
    {
        if (++m_calls == 1)
        {
            m_result = target.submit(candidate);
        }
    }

    int m_calls = 0;
    std::optional<ThemeSubmissionResult> m_result;
};

void checkRejected(const std::optional<ThemeSubmissionResult> &result)
{
    CHECK(result.has_value());
    CHECK(result.value().status() == Status::Failed);
    CHECK(result.value().failure() == ThemeSubmissionResult::Failure::ReentrantSubmission);
    CHECK(!result.value().confirmedRevision());
}

void checkDelivery(const Observer &observer, const ThemeState &expected, quint64 revision)
{
    CHECK(!observer.m_records.empty());
    const Observation &record = observer.m_records.back();
    CHECK(record.m_revision == revision);
    checkState(record.m_state, expected);
    CHECK(record.m_change && record.m_change->previousRevision() == revision - 1);
    CHECK(record.m_change->currentRevision() == revision);
    checkState(record.m_change->state(), expected);
}

void advanceToFive(ThemeContext &context, const ThemeState &odd, const ThemeState &even)
{
    for (quint64 step = 1; step <= 5; ++step)
    {
        CHECK(context.submit(step % 2 == 1 ? odd : even).confirmedRevision() == step);
    }
}

// 只模拟后续独立失败报告，不在核心测试中应用调色板。
struct FailingConsumer final : QObject
{
    void initConnections(ThemeContext &context)
    {
        CHECK(connect(
            &context, &ThemeContext::sig_stateChanged, this, &FailingConsumer::reportFailure, Qt::QueuedConnection));
    }

    void reportFailure(ThemeStateChangePtr change)
    {
        CHECK(change);
        m_failedRevisions.push_back(change->currentRevision());
    }

    std::vector<quint64> m_failedRevisions;
};

void retainsSuccessAfterConsumerFailure()
{
    const ThemeState a(ctx::snapshotA(), EffectiveAppearance::Light);
    const ThemeState b(ctx::snapshotB(), EffectiveAppearance::Light);
    ThemeContext context(b);
    advanceToFive(context, a, b);
    Observer observer;
    observer.initConnections(context);
    FailingConsumer consumer;
    consumer.initConnections(context);

    const ThemeSubmissionResult result = context.submit(b);
    CHECK(result.status() == Status::Changed && result.confirmedRevision() == 6);
    CHECK(!result.failure());
    CHECK(consumer.m_failedRevisions.empty());
    QCoreApplication::sendPostedEvents(&consumer, QEvent::MetaCall);
    CHECK(consumer.m_failedRevisions.size() == 1 && consumer.m_failedRevisions.front() == 6);
    CHECK(result.status() == Status::Changed && result.confirmedRevision() == 6);
    CHECK(!result.failure());
    CHECK(context.revision() == 6);
    checkState(context.state(), b);
    CHECK(observer.m_records.size() == 1);
    checkDelivery(observer, b, 6);
}

void rejectsDuringPublication(bool repeatCurrent)
{
    const ThemeState a(ctx::snapshotA(), EffectiveAppearance::Light);
    const ThemeState b(ctx::snapshotB(), EffectiveAppearance::Light);
    const ThemeState c(a.snapshot(), EffectiveAppearance::Dark);
    ThemeContext context(b);
    advanceToFive(context, a, b);
    SubmittingObserver inner;
    inner.initConnections(context, context, repeatCurrent ? b : c);
    Observer first;
    Observer second;
    first.initConnections(context);
    second.initConnections(context);

    const ThemeSubmissionResult outer = context.submit(b);
    CHECK(outer.status() == Status::Changed && outer.confirmedRevision() == 6);
    CHECK(inner.m_calls == 1);
    checkRejected(inner.m_result);
    QCoreApplication::processEvents();
    CHECK(context.revision() == 6);
    checkState(context.state(), b);
    CHECK(first.m_records.size() == 1 && second.m_records.size() == 1);
    checkDelivery(first, b, 6);
    checkDelivery(second, b, 6);

    if (!repeatCurrent)
    {
        const ThemeSubmissionResult retry = context.submit(c);
        CHECK(retry.status() == Status::Changed && retry.confirmedRevision() == 7);
        CHECK(context.revision() == 7);
        checkState(context.state(), c);
        CHECK(first.m_records.size() == 2 && second.m_records.size() == 2);
        checkDelivery(first, c, 7);
        checkDelivery(second, c, 7);
        CHECK(inner.m_calls == 2);
        checkRejected(inner.m_result);
        CHECK(outer.status() == Status::Changed && outer.confirmedRevision() == 6);
    }
}

void rejectsDuringComparison()
{
    const ThemeState other(ctx::snapshotA(), EffectiveAppearance::Dark);
    std::optional<ThemeSubmissionResult> same;
    std::optional<ThemeSubmissionResult> different;
    bool armed = false;
    std::optional<ThemeContext> context;
    // 只在所属线程触发一次，避免内层请求若误入比较时递归。
    tests::FailingAccent accent(
        [owner = std::this_thread::get_id(), &armed, &context, &same, &different, &other]()
        {
            if (std::this_thread::get_id() == owner && armed)
            {
                armed = false;
                ThemeContext &target = context.value();
                same = target.submit(target.state());
                different = target.submit(other);
            }
        });
    const ThemeState blue(accent.snapshot({0, 0, 255}), EffectiveAppearance::Light);
    const ThemeState purple(accent.snapshot({128, 0, 128}), EffectiveAppearance::Light);
    ThemeContext &target = context.emplace(purple);
    advanceToFive(target, blue, purple);
    Observer observer;
    observer.initConnections(target);
    accent.failNextComparison();
    armed = true;
    const ThemeSubmissionResult failed = target.submit(purple);
    checkRejected(same);
    checkRejected(different);
    CHECK(failed.status() == Status::Failed && !failed.confirmedRevision());
    CHECK(failed.failure() == ThemeSubmissionResult::Failure::InternalError);
    CHECK(target.revision() == 5 && observer.m_records.empty());
    checkState(target.state(), blue);

    same.reset();
    different.reset();
    armed = true;
    const ThemeSubmissionResult outer = target.submit(purple);
    checkRejected(same);
    checkRejected(different);
    CHECK(outer.status() == Status::Changed && outer.confirmedRevision() == 6);
    QCoreApplication::processEvents();
    CHECK(target.revision() == 6);
    checkState(target.state(), purple);
    CHECK(observer.m_records.size() == 1);
    checkDelivery(observer, purple, 6);
}

void rejectsOnlyReturnToBusyContext()
{
    const ThemeState light(ctx::snapshotA(), EffectiveAppearance::Light);
    const ThemeState dark(ctx::snapshotB(), EffectiveAppearance::Dark);
    ThemeContext mainContext(light);
    ThemeContext preview(dark);
    SubmittingObserver toPreview;
    SubmittingObserver toMain;
    toPreview.initConnections(mainContext, preview, light);
    toMain.initConnections(preview, mainContext, light);
    Observer mainObserver;
    Observer previewObserver;
    mainObserver.initConnections(mainContext);
    previewObserver.initConnections(preview);

    const ThemeSubmissionResult outer = mainContext.submit(dark);
    CHECK(outer.status() == Status::Changed && outer.confirmedRevision() == 1);
    CHECK(toPreview.m_calls == 1 && toMain.m_calls == 1);
    CHECK(toPreview.m_result.has_value());
    const ThemeSubmissionResult nested = toPreview.m_result.value();
    CHECK(nested.status() == Status::Changed && nested.confirmedRevision() == 1);
    checkRejected(toMain.m_result);
    CHECK(mainContext.revision() == 1 && preview.revision() == 1);
    checkState(mainContext.state(), dark);
    checkState(preview.state(), light);
    CHECK(mainObserver.m_records.size() == 1 && previewObserver.m_records.size() == 1);
    checkDelivery(mainObserver, dark, 1);
    checkDelivery(previewObserver, light, 1);
}
} // namespace

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    deliversQueuedChanges();
    confirmsInitialRevision();
    changesAccent();
    switchesContract();
    dropsContract();
    dropsPreparationRequirement();
    clearsWithExplicitSnapshot();
    keepsEquivalentEmptyState();
    switchesTypeIdentity();
    comparesAllAppearances();
    preservesOrAdoptsEquivalentRotation();
    switchesToDark(0);
    switchesToDark(5);
    clearsDarkAppearance();
    doesNotInferAppearanceFromBackground();
    keepsAppearanceTokenIndependent();
    rejectsRepeatDuringPublication();
    rejectsDuringPublication(false);
    rejectsDuringPublication(true);
    rejectsDuringComparison();
    rejectsOnlyReturnToBusyContext();
    reportsComparisonFailure();
    retainsConfirmedRevisions();
    retainsSuccessAfterConsumerFailure();
}
