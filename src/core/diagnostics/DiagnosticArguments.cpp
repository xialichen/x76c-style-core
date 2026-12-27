#include <x76c/style/DiagnosticArguments.h>

#include <limits>

#ifdef X76C_DIAGNOSTIC_STORAGE_TEST
#include "DiagnosticStorageProbe.h"
#endif

namespace x76c::style
{
namespace
{
template <typename Storage> Storage prepareReplacement(const Storage &source)
{
    Storage candidate(source);
#ifdef X76C_DIAGNOSTIC_STORAGE_TEST
    diagnosticProbe::beforeCommit(candidate);
#endif
    return candidate;
}
} // namespace

DiagnosticArgumentValue &DiagnosticArgumentValue::operator=(const DiagnosticArgumentValue &other)
{
    // 不直接复制赋值给 variant；新候选准备完毕后才以不抛出的移动提交。
    static_assert(std::is_nothrow_move_assignable_v<decltype(m_value)>);
    m_value = prepareReplacement(other.m_value);
    return *this;
}

DiagnosticArgumentEntry &DiagnosticArgumentEntry::operator=(const DiagnosticArgumentEntry &other)
{
    // 先替换可能抛出的值，成功后提交名称。
    static_assert(std::is_nothrow_copy_assignable_v<QString>);
    m_value = other.m_value;
    m_name = other.m_name;
    return *this;
}

DiagnosticArguments &DiagnosticArguments::operator=(const DiagnosticArguments &other)
{
    static_assert(std::is_nothrow_move_assignable_v<decltype(m_entries)>);
    m_entries = prepareReplacement(other.m_entries);
    return *this;
}

DiagnosticArgumentsCreationResult DiagnosticArguments::create(std::initializer_list<DiagnosticArgumentEntry> entries)
{
    return createBatch(entries);
}

DiagnosticArgumentsCreationResult DiagnosticArguments::create(const QVector<DiagnosticArgumentEntry> &entries)
{
    return createBatch(entries);
}

template <typename Batch> DiagnosticArgumentsCreationResult DiagnosticArguments::createBatch(const Batch &entries)
{
    using Count = QVector<DiagnosticArgumentEntry>::size_type;
    using Code = DiagnosticArgumentsErrorCode;
    using Error = DiagnosticArgumentsCreationError;
    using Result = DiagnosticArgumentsCreationResult;
    // Qt 5 的连续数据受 int 字节数限制，Qt 6 用 qsizetype。仅检查确定的上界，不试分配探测容量。
#ifdef X76C_DIAGNOSTIC_STORAGE_TEST
    constexpr quint64 byteLimit = (diagnosticProbe::MAX_ENTRIES + 1) * sizeof(DiagnosticArgumentEntry);
#else
    constexpr quint64 byteLimit = (std::numeric_limits<Count>::max)();
#endif
    // 两条 x64 基线都要在同一块内存中容纳管理信息和对齐开销。
    // 按一个完整条目留出空间，不引入 Qt 私有头文件或独立业务限额。
    constexpr quint64 limit = byteLimit / sizeof(DiagnosticArgumentEntry) - 1;
    const quint64 count = static_cast<quint64>(entries.size());
    if (count > limit)
    {
        return Result(Error(Code::UnrepresentableCount, limit));
    }

    // 必须逐项写入独立批次；调用方可能早已持有绕过 QVector 写时分离的可写引用。
    DiagnosticArguments arguments;
    arguments.m_entries.reserve(static_cast<Count>(count));
    for (const DiagnosticArgumentEntry &entry : entries)
    {
        if (entry.name().isEmpty())
        {
            return Result(Error(Code::EmptyName, arguments.size()));
        }
        if (arguments.find(entry.name()))
        {
            return Result(Error(Code::DuplicateName, arguments.size()));
        }
        arguments.m_entries.append(entry);
    }
    return Result(arguments);
}

const DiagnosticArgumentValue *DiagnosticArguments::find(const QString &name) const & noexcept
{
    for (const DiagnosticArgumentEntry &entry : m_entries)
    {
        if (entry.name() == name)
        {
            return &entry.value();
        }
    }
    return nullptr;
}

DiagnosticArgumentsCreationResult &DiagnosticArgumentsCreationResult::operator=(
    const DiagnosticArgumentsCreationResult &other)
{
    // 分支切换时不在旧结果上复制容器。先准备完整副本，再用不抛出的构造和交换提交。
    auto candidate = prepareReplacement(other.m_result);
    if (DiagnosticArguments *arguments = std::get_if<DiagnosticArguments>(&candidate))
    {
        static_assert(std::is_nothrow_default_constructible_v<DiagnosticArguments>);
        static_assert(noexcept(arguments->m_entries.swap(arguments->m_entries)));
        m_result.emplace<DiagnosticArguments>().m_entries.swap(arguments->m_entries);
    }
    else
    {
        static_assert(std::is_nothrow_copy_constructible_v<DiagnosticArgumentsCreationError>);
        m_result.emplace<DiagnosticArgumentsCreationError>(std::get<DiagnosticArgumentsCreationError>(candidate));
    }
    return *this;
}
} // namespace x76c::style
