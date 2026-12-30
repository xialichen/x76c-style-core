#include "ThemeSubscriptionSamples.h"

#include <QPointer>

#include <functional>
#include <initializer_list>
#include <optional>
#include <stdexcept>
#include <type_traits>
#include <vector>

namespace
{
using namespace x76c::style;
using namespace x76c::style::tests::subscriptionSamples;

static_assert(std::is_move_constructible_v<ThemeSubscription> && std::is_move_assignable_v<ThemeSubscription>);
static_assert(!std::is_copy_constructible_v<ThemeSubscription> && !std::is_copy_assignable_v<ThemeSubscription>);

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

void checkContinuousDelivery(const Record &record, const Preview &preview)
{
    checkStart(record, preview.m_blue, 10);
    CHECK(record.m_changes.size() == 2);
    checkChange(record.m_changes.front(), preview.m_green, 11);
    checkChange(record.m_changes.back(), preview.m_dark, 12);
}

void cancelsOnlyOneSubscriptionOfSameReceiver()
{
    Preview preview;
    Record first;
    Record second;
    QObject receiver;
    ThemeSubscription one = first.subscribe(preview.m_context, receiver);
    const ThemeSubscription two = second.subscribe(preview.m_context, receiver);
    deliverQueuedCalls();
    checkStart(first, preview.m_blue, 10);

    one.cancel();
    preview.submit(preview.m_green, 11);
    preview.submit(preview.m_dark, 12);
    deliverQueuedCalls();
    checkStart(first, preview.m_blue, 10);
    CHECK(first.m_changes.empty());
    checkContinuousDelivery(second, preview);
}

void repeatedCancellationAndDestructionAreIdempotent()
{
    Preview preview;
    Record cancelled;
    Record observer;
    QObject receiver;
    QObject otherReceiver;
    const ThemeSubscription other = observer.subscribe(preview.m_context, otherReceiver);
    {
        ThemeSubscription subscription = cancelled.subscribe(preview.m_context, receiver);
        deliverQueuedCalls();
        checkStart(cancelled, preview.m_blue, 10);
        subscription.cancel();
        subscription.cancel();
        preview.submit(preview.m_green, 11);
    }
    deliverQueuedCalls();
    CHECK(preview.m_context.revision() == 11);
    checkState(preview.m_context.state(), preview.m_green);
    CHECK(cancelled.m_changes.empty());
    CHECK(observer.m_changes.size() == 1);
    preview.submit(preview.m_dark, 12);
    deliverQueuedCalls();
    checkStart(cancelled, preview.m_blue, 10);
    CHECK(cancelled.m_changes.empty());
    checkContinuousDelivery(observer, preview);
}

void selfCancellationLetsCurrentCallbackFinish()
{
    Preview preview;
    Record self;
    Record observer;
    QObject receiver;
    bool finished = false;
    ThemeSubscription subscription = self.subscribe(preview.m_context, receiver);
    const ThemeSubscription other = observer.subscribe(preview.m_context, receiver);
    self.m_onChange = [&subscription, &finished]
    {
        subscription.cancel();
        finished = true;
    };

    preview.submit(preview.m_green, 11);
    deliverQueuedCalls();
    CHECK(finished);
    preview.submit(preview.m_dark, 12);
    deliverQueuedCalls();
    checkStart(self, preview.m_blue, 10);
    CHECK(self.m_changes.size() == 1);
    checkChange(self.m_changes.front(), preview.m_green, 11);
    checkContinuousDelivery(observer, preview);
}

void joinsDuringSynchronousChange()
{
    Handover handover;
    handover.m_first.m_onChange = [&handover]() { handover.join(); };
    handover.m_preview.submit(handover.m_preview.m_green, 11);
    handover.m_first.m_onChange = {};
    handover.finish();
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

void idleContextDestructionPublishesNothing()
{
    Record record;
    Receiver receiver;
    std::optional<ThemeSubscription> subscription;
    QPointer<ThemeContext> context;
    {
        Preview preview;
        preview.submit(preview.m_dark, 11);
        context = &preview.m_context;
        receiver.initConnections(preview.m_context);
        subscription.emplace(record.subscribe(preview.m_context, receiver));
        deliverQueuedCalls();
        checkStart(record, preview.m_dark, 11);
        CHECK(preview.m_context.revision() == 11);
        checkState(preview.m_context.state(), preview.m_dark);
        CHECK(record.m_changes.empty() && receiver.m_direct.empty());
    }
    CHECK(context.isNull());
    deliverQueuedCalls();
    CHECK(record.m_initial.size() == 1);
    CHECK(record.m_changes.empty() && receiver.m_direct.empty());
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

void explicitQueueKeepsOrder()
{
    Preview preview;
    QObject receiver;
    std::vector<quint64> revisions;
    ThemeSubscription subscription = preview.m_context.subscribeQueued(
        receiver,
        [&revisions, &preview](ThemeState initial, quint64 revision)
        {
            CHECK(revisions.empty() && revision == 10);
            checkState(initial, preview.m_blue);
            revisions.push_back(revision);
        },
        [&revisions](ThemeStateChangePtr change)
        {
            CHECK(change && !revisions.empty() && change->previousRevision() == revisions.back());
            revisions.push_back(change->currentRevision());
        });
    preview.submit(preview.m_green, 11);
    preview.submit(preview.m_dark, 12);
    CHECK(revisions.empty());
    deliverQueuedCalls();
    const std::vector<quint64> expected{10, 11, 12};
    CHECK(revisions == expected);
    preview.submit(preview.m_blue, 13);
    subscription.cancel();
    deliverQueuedCalls();
    CHECK(revisions == expected);
}
} // namespace

int main(int argc, char **argv)
{
    QCoreApplication application(argc, argv);
    synchronizesNewContext();
    addingThirdSubscriptionOnlySynchronizesNewcomer();
    sameReceiverStartsAtDifferentRevisions();
    cancelsOnlyOneSubscriptionOfSameReceiver();
    repeatedCancellationAndDestructionAreIdempotent();
    selfCancellationLetsCurrentCallbackFinish();
    joinsDuringSynchronousChange();
    directConnectionOnlyReceivesRealChanges();
    idleContextDestructionPublishesNothing();
    rejectsMissingCallbackBeforeDelivery();
    explicitQueueKeepsOrder();
    return 0;
}
