#include <x76c/style/Result.h>
#include <x76c/style/TokenId.h>

#include "DiagnosticReplacement.h"

#include <QCoreApplication>
#include <QProcess>
#include <QProcessEnvironment>

#include <csignal>
#include <cstdio>

#ifdef Q_OS_WIN
#include <qt_windows.h>
#ifdef _MSC_VER
#include <crtdbg.h>
#endif
#elif defined(Q_OS_LINUX)
#include <sys/prctl.h>
#endif

namespace
{
using namespace x76c::style;

void prepareChild()
{
#ifdef Q_OS_WIN
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX);
#ifdef _MSC_VER
    _set_abort_behavior(0, _WRITE_ABORT_MSG | _CALL_REPORTFAULT);
#ifdef _DEBUG
    _CrtSetReportMode(_CRT_ERROR, _CRTDBG_MODE_FILE);
    _CrtSetReportFile(_CRT_ERROR, _CRTDBG_FILE_STDERR);
    _CrtSetReportMode(_CRT_ASSERT, _CRTDBG_MODE_FILE);
    _CrtSetReportFile(_CRT_ASSERT, _CRTDBG_FILE_STDERR);
#endif
#endif
    // CRT 默认以普通退出码 3 结束 abort；仅在确实收到 SIGABRT 时标记为异常终止。
    std::signal(SIGABRT, [](int) { TerminateProcess(GetCurrentProcess(), 0xC0000409u); });
#elif defined(Q_OS_LINUX)
    CHECK(prctl(PR_SET_DUMPABLE, 0) == 0);
#endif
}

void recordFatal(QtMsgType type, const QMessageLogContext &, const QString &message)
{
    if (type == QtFatalMsg)
    {
        std::fprintf(stderr, "QtFatalMsg: %s\n", qPrintable(message));
        std::fflush(stderr);
    }
}

enum class Handler
{
    Default,
    Custom
};
enum class Failure
{
    Example,
    Parse
};

void checkTermination(Handler handler, Failure failure)
{
    const bool custom = handler == Handler::Custom;
    const bool parse = failure == Failure::Parse;
    QProcess child;
    QProcessEnvironment environment = QProcessEnvironment::systemEnvironment();
    environment.insert(QStringLiteral("QT_FORCE_STDERR_LOGGING"), QStringLiteral("1"));
    environment.insert(QStringLiteral("QT_MESSAGE_PATTERN"), QStringLiteral("%{type}: %{message}"));
    child.setProcessEnvironment(environment);
    child.start(QCoreApplication::applicationFilePath(),
                QStringList{custom ? QStringLiteral("custom") : QStringLiteral("default"),
                            parse ? QStringLiteral("parse") : QStringLiteral("result")});
    CHECK(child.waitForStarted() && child.waitForFinished(10000));
    const QByteArray output = child.readAllStandardError();
    if (parse)
    {
        CHECK(output.contains("EmptySegment confirmed"));
    }
    CHECK(output.contains(custom ? "QtFatalMsg: Result<T>::value() requires hasValue() == true"
                                 : "fatal: Result<T>::value() requires hasValue() == true"));
    CHECK(!output.contains("continued") && !output.contains("caught"));
    CHECK(child.exitStatus() == QProcess::CrashExit);
#ifdef Q_OS_UNIX
    CHECK(child.exitCode() == SIGABRT);
#endif
}
} // namespace

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    const DiagnosticId id = DiagnosticId::create(QStringLiteral("extension"), QStringLiteral("Missing")).value();
    const Diagnostic reason =
        Diagnostic::create(id, DiagnosticSeverity::Error, QStringLiteral("Missing value.")).value();
    const Result<int> failure = Result<int>::failure(reason);
    CHECK(!failure.hasValue() && !failure.valueOrNull() && failure.failureReason() &&
          failure.failureReason()->id() == id);
    CHECK(failure.diagnostics().size() == 1 && failure.diagnostics().first().id() == id);
    const Result<TokenId> parsed = TokenId::parse(QStringLiteral("color..primary"));
    CHECK(!parsed.hasValue() && !parsed.valueOrNull() && parsed.failureReason());
    CHECK(parsed.failureReason()->id() == TokenDiagnostics::emptySegment());
    if (argc == 1)
    {
        for (Handler handler : {Handler::Default, Handler::Custom})
        {
            checkTermination(handler, Failure::Example);
            checkTermination(handler, Failure::Parse);
        }
        return 0;
    }
    prepareChild();
    if (app.arguments().at(1) == QStringLiteral("custom"))
    {
        qInstallMessageHandler(recordFatal);
    }
    try
    {
        if (app.arguments().contains(QStringLiteral("parse")))
        {
            std::fputs("EmptySegment confirmed\n", stderr);
            std::fflush(stderr);
            static_cast<void>(parsed.value());
        }
        else
        {
            static_cast<void>(failure.value());
        }
        std::fputs("continued\n", stderr);
    }
    catch (...)
    {
        std::fputs("caught\n", stderr);
    }
    return 1;
}
