#include <x76c/style/ThemeChangeSet.h>
#include <x76c/style/ThemeContext.h>

#include "ChangeSetSamples.h"

#include <QCoreApplication>
#include <QEvent>
#include <QMetaMethod>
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
using namespace x76c::style::tests::samples;
using Status = ThemeSubmissionResult::Status;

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
} // namespace

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    deliversQueuedChanges();
    confirmsInitialRevision();
    changesAccent();
    rejectsRepeatDuringPublication();
    reportsComparisonFailure();
    retainsConfirmedRevisions();
}
