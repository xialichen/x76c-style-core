#ifndef X76C_TESTS_DELIVERYTHREAD_H
#define X76C_TESTS_DELIVERYTHREAD_H

#include "ThemeSubscriptionSamples.h"

#include <QMetaObject>
#include <QObject>
#include <QSemaphore>
#include <QThread>

namespace x76c::style::tests::subscriptionSamples
{
// 仅由测试主线程控制。启动后先暂停，接收对象在工作线程内创建并销毁。
class DeliveryThread final : public QThread
{
public:
    DeliveryThread()
    {
        start();
        m_ready.acquire();
        pause();
    }

    ~DeliveryThread() override
    {
        resume();
        quit();
        CHECK(wait());
    }

    QObject &receiver() const
    {
        return *m_receiver;
    }

    void pause()
    {
        CHECK(!m_paused);
        CHECK(QMetaObject::invokeMethod(m_receiver, [this]() { blockDelivery(); }, Qt::QueuedConnection));
        m_ready.acquire();
        m_paused = true;
    }

    void resume()
    {
        if (m_paused)
        {
            m_continue.release();
            m_paused = false;
        }
    }

    void resumeAndDrain()
    {
        resume();
        drain();
    }

    void drain()
    {
        CHECK(!m_paused);
        // 同队列屏障返回后，主线程才能检查此前交付的记录。
        CHECK(QMetaObject::invokeMethod(m_receiver, []() {}, Qt::BlockingQueuedConnection));
    }

private:
    void run() override
    {
        QObject target;
        m_receiver = &target;
        m_ready.release();
        exec();
    }

    void blockDelivery()
    {
        m_ready.release();
        m_continue.acquire();
    }

    QObject *m_receiver = nullptr;
    QSemaphore m_ready;
    QSemaphore m_continue;
    bool m_paused = false;
};
} // namespace x76c::style::tests::subscriptionSamples
#endif // X76C_TESTS_DELIVERYTHREAD_H
