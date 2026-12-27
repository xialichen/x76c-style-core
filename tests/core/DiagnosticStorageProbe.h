#ifndef X76C_TESTS_DIAGNOSTIC_STORAGE_PROBE_H
#define X76C_TESTS_DIAGNOSTIC_STORAGE_PROBE_H

#include <cstdlib>
#include <variant>

namespace diagnosticProbe
{
constexpr int MAX_ENTRIES = 3;

struct CopyFailure
{
};

inline bool failBeforeCommit = false;

template <typename T> void checkStorage(const T &) {}

template <typename... Ts> void checkStorage(const std::variant<Ts...> &storage)
{
    if (storage.valueless_by_exception())
    {
        std::abort();
    }
}

template <typename T> void beforeCommit(const T &candidate)
{
    checkStorage(candidate);
    if (failBeforeCommit)
    {
        throw CopyFailure{};
    }
}
} // namespace diagnosticProbe

#endif // X76C_TESTS_DIAGNOSTIC_STORAGE_PROBE_H
