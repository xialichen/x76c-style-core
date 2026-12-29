#include "DeliveryThread.h"
#include "ThemeSubscriptionSamples.h"

#include <QPointer>

#include <optional>
#include <thread>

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

void cancelBeforeInitialDelivery()
{
    Preview preview;
    Record record;
    DeliveryThread worker;
    ThemeSubscription subscription = record.subscribe(preview.m_context, worker.receiver());
    CHECK(record.m_initial.empty());
    subscription.cancel();
    worker.resumeAndDrain();
    CHECK(record.m_initial.empty() && record.m_changes.empty());
    preview.submit(preview.m_green, 11);
    worker.drain();
    CHECK(record.m_initial.empty() && record.m_changes.empty());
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

void cancelOnlyOnePendingRoundTrip()
{
    Preview preview;
    Record stopped;
    Record active;
    DeliveryThread worker;
    ThemeSubscription subscription = stopped.subscribe(preview.m_context, worker.receiver());
    const ThemeSubscription continuing = active.subscribe(preview.m_context, worker.receiver());
    worker.resumeAndDrain();
    checkStart(stopped, preview.m_blue, 10);
    checkStart(active, preview.m_blue, 10);
    worker.pause();
    preview.submit(preview.m_green, 11);
    preview.submit(preview.m_dark, 12);
    preview.submit(preview.m_blue, 13);
    CHECK(stopped.m_changes.empty() && active.m_changes.empty());
    subscription.cancel();
    worker.resumeAndDrain();
    checkStart(stopped, preview.m_blue, 10);
    CHECK(stopped.m_changes.empty());
    CHECK(active.m_changes.size() == 3);
    checkThroughDark(active, preview);
    checkChange(active.m_changes[2], preview.m_blue, 13);
    CHECK(preview.m_context.revision() == 13);
    checkState(preview.m_context.state(), preview.m_blue);
}

void destroyHandleThenSubscribeAgain()
{
    Preview preview;
    Record original;
    Record replacement;
    DeliveryThread worker;
    {
        const ThemeSubscription subscription = original.subscribe(preview.m_context, worker.receiver());
        worker.resumeAndDrain();
        checkStart(original, preview.m_blue, 10);
        worker.pause();
        preview.submit(preview.m_green, 11);
        CHECK(original.m_changes.empty());
    }
    worker.resumeAndDrain();
    CHECK(original.m_changes.empty());
    const ThemeSubscription next = replacement.subscribe(preview.m_context, worker.receiver());
    worker.drain();
    checkStart(replacement, preview.m_green, 11);
    CHECK(replacement.m_changes.empty());
    preview.submit(preview.m_dark, 12);
    worker.drain();
    CHECK(replacement.m_changes.size() == 1);
    checkChange(replacement.m_changes.front(), preview.m_dark, 12);
    checkStart(original, preview.m_blue, 10);
    CHECK(original.m_changes.empty());
}

void queueGreenChange(Preview &preview)
{
    // 仅在提交期间交出上下文。主线程等待交还，不处理接收对象的队列。
    DeliveryThread worker;
    preview.m_context.moveToThread(&worker);
    worker.resume();
    CHECK(QMetaObject::invokeMethod(
        &worker.receiver(),
        [&preview, owner = QThread::currentThread()]()
        {
            CHECK(preview.m_context.thread() == QThread::currentThread());
            preview.submit(preview.m_green, 11);
            preview.m_context.moveToThread(owner);
        },
        Qt::BlockingQueuedConnection));
    CHECK(preview.m_context.thread() == QThread::currentThread());
}

void destroyReceiverBeforeChangeDelivery()
{
    Preview preview;
    Receiver observer;
    observer.initConnections(preview.m_context);
    Record record;
    std::optional<QObject> receiver(std::in_place);
    const QPointer<QObject> alive(&receiver.value());
    ThemeSubscription subscription = record.subscribe(preview.m_context, receiver.value());
    checkStart(record, preview.m_blue, 10);
    queueGreenChange(preview);
    CHECK(observer.m_direct.empty() && record.m_changes.empty());
    receiver.reset();
    CHECK(alive.isNull());
    deliverQueuedCalls();
    CHECK(observer.m_direct.size() == 1);
    checkChange(observer.m_direct.front(), preview.m_green, 11);
    CHECK(record.m_changes.empty());
    preview.submit(preview.m_dark, 12);
    deliverQueuedCalls();
    CHECK(observer.m_direct.size() == 2);
    checkChange(observer.m_direct.back(), preview.m_dark, 12);
    checkStart(record, preview.m_blue, 10);
    CHECK(record.m_changes.empty());
    subscription.cancel();
}

void destroyContextBeforeDelivery(bool pendingChange)
{
    Record record;
    std::optional<ThemeSubscription> subscription;
    QPointer<QObject> receiver;
    {
        DeliveryThread worker;
        receiver = &worker.receiver();
        QPointer<ThemeContext> context;
        {
            Preview preview;
            context = &preview.m_context;
            subscription.emplace(record.subscribe(preview.m_context, worker.receiver()));
            if (pendingChange)
            {
                worker.resumeAndDrain();
                checkStart(record, preview.m_blue, 10);
                worker.pause();
                preview.submit(preview.m_green, 11);
            }
            CHECK(record.m_initial.size() == (pendingChange ? 1U : 0U));
            CHECK(record.m_changes.empty());
        }
        CHECK(context.isNull());
        CHECK(!receiver.isNull());
        worker.resumeAndDrain();
        CHECK(record.m_initial.size() == (pendingChange ? 1U : 0U));
        CHECK(record.m_changes.empty());
    }
    CHECK(receiver.isNull());
    CHECK(subscription.has_value());
    subscription.value().cancel();
}

ThemeSubscription queueChangeAndCancel(Preview &preview, Receiver &receiver, Record &original)
{
    receiver.initConnections(preview.m_context);
    ThemeSubscription subscription = original.subscribe(preview.m_context, receiver);
    checkStart(original, preview.m_blue, 10);

    queueGreenChange(preview);
    CHECK(receiver.m_direct.empty() && original.m_changes.empty());
    subscription.cancel();
    return subscription;
}

void drainCancelledChange(const Preview &preview, const Receiver &receiver, const Record &original)
{
    CHECK(receiver.m_direct.empty());
    deliverQueuedCalls();
    CHECK(receiver.m_direct.size() == 1);
    checkChange(receiver.m_direct.front(), preview.m_green, 11);
    checkStart(original, preview.m_blue, 10);
    CHECK(original.m_changes.empty());
}

void switchContextBeforeOldDelivery()
{
    Preview preview;
    ThemeContext other(preview.m_dark);
    Receiver receiver;
    Record original;
    Record replacement;
    const ThemeSubscription cancelled = queueChangeAndCancel(preview, receiver, original);
    const ThemeSubscription next = replacement.subscribe(other, receiver);
    checkStart(replacement, preview.m_dark, 0);
    drainCancelledChange(preview, receiver, original);
    checkStart(replacement, preview.m_dark, 0);
    CHECK(replacement.m_changes.empty());
    CHECK(other.revision() == 0);
    checkState(other.state(), preview.m_dark);
}

void resubscribeBeforeOldDelivery()
{
    Preview preview;
    Receiver receiver;
    Record original;
    Record replacement;
    const ThemeSubscription cancelled = queueChangeAndCancel(preview, receiver, original);
    const ThemeSubscription next = replacement.subscribe(preview.m_context, receiver);
    checkStart(replacement, preview.m_green, 11);
    drainCancelledChange(preview, receiver, original);
    CHECK(replacement.m_changes.empty());
    preview.submit(preview.m_dark, 12);
    deliverQueuedCalls();
    checkStart(original, preview.m_blue, 10);
    CHECK(original.m_changes.empty());
    checkStart(replacement, preview.m_green, 11);
    CHECK(replacement.m_changes.size() == 1);
    checkChange(replacement.m_changes.front(), preview.m_dark, 12);
}

void stopFromAnotherThreadBeforeOwnerCleanup(bool destroyHandle)
{
    Preview preview;
    Record stopped;
    Record active;
    DeliveryThread worker;
    std::optional<ThemeSubscription> subscription = stopped.subscribe(preview.m_context, worker.receiver());
    const ThemeSubscription continuing = active.subscribe(preview.m_context, worker.receiver());
    preview.submit(preview.m_green, 11);
    CHECK(stopped.m_initial.empty() && stopped.m_changes.empty());

    // 主线程持有上下文，直到接收端排空并核对记录后才处理清理任务。
    std::thread caller(
        [&subscription, destroyHandle]()
        {
            if (destroyHandle)
            {
                subscription.reset();
            }
            else
            {
                subscription.value().cancel();
            }
        });
    caller.join();
    worker.resumeAndDrain();
    CHECK(stopped.m_initial.empty() && stopped.m_changes.empty());
    checkStart(active, preview.m_blue, 10);
    CHECK(active.m_changes.size() == 1);
    checkChange(active.m_changes.front(), preview.m_green, 11);
    deliverQueuedCalls();
    worker.drain();
    CHECK(stopped.m_initial.empty() && stopped.m_changes.empty());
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
    cancelBeforeInitialDelivery();
    cancelOnlyOnePendingRoundTrip();
    destroyHandleThenSubscribeAgain();
    destroyReceiverBeforeChangeDelivery();
    destroyContextBeforeDelivery(false);
    destroyContextBeforeDelivery(true);
    switchContextBeforeOldDelivery();
    resubscribeBeforeOldDelivery();
    stopFromAnotherThreadBeforeOwnerCleanup(false);
    stopFromAnotherThreadBeforeOwnerCleanup(true);
    roundTripKeepsEveryTransition(false);
    roundTripKeepsEveryTransition(true);
    slowReceiverDoesNotHoldBackAnotherSubscription();
    retainedNotificationStillDescribesEleven();
    delayedColorAndAppearanceRemainSeparate();
    return 0;
}
