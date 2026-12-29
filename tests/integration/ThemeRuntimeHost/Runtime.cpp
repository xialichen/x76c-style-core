#include "Runtime.h"
#include <x76c/style/ThemeContext.h>

#include <QCoreApplication>
#include <QEvent>
#include <QThread>
#include <QtGlobal>

#include <memory>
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
struct Receiver final : QObject
{
    static void initConnections(ThemeContext &context, Receiver &receiver, Qt::ConnectionType delivery)
    {
        CHECK(
            connect(&context, &ThemeContext::sig_stateChanged, &receiver, &Receiver::onContextStateChanged, delivery));
    }

    void onContextStateChanged(ThemeStateChangePtr change)
    {
        CHECK(QThread::currentThread() == thread());
        m_records.push_back(change);
    }

    std::vector<ThemeStateChangePtr> m_records;
};

void checkState(const ThemeState &actual, const ThemeState &expected)
{
    CHECK(actual.appearance() == expected.appearance());
    CHECK(ThemeChangeSet::compare(actual.snapshot(), expected.snapshot()).isEmpty());
}

void checkChange(const ThemeStateChangePtr &change, const ThemeState &before, const ThemeState &after, quint64 revision)
{
    CHECK(change && change->previousRevision() == revision - 1);
    CHECK(change->currentRevision() == revision);
    CHECK(!change->appearanceChanged());
    checkState(change->state(), after);
    const ThemeChangeSet direct = ThemeChangeSet::compare(before.snapshot(), after.snapshot());
    CHECK(direct.entries().size() == 1);
    CHECK(direct.kind(X76C_TOKEN_ID("color.accent")) == ThemeChangeSet::Kind::Modified);
    CHECK(change->changes().entries() == direct.entries());
}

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

void exercise(const ThemeState &blue, const ThemeState &green, Receiver &queuedPreview)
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
    checkChange(previewReceiver.m_records.front(), blue, green, 1);
    checkContext(mainContext, mainReceiver, blue, 0);

    submit(mainContext, green, 1);
    checkContext(mainContext, mainReceiver, green, 1);
    checkChange(mainReceiver.m_records.front(), blue, green, 1);
    checkContext(preview, previewReceiver, green, 1);

    submit(preview, blue, 2);
    checkContext(preview, previewReceiver, blue, 2);
    checkChange(previewReceiver.m_records.back(), green, blue, 2);
    checkContext(mainContext, mainReceiver, green, 1);
}
} // namespace

void run(const ThemeSnapshot &blue, const ThemeSnapshot &green, EffectiveAppearance appearance)
{
    Receiver queuedPreview;
    const std::unique_ptr<QThread> worker(
        QThread::create([blue, green, appearance, &queuedPreview]
                        { exercise(ThemeState(blue, appearance), ThemeState(green, appearance), queuedPreview); }));
    worker->start();
    CHECK(worker->wait());
    // 故意等两个上下文均已销毁才交付，不跨线程回查上下文。
    CHECK(queuedPreview.m_records.empty());
    QCoreApplication::sendPostedEvents(&queuedPreview, QEvent::MetaCall);
    CHECK(queuedPreview.m_records.size() == 2);
    const ThemeState initial(blue, appearance);
    const ThemeState alternate(green, appearance);
    checkChange(queuedPreview.m_records.front(), initial, alternate, 1);
    checkChange(queuedPreview.m_records.back(), alternate, initial, 2);
}
} // namespace runtime
