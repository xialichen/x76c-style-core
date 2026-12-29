#include "DeliveryThread.h"
#include "ThemeSubscriptionSamples.h"

#include <optional>

namespace
{
using namespace x76c::style;
using namespace x76c::style::tests::subscriptionSamples;

void startsAtEstablishmentNotRequestOrDelivery()
{
    Preview preview;
    Record early;
    Record late;
    DeliveryThread worker;
    const ThemeSubscription established = early.subscribe(preview.m_context, worker.receiver());
    std::optional<ThemeSubscription> requested;
    CHECK(QMetaObject::invokeMethod(
        &preview.m_context,
        [&preview, &worker, &late, &requested]()
        { requested.emplace(late.subscribe(preview.m_context, worker.receiver())); },
        Qt::QueuedConnection));
    preview.submit(preview.m_green, 11);
    CHECK(!requested);
    deliverQueuedCalls();
    CHECK(requested);
    CHECK(early.m_initial.empty() && late.m_initial.empty());
    worker.resume();
    worker.drain();
    checkStart(early, preview.m_blue, 10);
    CHECK(early.m_changes.size() == 1);
    checkChange(early.m_changes.front(), preview.m_green, 11);
    checkStart(late, preview.m_green, 11);
    CHECK(late.m_changes.empty());
}

void checkThroughDark(const Record &record, const Preview &preview)
{
    checkStart(record, preview.m_blue, 10);
    CHECK(record.m_changes.size() >= 2);
    checkChange(record.m_changes[0], preview.m_green, 11);
    checkChange(record.m_changes[1], preview.m_dark, 12);
}

void roundTripKeepsEveryTransition(bool deliverInitialFirst)
{
    Preview preview;
    Record record;
    DeliveryThread worker;
    const ThemeSubscription subscription = record.subscribe(preview.m_context, worker.receiver());
    if (deliverInitialFirst)
    {
        worker.resume();
        worker.drain();
        checkStart(record, preview.m_blue, 10);
        CHECK(record.m_changes.empty());
        worker.pause();
    }
    preview.submit(preview.m_green, 11);
    preview.submit(preview.m_dark, 12);
    preview.submit(preview.m_blue, 13);
    CHECK(record.m_initial.size() == (deliverInitialFirst ? 1U : 0U));
    CHECK(record.m_changes.empty());
    worker.resume();
    worker.drain();
    CHECK(record.m_changes.size() == 3);
    checkThroughDark(record, preview);
    checkChange(record.m_changes[2], preview.m_blue, 13);
    checkState(record.m_changes[2]->state(), record.m_initial.front().m_state);
}

void slowReceiverDoesNotHoldBackAnotherSubscription()
{
    Preview preview;
    Record fast;
    Record slow;
    DeliveryThread fastThread;
    DeliveryThread slowThread;
    fastThread.resume();
    const ThemeSubscription fastSubscription = fast.subscribe(preview.m_context, fastThread.receiver());
    const ThemeSubscription slowSubscription = slow.subscribe(preview.m_context, slowThread.receiver());
    preview.submit(preview.m_green, 11);
    preview.submit(preview.m_dark, 12);
    fastThread.drain();
    CHECK(fast.m_changes.size() == 2);
    checkThroughDark(fast, preview);
    CHECK(slow.m_initial.empty() && slow.m_changes.empty());
    slowThread.resume();
    slowThread.drain();
    CHECK(slow.m_changes.size() == 2);
    checkThroughDark(slow, preview);
}

void readFirstChange(const ThemeStateChangePtr &change)
{
    CHECK(QThread::currentThread() != QCoreApplication::instance()->thread());
    const ThemeState green(accentSnapshot(QStringLiteral("#00ff00")), EffectiveAppearance::Light);
    checkChange(change, green, 11);
}

void retainedNotificationStillDescribesEleven()
{
    Preview preview;
    Record record;
    QObject receiver;
    const ThemeSubscription subscription = record.subscribe(preview.m_context, receiver);
    preview.submit(preview.m_green, 11);
    deliverQueuedCalls();
    CHECK(record.m_changes.size() == 1);
    const ThemeStateChangePtr first = record.m_changes.front();
    preview.submit(preview.m_dark, 12);
    preview.submit(preview.m_blue, 13);
    DeliveryThread worker;
    worker.resume();
    CHECK(QMetaObject::invokeMethod(
        &worker.receiver(), [first]() { readFirstChange(first); }, Qt::BlockingQueuedConnection));
}

void readDelayedPair(const ThemeStateChangePtr &color, const ThemeStateChangePtr &appearance)
{
    CHECK(QThread::currentThread() != QCoreApplication::instance()->thread());
    const ThemeState red(accentSnapshot(QStringLiteral("#ff0000")), EffectiveAppearance::Light);
    const ThemeState dark(red.snapshot(), EffectiveAppearance::Dark);
    checkAccentChange(color, red, 2, ChangeKind::ColorOnly);
    checkAccentChange(appearance, dark, 3, ChangeKind::AppearanceOnly);
    checkAccentChange(color, red, 2, ChangeKind::ColorOnly);
}

void delayedColorAndAppearanceRemainSeparate()
{
    const ThemeState blue(accentSnapshot(QStringLiteral("#0000ff")), EffectiveAppearance::Light);
    const ThemeState red(accentSnapshot(QStringLiteral("#ff0000")), EffectiveAppearance::Light);
    ThemeContext context(red);
    submitChanged(context, blue, 1);
    Record record;
    DeliveryThread worker;
    const ThemeSubscription subscription = record.subscribe(context, worker.receiver());
    worker.resume();
    worker.drain();
    checkStart(record, blue, 1);
    worker.pause();
    submitChanged(context, red, 2);
    submitChanged(context, ThemeState(red.snapshot(), EffectiveAppearance::Dark), 3);
    CHECK(record.m_changes.empty());
    worker.resume();
    worker.drain();
    CHECK(record.m_changes.size() == 2);
    CHECK(QMetaObject::invokeMethod(
        &worker.receiver(),
        [color = record.m_changes[0], appearance = record.m_changes[1]]() { readDelayedPair(color, appearance); },
        Qt::BlockingQueuedConnection));
}
} // namespace

int main(int argc, char **argv)
{
    QCoreApplication application(argc, argv);
    startsAtEstablishmentNotRequestOrDelivery();
    roundTripKeepsEveryTransition(false);
    roundTripKeepsEveryTransition(true);
    slowReceiverDoesNotHoldBackAnotherSubscription();
    retainedNotificationStillDescribesEleven();
    delayedColorAndAppearanceRemainSeparate();
    return 0;
}
