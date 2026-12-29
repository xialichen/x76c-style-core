#include <x76c/style/ThemeChangeSet.h>
#include <x76c/style/ThemeContext.h>

#include <x76c/style/ThemePreparation.h>

#include <QCoreApplication>
#include <QEvent>
#include <QtGlobal>

#include <functional>
#include <initializer_list>
#include <stdexcept>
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

static_assert(std::is_move_constructible_v<ThemeSubscription> && std::is_move_assignable_v<ThemeSubscription>);
static_assert(!std::is_copy_constructible_v<ThemeSubscription> && !std::is_copy_assignable_v<ThemeSubscription>);

struct Receiver final : QObject
{
    void initConnections(ThemeContext &context)
    {
        CHECK(connect(&context,
                      &ThemeContext::sig_stateChanged,
                      this,
                      [this](ThemeStateChangePtr change) { m_direct.push_back(change); }));
    }

    std::vector<ThemeStateChangePtr> m_direct;
};

struct Record final
{
    ThemeSubscription subscribe(ThemeContext &context, QObject &receiver)
    {
        return context.subscribe(
            receiver,
            [this](ThemeState state, quint64 revision) { m_initial.push_back({state, revision}); },
            [this](ThemeStateChangePtr change)
            {
                CHECK(m_initial.size() == 1);
                m_changes.push_back(change);
            });
    }

    struct Initial final
    {
        ThemeState m_state;
        quint64 m_revision;
    };

    std::vector<Initial> m_initial;
    std::vector<ThemeStateChangePtr> m_changes;
};

void checkState(const ThemeState &actual, const ThemeState &expected)
{
    CHECK(actual.appearance() == expected.appearance());
    CHECK(ThemeChangeSet::compare(actual.snapshot(), expected.snapshot()).isEmpty());
}

void checkStart(const Record &record, const ThemeState &state, quint64 revision)
{
    CHECK(record.m_initial.size() == 1);
    CHECK(record.m_initial.front().m_revision == revision);
    checkState(record.m_initial.front().m_state, state);
}

void deliverQueuedCalls()
{
    QCoreApplication::sendPostedEvents(nullptr, QEvent::MetaCall);
}

ThemeSnapshot accentSnapshot(const QString &color)
{
    const Result<TypeId> type = TypeId::create(QStringLiteral("x76c.style"), QStringLiteral("Color"));
    return ThemePreparation::prepareDeclarations(
               {{X76C_TOKEN_ID("accent"), TokenDefinition::literal(color, type.value())}})
        .snapshot()
        .value();
}

void synchronizesNewContext()
{
    const ThemeState blue(accentSnapshot(QStringLiteral("#0000ff")), EffectiveAppearance::Light);
    ThemeContext context(blue);
    Record record;
    Receiver receiver;
    receiver.initConnections(context);
    const ThemeSubscription subscription = record.subscribe(context, receiver);
    deliverQueuedCalls();
    checkStart(record, blue, 0);
    CHECK(record.m_changes.empty());
    CHECK(receiver.m_direct.empty());
    CHECK(context.revision() == 0);
    checkState(context.state(), blue);
}

struct Preview final
{
    Preview()
    {
        for (quint64 revision = 1; revision <= 10; ++revision)
        {
            submit(revision % 2 == 0 ? m_blue : m_green, revision);
        }
    }

    void submit(const ThemeState &state, quint64 revision)
    {
        const ThemeSubmissionResult result = m_context.submit(state);
        CHECK(result.status() == ThemeSubmissionResult::Status::Changed);
        CHECK(result.confirmedRevision() == revision);
        CHECK(m_context.revision() == revision);
        checkState(m_context.state(), state);
    }

    const ThemeState m_blue{accentSnapshot(QStringLiteral("#0000ff")), EffectiveAppearance::Light};
    const ThemeState m_green{accentSnapshot(QStringLiteral("#00ff00")), EffectiveAppearance::Light};
    const ThemeState m_dark{m_green.snapshot(), EffectiveAppearance::Dark};
    ThemeContext m_context{m_blue};
};

void checkChange(const ThemeStateChangePtr &change, const ThemeState &state, quint64 revision)
{
    CHECK(change);
    CHECK(change->previousRevision() == revision - 1);
    CHECK(change->currentRevision() == revision);
    checkState(change->state(), state);
    CHECK(change->appearanceChanged() == (revision == 12));
    const ThemeChangeSet changes = change->changes();
    if (revision == 11)
    {
        CHECK(changes.entries().size() == 1);
        CHECK(changes.kind(X76C_TOKEN_ID("accent")) == ThemeChangeSet::Kind::Modified);
    }
    else
    {
        CHECK(revision == 12);
        CHECK(changes.isEmpty());
    }
}

