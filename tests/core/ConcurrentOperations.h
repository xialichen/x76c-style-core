#ifndef X76C_TESTS_CONCURRENTOPERATIONS_H
#define X76C_TESTS_CONCURRENTOPERATIONS_H

#include <array>
#include <condition_variable>
#include <cstddef>
#include <mutex>
#include <thread>

namespace x76c::style::tests
{
// 等所有线程就绪后再放行，调用方决定独立输入和共享只读输入的覆盖方式。
template <typename Operation> void runTogether(const Operation &operation)
{
    std::array<std::thread, 4> workers;
    std::mutex mutex;
    std::condition_variable start;
    std::size_t ready = 0;
    for (std::thread &worker : workers)
    {
        worker = std::thread(
            [&mutex, &start, &ready, &operation, count = workers.size()]()
            {
                std::unique_lock<std::mutex> lock(mutex);
                ++ready;
                start.notify_all();
                start.wait(lock, [&ready, count]() { return ready == count; });
                lock.unlock();
                operation();
            });
    }
    for (std::thread &worker : workers)
    {
        worker.join();
    }
}
} // namespace x76c::style::tests
#endif // X76C_TESTS_CONCURRENTOPERATIONS_H
