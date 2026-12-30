#include "ButtonPreview.h"
#include "FillPreview.h"
#include "FillStyle.h"
#include "MenuPreview.h"
#include "PreviewAppearance.h"
#include "PreviewSequence.h"

#include <x76c/style/ThemeContext.h>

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
    x76c::style::ThemeContext context(fillColors(QStringLiteral("#0000ff")));
    FillStyle fill(context, source);
    ButtonPreview button(fill);
    previewFill(context, source, fill, button);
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
