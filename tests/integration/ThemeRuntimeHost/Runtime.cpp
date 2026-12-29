#include "Runtime.h"
#include <x76c/style/ThemeContext.h>

#include <QCoreApplication>
#include <QEvent>
#include <QMetaObject>
#include <QSemaphore>
#include <QThread>
#include <QtGlobal>

#include <future>
#include <memory>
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

namespace runtime
{
using namespace x76c::style;

namespace
{
void checkState(const ThemeState &actual, const ThemeState &expected)
{
    CHECK(actual.appearance() == expected.appearance());
    CHECK(ThemeChangeSet::compare(actual.snapshot(), expected.snapshot()).isEmpty());
}

void checkChange(const ThemeStateChangePtr &change,
                 const ThemeState &before,
                 const ThemeState &after,
                 quint64 revision,
                 const std::optional<TokenId> &token = std::nullopt)
{
    CHECK(change && change->previousRevision() == revision - 1);
    CHECK(change->currentRevision() == revision);
    CHECK(change->appearanceChanged() == (before.appearance() != after.appearance()));
    checkState(change->state(), after);
    const ThemeChangeSet direct = ThemeChangeSet::compare(before.snapshot(), after.snapshot());
    if (token)
    {
        CHECK(direct.entries().size() == 1);
        CHECK(direct.kind(token.value()) == ThemeChangeSet::Kind::Modified);
    }
    else
    {
        CHECK(direct.isEmpty());
    }
    CHECK(change->changes().entries() == direct.entries());
}

struct PausedDelivery final
{
    PausedDelivery(const ThemeState &light, const ThemeState &dark) : m_light(light), m_dark(dark) {}

    void waitForCancellation(const ThemeStateChangePtr &change)
    {
        checkChange(change, m_light, m_dark, 12);
        // 消费者另启任务并保留通知，任务的完成不依赖订阅或回调的存续。
        m_task = std::async(std::launch::async,
                            [this, change]
                            {
                                m_taskStarted.release();
                                m_finishTask.acquire();
                                return change->currentRevision();
                            });
        m_taskStarted.acquire();
        m_entered.release();
        m_resume.acquire();
        checkChange(change, m_light, m_dark, 12);
        m_completed = true;
    }

    const ThemeState &m_light;
    const ThemeState &m_dark;
    QSemaphore m_entered;
    QSemaphore m_resume;
    bool m_completed = false;
    QSemaphore m_taskStarted;
    QSemaphore m_finishTask;
    std::future<quint64> m_task;
};

struct Receiver final : QObject
{
    static void initConnections(ThemeContext &context, Receiver &receiver, Qt::ConnectionType delivery)
    {
        CHECK(
            connect(&context, &ThemeContext::sig_stateChanged, &receiver, &Receiver::onContextStateChanged, delivery));
    }

    ThemeSubscription subscribe(ThemeContext &context, const ThemeState &start, PausedDelivery *pause = nullptr)
    {
        return context.subscribe(
            *this,
            [this, start](ThemeState state, quint64 revision) { checkInitial(state, revision, start); },
            [this, pause](ThemeStateChangePtr change) { recordChange(change, pause); });
    }

    void checkInitial(const ThemeState &state, quint64 revision, const ThemeState &start)
    {
        CHECK(QThread::currentThread() == thread());
        CHECK(!m_started && m_records.empty() && revision == 10);
        checkState(state, start);
        m_started = true;
    }

    void recordChange(const ThemeStateChangePtr &change, PausedDelivery *pause)
    {
        CHECK(m_started && change);
        onContextStateChanged(change);
        if (pause && change->currentRevision() == 12)
        {
            pause->waitForCancellation(change);
        }
    }

    void onContextStateChanged(ThemeStateChangePtr change)
    {
        CHECK(QThread::currentThread() == thread());
        m_records.push_back(change);
    }

