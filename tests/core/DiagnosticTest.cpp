#include <x76c/style/Diagnostic.h>
#include <x76c/style/TokenId.h>

#include "DiagnosticReplacement.h"

#include <QLoggingCategory>

#include <type_traits>

namespace
{
using namespace x76c::style;

void checkIdentity()
{
    static_assert(!std::is_default_constructible_v<DiagnosticId>);
    static_assert(!std::is_constructible_v<DiagnosticId, TokenId> && !std::is_constructible_v<TokenId, DiagnosticId>);
    static_assert(!std::is_constructible_v<DiagnosticId, QString, QString>);
    const QString domain = QStringLiteral("thirdparty.\u6750\u8d28");
    const QString code = QStringLiteral("InvalidRadius");
    const auto id = DiagnosticId::create(domain, code);
    CHECK(id && id->domain() == domain && id->code() == code);
    CHECK(*id == DiagnosticId::create(domain, code).value());
    CHECK(*id != DiagnosticId::create(QStringLiteral("other"), code).value());
    CHECK(*id != DiagnosticId::create(domain, QStringLiteral("Missing")).value());
    CHECK(*id != DiagnosticId::create(domain.toUpper(), code).value());
    CHECK(*id != DiagnosticId::create(domain, code.toLower()).value());
    CHECK(*id != DiagnosticId::create(domain + code.left(1), code.mid(1)).value());
}

void checkRejectedNames()
{
    const QString valid = QStringLiteral("valid");
    CHECK(!DiagnosticId::create(QString{}, valid));
    CHECK(!DiagnosticId::create(valid, QString{}));
    CHECK(!DiagnosticId::create(QStringLiteral(" a"), valid));
    CHECK(!DiagnosticId::create(valid, QStringLiteral("a ")));
    for (int unit : {0, 9, 0x20, 0x7f, 0x9f, 0x3000})
    {
        const QString invalid = QStringLiteral("a") + QChar(unit) + QStringLiteral("b");
        CHECK(invalid.size() == 3 && invalid.at(1).unicode() == unit);
        CHECK(!DiagnosticId::create(invalid, valid));
        CHECK(!DiagnosticId::create(valid, invalid));
    }
}

DiagnosticId invalidRadius()
{
    return DiagnosticId::create(QStringLiteral("thirdparty.material"), QStringLiteral("InvalidRadius")).value();
}

void checkCompleteReport()
{
    static_assert(!std::is_default_constructible_v<Diagnostic>);
    static_assert(!std::is_constructible_v<Diagnostic, DiagnosticId, DiagnosticSeverity, QString>);
    static_assert(std::is_nothrow_copy_assignable_v<Diagnostic>);
    const QString message = QStringLiteral("  Invalid radius for \u6750\u8d28.\n");
    QVector<Diagnostic> reports;
    for (DiagnosticSeverity severity :
         {DiagnosticSeverity::Info, DiagnosticSeverity::Warning, DiagnosticSeverity::Error})
    {
        auto report = Diagnostic::create(invalidRadius(), severity, message);
        CHECK(report && report->severity() == severity && report->message() == message);
        static_assert(std::is_same_v<decltype(report->id()), const DiagnosticId &>);
        static_assert(std::is_same_v<decltype(report->message()), const QString &>);
        reports.append(*report);
    }
    const QVector<Diagnostic> original = reports;
    reports[0] =
        Diagnostic::create(invalidRadius(), DiagnosticSeverity::Error, QStringLiteral("Radius is negative.")).value();
    CHECK(original.first().id() == reports.first().id() && original.first().message() == message);
    CHECK(original.first().severity() == DiagnosticSeverity::Info &&
          reports.first().severity() == DiagnosticSeverity::Error);
    CHECK(reports.first().message() == QStringLiteral("Radius is negative."));
}

void checkRejectedReports()
{
    for (const QString &blank : {QString{}, QStringLiteral(""), QStringLiteral(" \n\t\u00a0\u3000")})
    {
        CHECK(!Diagnostic::create(invalidRadius(), DiagnosticSeverity::Info, blank));
    }
    for (int unknown : {-1, 3, 256})
    {
        CHECK(!Diagnostic::create(
            invalidRadius(), static_cast<DiagnosticSeverity>(unknown), QStringLiteral("Invalid radius.")));
    }
}

QString borrowed(const QString &buffer)
{
    return QString::fromRawData(buffer.constData(), buffer.size());
}

Diagnostic reportFromMemory()
{
    QString domain = QStringLiteral("thirdparty.material");
    QString code = QStringLiteral("InvalidRadius");
    QString message = QStringLiteral(" Invalid\0radius.\n");
    CHECK(message.size() == 17);
    domain.detach();
    code.detach();
    message.detach();
    const auto id = DiagnosticId::create(borrowed(domain), borrowed(code));
    CHECK(id);
    domain.fill(QChar('x'));
    code.fill(QChar('y'));
    CHECK(*id == invalidRadius());
    const auto report = Diagnostic::create(*id, DiagnosticSeverity::Error, borrowed(message));
    CHECK(report);
    message.fill(QChar('z'));
    CHECK(report->id() == invalidRadius());
    CHECK(report->message() == QStringLiteral(" Invalid\0radius.\n"));
    return *report;
}

void checkOwnedText()
{
    const Diagnostic report = reportFromMemory();
    CHECK(report.id() == invalidRadius() && report.severity() == DiagnosticSeverity::Error);
    CHECK(report.message() == QStringLiteral(" Invalid\0radius.\n"));
}

Diagnostic locatedReport()
{
    QString buffer = QStringLiteral("Acrylic\0dark");
    buffer.detach();
    const QString text = borrowed(buffer);
    const auto batch =
        DiagnosticArguments::create({{QStringLiteral("material"), text}, {QStringLiteral("radius"), -0.5}});
    CHECK(batch.hasValue());
    QString location = QStringLiteral("memory:3:7\0end");
    QString additional = QStringLiteral("depth=2\0debug");
    location.detach();
    additional.detach();
    const DiagnosticContext context{text, borrowed(location), borrowed(additional)};
    const auto report = Diagnostic::create(
        invalidRadius(), DiagnosticSeverity::Error, QStringLiteral("Negative radius."), *batch.valueOrNull(), context);
    CHECK(report);
    buffer.fill(QChar('x'));
    location.fill(QChar('x'));
    additional.fill(QChar('x'));
    CHECK(report->context().subject == QStringLiteral("Acrylic\0dark"));
    return *report;
}

void checkOwnedDetails()
{
    const Diagnostic plain = reportFromMemory();
    CHECK(plain.arguments().isEmpty() && plain.context().location.isNull());
    Diagnostic report = locatedReport();
    static_assert(std::is_same_v<decltype(report.arguments()), const DiagnosticArguments &>);
    static_assert(std::is_same_v<decltype(report.context()), const DiagnosticContext &>);
    const Diagnostic saved = report;
    report = plain;
    CHECK(saved.id() == report.id() && report.context().subject.isNull());
    CHECK(saved.message() == QStringLiteral("Negative radius."));
    CHECK(saved.context().subject == QStringLiteral("Acrylic\0dark"));
    CHECK(saved.context().location == QStringLiteral("memory:3:7\0end"));
    CHECK(saved.context().additional == QStringLiteral("depth=2\0debug"));
    CHECK(saved.arguments().size() == 2);
    quint64 count = 0;
    for (const DiagnosticArgumentEntry &entry : saved.arguments())
    {
        CHECK(!entry.name().isEmpty());
        ++count;
    }
    CHECK(count == 2);
    const auto *material = saved.arguments().find(QStringLiteral("material"));
    CHECK(material && material->getIf<QString>() && *material->getIf<QString>() == QStringLiteral("Acrylic\0dark"));
}

// 扩展和展示层都只使用公开接口。日志不参与诊断创建或契约判断。
Diagnostic reportRadius(const DiagnosticArguments &arguments, const QLoggingCategory &log)
{
    qCWarning(log, "Material radius out of bounds");
    return Diagnostic::create(invalidRadius(),
                              DiagnosticSeverity::Error,
                              QStringLiteral("Radius must be nonnegative."),
                              arguments,
                              {QStringLiteral("panel.surface"), {}, {}})
        .value();
}

template <typename T> const T *argument(const Diagnostic &report, const QString &name)
{
    const auto *value = report.arguments().find(name);
    return value ? value->getIf<T>() : nullptr;
}

QString materialHint(const Diagnostic &report, bool chinese)
{
    const QString *material = argument<QString>(report, QStringLiteral("material"));
    const double *radius = argument<double>(report, QStringLiteral("radius"));
    if (report.id() != invalidRadius() || !material || material->isEmpty() || !radius)
    {
        return {};
    }
    const QString pattern =
        chinese ? QStringLiteral("%1: \u534a\u5f84\u65e0\u6548 %2") : QStringLiteral("%1: invalid radius %2");
    return pattern.arg(*material, QString::number(*radius));
}

void checkMaterialMessages()
{
    const Diagnostic original = locatedReport();
    const QString english = QStringLiteral("Acrylic\0dark: invalid radius -0.5");
    const QString chinese = QStringLiteral("Acrylic\0dark: \u534a\u5f84\u65e0\u6548 -0.5");
    QLoggingCategory log("thirdparty.material");
    for (bool enabled : {false, true})
    {
        log.setEnabled(QtWarningMsg, enabled);
        const Diagnostic report = reportRadius(original.arguments(), log);
        CHECK(report.id() == original.id() && report.severity() == original.severity());
        CHECK(report.context().subject == QStringLiteral("panel.surface"));
        CHECK(report.context().additional.isNull() && report.message() != original.message());
        CHECK(materialHint(report, false) == english);
        CHECK(materialHint(report, true) == chinese);
        CHECK(materialHint(original, true) == chinese);
        CHECK(materialHint(original, false) == english);
    }
    const auto foreign = DiagnosticId::create(QStringLiteral("other"), invalidRadius().code());
    CHECK(foreign);
    const auto other = Diagnostic::create(*foreign, original.severity(), original.message(), original.arguments());
    CHECK(other && materialHint(*other, true).isNull());
    CHECK(materialHint(reportFromMemory(), true).isNull());
    const auto wrong = DiagnosticArguments::create(
        {{QStringLiteral("material"), QStringLiteral("Acrylic")}, {QStringLiteral("radius"), QStringLiteral("-0.5")}});
    CHECK(wrong.hasValue() && materialHint(reportRadius(*wrong.valueOrNull(), log), true).isNull());
}

// 对照已知的引用关系检查含义，通用诊断本身无法识别两个字符串传反。
bool matchesReference(std::initializer_list<DiagnosticArgumentEntry> entries)
{
    const auto id = DiagnosticId::create(QStringLiteral("example.token"), QStringLiteral("MissingReference"));
    const auto batch = DiagnosticArguments::create(entries);
    CHECK(id && batch.hasValue());
    const auto report =
        Diagnostic::create(*id,
                           DiagnosticSeverity::Error,
                           QStringLiteral("Token 'button.background' references missing token 'color.primary'."),
                           *batch.valueOrNull());
    CHECK(report && report->id() == *id && report->context().location.isNull());
    const QString *source = argument<QString>(*report, QStringLiteral("sourceToken"));
    const QString *target = argument<QString>(*report, QStringLiteral("targetToken"));
    const auto *suggestion = report->arguments().find(QStringLiteral("suggestion"));
    return source && *source == QStringLiteral("button.background") && target &&
           *target == QStringLiteral("color.primary") && (!suggestion || suggestion->getIf<QString>());
}

void checkReferenceContract()
{
    const QString source = QStringLiteral("button.background");
    const QString target = QStringLiteral("color.primary");
    const DiagnosticArgumentEntry from(QStringLiteral("sourceToken"), source);
    const DiagnosticArgumentEntry to(QStringLiteral("targetToken"), target);
    const QString hint = QStringLiteral("suggestion");
    CHECK(matchesReference({from, to}));
    CHECK(matchesReference({from, to, {hint, QStringLiteral("color.accent")}}));
    CHECK(!matchesReference({from, to, {hint, false}}));
    CHECK(!matchesReference({{QStringLiteral("tokenName"), source}, to}));
    CHECK(!matchesReference({from}));
    CHECK(!matchesReference({from, {to.name(), quint32{1}}}));
    CHECK(!matchesReference({{from.name(), target}, {to.name(), source}}));
}

void checkTokenIds()
{
    using namespace TokenDiagnostics;
    const auto check = [](DiagnosticId (*get)(), const QString &code)
    {
        const DiagnosticId id = get();
        CHECK(id.domain() == QStringLiteral("x76c.style.token") && id.code() == code);
        const auto expected = DiagnosticId::create(QStringLiteral("x76c.style.token"), code);
        CHECK(expected && *expected == get());
    };
    check(emptyIdentifier, QStringLiteral("EmptyIdentifier"));
    check(emptySegment, QStringLiteral("EmptySegment"));
    check(invalidCharacter, QStringLiteral("InvalidCharacter"));
    check(unrepresentableIdentifier, QStringLiteral("UnrepresentableIdentifier"));
}
} // namespace

int main()
{
    checkIdentity();
    checkRejectedNames();
    checkCompleteReport();
    checkRejectedReports();
    checkOwnedText();
    checkOwnedDetails();
    checkMaterialMessages();
    checkReferenceContract();
    checkTokenIds();
}
