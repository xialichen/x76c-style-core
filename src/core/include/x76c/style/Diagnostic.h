#ifndef X76C_STYLE_DIAGNOSTIC_H
#define X76C_STYLE_DIAGNOSTIC_H

#include <x76c/style/DiagnosticArguments.h>
#include <x76c/style/StyleCoreExport.h>

#include <QString>

#include <memory>
#include <optional>

namespace x76c::style
{
/** 问题种类，由扩展自行定义，无须注册。复制和移动均保留源内容。 */
class X76C_STYLECORE_EXPORT DiagnosticId final
{
public:
    /** 域和码均须非空、无空白或控制字符，否则返回空。保留原文，包括非 ASCII 字符。 */
    [[nodiscard]] static std::optional<DiagnosticId> create(const QString &domain, const QString &code);

    /** 复制完整标识。 */
    DiagnosticId(const DiagnosticId &) = default;

    /** 同时替换域和码。 */
    DiagnosticId &operator=(const DiagnosticId &) = default;

    /** 返回诊断域原文。 */
    [[nodiscard]] QString domain() const noexcept
    {
        return m_domain;
    }

    /** 返回域内码原文。 */
    [[nodiscard]] QString code() const noexcept
    {
        return m_code;
    }

    /** 域和码分别按完整文本比较。 */
    bool operator==(const DiagnosticId &other) const noexcept
    {
        return m_domain == other.m_domain && m_code == other.m_code;
    }

    /** 域或码不同即为不同问题。 */
    bool operator!=(const DiagnosticId &other) const noexcept
    {
        return !(*this == other);
    }

private:
    DiagnosticId(const QString &domain, const QString &code) : m_domain(domain), m_code(code) {}

    QString m_domain;
    QString m_code;
};

/** 单次报告的严重程度，不表示操作成败或日志等级。 */
enum class DiagnosticSeverity
{
    Info,    ///< 提示。
    Warning, ///< 警告。
    Error    ///< 错误。
};

/** 报告时可选的定位和排查信息。各字段以空值（QString::isNull()）表示未提供。 */
struct DiagnosticContext
{
    QString m_subject;    ///< 涉及对象的标识，如 Token 完整名称。
    QString m_location;   ///< 来源位置，如资源名及行列或内存输入偏移。
    QString m_additional; ///< 仅供排查的辅助信息，不属于公开参数。
};

/** 独立持有的完整诊断。只读借用截至本对象被整体替换、移动或销毁。 */
class X76C_STYLECORE_EXPORT Diagnostic final
{
public:
    /**
     * 严重程度非法或英文开发者说明为空或全为空白时返回空，不识别语种。
     * 返回后可释放全部输入。参数的必需性和精确类型由诊断域核对。
     */
    [[nodiscard]] static std::optional<Diagnostic> create(const DiagnosticId &id,
                                                          DiagnosticSeverity severity,
                                                          const QString &message,
                                                          const DiagnosticArguments &arguments = {},
                                                          const DiagnosticContext &context = {});

    /** 复制或移动后源诊断仍完整。 */
    Diagnostic(const Diagnostic &) = default;

    /** 整体替换，不改变先前交付的副本。 */
    Diagnostic &operator=(const Diagnostic &) = default;

    /** 借用完整标识，用于判断问题种类。 */
    [[nodiscard]] const DiagnosticId &id() const & noexcept;

    /** 返回本次报告的严重程度。 */
    [[nodiscard]] DiagnosticSeverity severity() const noexcept;

    /** 借用英文说明原文，不应用它判断问题种类。 */
    [[nodiscard]] const QString &message() const & noexcept;

    /** 借用公开参数，未提供时为空集合。 */
    [[nodiscard]] const DiagnosticArguments &arguments() const & noexcept;

    /** 借用本次报告的可选上下文。 */
    [[nodiscard]] const DiagnosticContext &context() const & noexcept;

    const DiagnosticArguments &arguments() const && = delete;
    const DiagnosticContext &context() const && = delete;
    const DiagnosticId &id() const && = delete;
    const QString &message() const && = delete;

private:
    struct Data;

    explicit Diagnostic(const std::shared_ptr<const Data> &data) : m_data(data) {}

    std::shared_ptr<const Data> m_data;
};

namespace TokenDiagnostics
{
/** Token 标识输入为空。 */
[[nodiscard]] X76C_STYLECORE_EXPORT DiagnosticId emptyIdentifier();

/** Token 标识含空分段。 */
[[nodiscard]] X76C_STYLECORE_EXPORT DiagnosticId emptySegment();

/** Token 标识含非法字符。 */
[[nodiscard]] X76C_STYLECORE_EXPORT DiagnosticId invalidCharacter();

/** Token 标识输入无法完整表示。 */
[[nodiscard]] X76C_STYLECORE_EXPORT DiagnosticId unrepresentableIdentifier();
} // namespace TokenDiagnostics
} // namespace x76c::style

#endif // X76C_STYLE_DIAGNOSTIC_H