    bool m_started = false;
    std::vector<ThemeStateChangePtr> m_records;
};

void submit(ThemeContext &context, const ThemeState &candidate, quint64 revision)
{
    const ThemeSubmissionResult result = context.submit(candidate);
    CHECK(result.status() == ThemeSubmissionResult::Status::Changed && !result.failure());
    CHECK(result.confirmedRevision() == revision);
}

void checkContext(const ThemeContext &context, const Receiver &receiver, const ThemeState &expected, quint64 revision)
{
    CHECK(context.thread() == QThread::currentThread());
    CHECK(context.revision() == revision);
    checkState(context.state(), expected);
    CHECK(receiver.m_records.size() == revision);
}

void verifyContextIsolation(const ThemeState &blue, const ThemeState &green, Receiver &queuedPreview)
{
    CHECK(QThread::currentThread() != QCoreApplication::instance()->thread());
    ThemeContext mainContext(blue);
    ThemeContext preview(blue);
    Receiver mainReceiver;
    Receiver previewReceiver;
    Receiver::initConnections(mainContext, mainReceiver, Qt::DirectConnection);
    Receiver::initConnections(preview, previewReceiver, Qt::DirectConnection);
    Receiver::initConnections(preview, queuedPreview, Qt::QueuedConnection);
    checkContext(mainContext, mainReceiver, blue, 0);
    checkContext(preview, previewReceiver, blue, 0);

    submit(preview, green, 1);
    checkContext(preview, previewReceiver, green, 1);
    checkChange(previewReceiver.m_records.front(), blue, green, 1, X76C_TOKEN_ID("color.accent"));
    checkContext(mainContext, mainReceiver, blue, 0);

    submit(mainContext, green, 1);
    checkContext(mainContext, mainReceiver, green, 1);
    checkChange(mainReceiver.m_records.front(), blue, green, 1, X76C_TOKEN_ID("color.accent"));
    checkContext(preview, previewReceiver, green, 1);

    submit(preview, blue, 2);
    checkContext(preview, previewReceiver, blue, 2);
    checkChange(previewReceiver.m_records.back(), green, blue, 2, X76C_TOKEN_ID("color.accent"));
    checkContext(mainContext, mainReceiver, green, 1);
}
} // namespace

void run(const ThemeSnapshot &blue, const ThemeSnapshot &green, EffectiveAppearance appearance)
{
    Receiver queuedPreview;
    const std::unique_ptr<QThread> worker(QThread::create(
        [blue, green, appearance, &queuedPreview]
        { verifyContextIsolation(ThemeState(blue, appearance), ThemeState(green, appearance), queuedPreview); }));
    worker->start();
    CHECK(worker->wait());
    // 故意等两个上下文均已销毁才交付，不跨线程回查上下文。
    CHECK(queuedPreview.m_records.empty());
    QCoreApplication::sendPostedEvents(&queuedPreview, QEvent::MetaCall);
    CHECK(queuedPreview.m_records.size() == 2);
    const ThemeState initial(blue, appearance);
    const ThemeState alternate(green, appearance);
    checkChange(queuedPreview.m_records.front(), initial, alternate, 1, X76C_TOKEN_ID("color.accent"));
    checkChange(queuedPreview.m_records.back(), alternate, initial, 2, X76C_TOKEN_ID("color.accent"));
}

void verifySlowCancellation(const ThemeSnapshot &blue, const ThemeSnapshot &green)
{
    const ThemeState initial(blue, EffectiveAppearance::Light);
    const ThemeState alternate(green, EffectiveAppearance::Light);
    ThemeContext mainContext(initial);
    ThemeContext preview(initial);
    Receiver mainReceiver;
    Receiver previewReceiver;
    Receiver::initConnections(mainContext, mainReceiver, Qt::DirectConnection);
    Receiver::initConnections(preview, previewReceiver, Qt::DirectConnection);
    checkContext(preview, previewReceiver, initial, 0);
    for (quint64 revision = 1; revision <= 10; ++revision)
    {
        const ThemeState &candidate = revision % 2 == 1 ? alternate : initial;
        submit(preview, candidate, revision);
        checkContext(preview, previewReceiver, candidate, revision);
    }

    const ThemeState dark(green, EffectiveAppearance::Dark);
    PausedDelivery pause(alternate, dark);
    QThread delivery;
    Receiver fast;
    Receiver slow;
    slow.moveToThread(&delivery);
    delivery.start();
    const ThemeSubscription fastSubscription = fast.subscribe(preview, initial);
    ThemeSubscription slowSubscription = slow.subscribe(preview, initial, &pause);
    // 在接收线程排入屏障，越过此前提交对应的排队交付后再读记录。
    const auto drain = [&slow] { CHECK(QMetaObject::invokeMethod(&slow, [] {}, Qt::BlockingQueuedConnection)); };
    drain();
    CHECK(fast.m_started && slow.m_started && fast.m_records.empty() && slow.m_records.empty());

    submit(preview, alternate, 11);
    drain();
    checkContext(preview, previewReceiver, alternate, 11);
    CHECK(fast.m_records.size() == 1 && slow.m_records.size() == 1);
    const ThemeStateChangePtr retained = slow.m_records.front();
    checkChange(retained, initial, alternate, 11, X76C_TOKEN_ID("accent"));
    checkChange(fast.m_records.front(), initial, alternate, 11, X76C_TOKEN_ID("accent"));

    const ThemeSubmissionResult repeated = preview.submit(alternate);
    CHECK(repeated.status() == ThemeSubmissionResult::Status::Unchanged && !repeated.failure());
    CHECK(repeated.confirmedRevision() == 11);
    drain();
    checkContext(preview, previewReceiver, alternate, 11);
    CHECK(fast.m_records.size() == 1 && slow.m_records.size() == 1);
    checkContext(mainContext, mainReceiver, initial, 0);

    submit(preview, dark, 12);
    pause.m_entered.acquire();
    checkContext(preview, previewReceiver, dark, 12);
    CHECK(slow.m_records.size() == 2 && !pause.m_completed);
    submit(preview, initial, 13);
    checkContext(preview, previewReceiver, initial, 13);
    // 所属线程必须先从取消返回，才能放行接收线程中已进入的回调。
    slowSubscription.cancel();
    CHECK(!pause.m_completed);
    pause.m_resume.release();
    drain();
    CHECK(pause.m_completed && slow.m_records.size() == 2);
    pause.m_finishTask.release();
    CHECK(pause.m_task.get() == 12);
    checkChange(slow.m_records.back(), alternate, dark, 12);
    checkChange(retained, initial, alternate, 11, X76C_TOKEN_ID("accent"));
    CHECK(fast.m_records.size() == 3);
    checkChange(fast.m_records.front(), initial, alternate, 11, X76C_TOKEN_ID("accent"));
    checkChange(fast.m_records[1], alternate, dark, 12);
    checkChange(fast.m_records.back(), dark, initial, 13, X76C_TOKEN_ID("accent"));
    checkContext(preview, previewReceiver, initial, 13);
    checkContext(mainContext, mainReceiver, initial, 0);

    QThread *const owner = QThread::currentThread();
    CHECK(QMetaObject::invokeMethod(&slow, [&slow, owner] { slow.moveToThread(owner); }, Qt::BlockingQueuedConnection));
    delivery.quit();
    CHECK(delivery.wait());
}
} // namespace runtime
