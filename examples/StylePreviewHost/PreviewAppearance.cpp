#include "PreviewAppearance.h"

#include <QBrush>
#include <QColor>
#include <QImage>
#include <QString>

namespace x76c::style::examples
{
// 只在这个翻译单元内允许宿主设置全局外观，避免掩盖联合预览实际调用的内联入口。
void setHostControlPalette(const QPalette &palette)
{
    QApplication::setPalette(palette);
}

QPointer<QStyle> installHostAlternative()
{
    const QPointer<QStyle> selected = new QCommonStyle;
    QApplication::setStyle(selected);
    return selected;
}

QPointer<MenuBase> PreviewAppearance::establish(MenuBase::Settings settings)
{
    setAttribute(Qt::WA_ShowWithoutActivating);
    show();
    m_styleChanges = 0;
    m_style = new MenuBase(settings);
    QApplication::setStyle(m_style);
    CHECK(m_styleChanges > 0 && QApplication::style() == m_style);

    QFont font = QApplication::font();
    font.setPixelSize(19);
    QApplication::setFont(font);
    prepareButtonPalette();
    QImage texture(2, 2, QImage::Format_RGB32);
    texture.fill(Qt::magenta);
    texture.setPixelColor(0, 0, Qt::cyan);
    QPalette palette = QApplication::palette();
    palette.setBrush(QPalette::Disabled, QPalette::Button, QBrush(texture));
    palette.setColor(QPalette::Inactive, QPalette::Highlight, Qt::darkYellow);
    QApplication::setPalette(palette);
    flushChanges();
    m_font = QApplication::font();
    m_palette = QApplication::palette();
    CHECK(m_font.pixelSize() == 19 && m_palette == palette);
    qInfo("host setup: style=%d", m_styleChanges);
    m_styleChanges = m_fontChanges = m_paletteChanges = 0;
    m_style->m_paletteCalls = 0;
    m_refreshes = 0;
    verify("baseline");
    return m_style;
}

void PreviewAppearance::exerciseControls()
{
    checkControls();
    m_styleChanges = m_fontChanges = m_paletteChanges = 0;
    m_style->m_paletteCalls = 0;
    m_refreshes = 0;
    verify("control-restore");
    for (QEvent::Type type : {QEvent::StyleChange, QEvent::ApplicationFontChange, QEvent::ApplicationPaletteChange})
    {
        QEvent refresh(type);
        QCoreApplication::sendEvent(this, &refresh);
    }
    verify("refresh-only");
    CHECK(m_refreshes >= 3);
    m_refreshes = 0;
}

void PreviewAppearance::exerciseStyleControl()
{
    CHECK(m_style && m_styleChanges == 0);
    const QString name = QStringLiteral("BusinessStyle");
    m_style->setObjectName(name);
    const QPointer<QStyle> temporary = installHostAlternative();
    flushChanges();
    CHECK(!m_style && temporary && temporary == QApplication::style() && m_styleChanges >= 1);
    const QPointer<MenuBase> replacement = new MenuBase(MenuBase::Density::Standard);
    replacement->setObjectName(name);
    QApplication::setStyle(replacement);
    CHECK(replacement && !temporary && QApplication::style() == replacement);
    flushChanges();
    CHECK(QApplication::style()->objectName() == name);
    CHECK(!m_style && m_styleChanges >= 2);
}

void PreviewAppearance::checkControls()
{
    m_fontChanges = m_paletteChanges = 0;
    m_style->m_paletteCalls = 0;
    QFont other = m_font;
    other.setPixelSize(24);
    QPalette altered = m_palette;
    altered.setColor(QPalette::Active, QPalette::Highlight, Qt::red);
    QApplication::setFont(other);
    QApplication::setPalette(altered);
    flushChanges();
    CHECK(QApplication::font() != m_font && QApplication::palette() != m_palette);
    QApplication::setFont(m_font);
    QApplication::setPalette(m_palette);
    flushChanges();
    qInfo("isolation control: style=%d font=%d palette=%d polish=%d",
          m_styleChanges,
          m_fontChanges,
          m_paletteChanges,
          m_style->m_paletteCalls);
    CHECK(m_fontChanges >= 2 && m_paletteChanges >= 2 && m_style->m_paletteCalls >= 2);
}
} // namespace x76c::style::examples
