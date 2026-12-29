#include "ThemeSubscriptionSamples.h"

#include "ThemeTransaction.h"

#include <QCoreApplication>

namespace
{
using namespace x76c::style;
using namespace x76c::style::tests::subscriptionSamples;

void joinsAfterCommitBeforePublication()
{
    Handover handover;
    Preview &preview = handover.m_preview;
    Receiver observer;
    observer.initConnections(preview.m_context);
    deliverQueuedCalls();
    const ThemeSubmissionResult result = ThemeTransaction::submit(preview.m_context,
                                                                  preview.m_green,
                                                                  [&handover, &observer]() noexcept
                                                                  {
                                                                      CHECK(observer.m_direct.empty());
                                                                      CHECK(handover.m_first.m_changes.empty());
                                                                      CHECK(handover.m_second.m_changes.empty());
                                                                      handover.join();
                                                                  });
    CHECK(result.status() == ThemeSubmissionResult::Status::Changed);
    CHECK(result.confirmedRevision() == 11);
    CHECK(preview.m_context.revision() == 11);
    checkState(preview.m_context.state(), preview.m_green);
    CHECK(observer.m_direct.size() == 1);
    checkChange(observer.m_direct.front(), preview.m_green, 11);
    handover.finish();
    CHECK(observer.m_direct.size() == 2);
    checkChange(observer.m_direct.back(), preview.m_dark, 12);
}
} // namespace

int main(int argc, char **argv)
{
    QCoreApplication application(argc, argv);
    joinsAfterCommitBeforePublication();
    return 0;
}