void addingThirdSubscriptionOnlySynchronizesNewcomer()
{
    Preview preview;
    Record first;
    Record second;
    Record third;
    QObject receiver;
    const ThemeSubscription one = first.subscribe(preview.m_context, receiver);
    const ThemeSubscription two = second.subscribe(preview.m_context, receiver);
    deliverQueuedCalls();
    checkStart(first, preview.m_blue, 10);
    checkStart(second, preview.m_blue, 10);
    const ThemeSubscription three = third.subscribe(preview.m_context, receiver);
    deliverQueuedCalls();
    for (const Record *record : {&first, &second, &third})
    {
        checkStart(*record, preview.m_blue, 10);
        CHECK(record->m_changes.empty());
    }
    preview.submit(preview.m_green, 11);
    deliverQueuedCalls();
    for (const Record *record : {&first, &second, &third})
    {
        checkStart(*record, preview.m_blue, 10);
        CHECK(record->m_changes.size() == 1);
        checkChange(record->m_changes.front(), preview.m_green, 11);
    }
}

void sameReceiverStartsAtDifferentRevisions()
{
    Preview preview;
    Record first;
    Record second;
    QObject receiver;
    const ThemeSubscription one = first.subscribe(preview.m_context, receiver);
    preview.submit(preview.m_green, 11);
    const ThemeSubscription two = second.subscribe(preview.m_context, receiver);
    preview.submit(preview.m_dark, 12);
    deliverQueuedCalls();
    checkStart(first, preview.m_blue, 10);
    checkStart(second, preview.m_green, 11);
    CHECK(first.m_changes.size() == 2);
    CHECK(second.m_changes.size() == 1);
    checkChange(first.m_changes.front(), preview.m_green, 11);
    checkChange(first.m_changes.back(), preview.m_dark, 12);
    checkChange(second.m_changes.front(), preview.m_dark, 12);
}

void directConnectionOnlyReceivesRealChanges()
{
    Preview preview;
    Record record;
    Receiver receiver;
    receiver.initConnections(preview.m_context);
    ThemeSubscription subscription = record.subscribe(preview.m_context, receiver);
    deliverQueuedCalls();
    checkStart(record, preview.m_blue, 10);
    CHECK(record.m_changes.empty());
    CHECK(receiver.m_direct.empty());

    preview.submit(preview.m_green, 11);
    deliverQueuedCalls();
    CHECK(record.m_changes.size() == 1);
    CHECK(receiver.m_direct.size() == 1);
    for (const ThemeStateChangePtr &change : {record.m_changes.front(), receiver.m_direct.front()})
    {
        checkChange(change, preview.m_green, 11);
    }
    subscription.cancel();
    preview.submit(preview.m_dark, 12);
    deliverQueuedCalls();
    CHECK(record.m_changes.size() == 1);
    CHECK(receiver.m_direct.size() == 2);
    checkChange(receiver.m_direct.back(), preview.m_dark, 12);
}

void rejectsMissingCallbackBeforeDelivery()
{
    Preview preview;
    QObject receiver;
    bool called = false;
    for (bool missingInitial : {true, false})
    {
        std::function<void(ThemeState, quint64)> initial;
        std::function<void(ThemeStateChangePtr)> changed;
        if (missingInitial)
        {
            changed = [&called](ThemeStateChangePtr) { called = true; };
        }
        else
        {
            initial = [&called](ThemeState, quint64) { called = true; };
        }
        try
        {
            const ThemeSubscription subscription = preview.m_context.subscribe(receiver, initial, changed);
            CHECK(false);
        }
        catch (const std::invalid_argument &)
        {
            CHECK(!called);
        }
    }
    preview.submit(preview.m_green, 11);
    deliverQueuedCalls();
    CHECK(!called);
}
} // namespace

int main(int argc, char **argv)
{
    QCoreApplication application(argc, argv);
    synchronizesNewContext();
    addingThirdSubscriptionOnlySynchronizesNewcomer();
    sameReceiverStartsAtDifferentRevisions();
    directConnectionOnlyReceivesRealChanges();
    rejectsMissingCallbackBeforeDelivery();
    return 0;
}
