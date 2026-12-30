#include "ButtonPreview.h"
#include "FillPreview.h"
#include "FillStyle.h"
#include "MenuPreview.h"
#include "PreviewAppearance.h"
#include "PreviewSequence.h"
#include "ThemeChanges.h"

#include <x76c/style/ThemeContext.h>
#include <x76c/style/ThemeState.h>

#include <QApplication>
#include <QString>
#include <QSysInfo>
#include <QUuid>
#include <QtGlobal>

namespace
{
using namespace x76c::style::examples;

void independentFill()
{
    const QUuid source = QUuid::createUuid();
    const x76c::style::ThemeState blue = fillColors(QStringLiteral("#0000ff"));
    x76c::style::ThemeContext context(blue);
    ThemeChanges changes(context);
    {
        FillStyle fill(context, source);
        ButtonPreview button(fill);
        checkPreviewState(context, changes, blue, 0);
        previewFill(context, source, fill, button);
    }
    checkPreviewState(context, changes, fillColors(QStringLiteral("#00ff00")), 1);
}

void preview()
{
    PreviewAppearance host;
    previewProxy(host.establish());
    host.verify("independent-outline");
    independentFill();
    host.verify("independent-fill");
    sharedPreview(host);
    host.verify("dispose");
}
} // namespace

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    qInfo("PATH-C Qt build=%s runtime=%s platform=%s arch=%s",
          QT_VERSION_STR,
          qVersion(),
          qPrintable(QApplication::platformName()),
          qPrintable(QSysInfo::buildCpuArchitecture()));
    preview();
    // 三个对照各自使用新上下文，宿主主动改色不参与主序列的隔离判断。
    highlightOnly();
    textOnly();
    lowerWidthRemains();
    qInfo("PATH-C complete");
    return 0;
}
