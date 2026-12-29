#include <x76c/style/PaletteMapping.h>
#include <x76c/style/ThemePreparation.h>

#include <QColor>
#include <QPalette>
#include <QString>
#include <QtGlobal>

#include <vector>

namespace
{
using namespace x76c::style;

template <typename T> T argument(const Diagnostic &report, const QString &name)
{
    const DiagnosticArgumentValue *value = report.arguments().find(name);
    if (!value || !value->getIf<T>())
    {
        qFatal("Missing or mistyped diagnostic argument: %s", qPrintable(name));
    }
    return *value->getIf<T>();
}
} // namespace

int main()
{
    using namespace x76c::style;
    const Result<TypeId> color = TypeId::create(QStringLiteral("x76c.style"), QStringLiteral("Color"));
    if (!color.hasValue())
    {
        qFatal("Invalid color type identifier");
    }
    const TokenId accent = X76C_TOKEN_ID("accent");
    const ThemePreparationResult prepared = ThemePreparation::prepareDeclarations(
        {{accent, TokenDefinition::literal(QStringLiteral("#800080"), color.value())}});
    if (!prepared.succeeded() || !prepared.snapshot())
    {
        qFatal("Color preparation failed");
    }
    const ThemeSnapshot snapshot = prepared.snapshot().value();
    QPalette input;
    input.setColor(QPalette::Active, QPalette::Highlight, Qt::blue);
    input.setColor(QPalette::Inactive, QPalette::Highlight, Qt::gray);
    input.setColor(QPalette::Active, QPalette::HighlightedText, Qt::yellow);
    const QPalette original = input;
    QPalette expected = original;
    expected.setColor(QPalette::Active, QPalette::Highlight, QColor(128, 0, 128));

    const PaletteMappingEntry active(accent, QPalette::Active, QPalette::Highlight);
    const Result<QPalette> preview = generatePalette(snapshot, active, input);
    if (!preview.hasValue() || preview.value() != expected || input != original)
    {
        qFatal("Expected only the active highlight to change in the candidate");
    }

    const std::vector<PaletteMappingEntry> selection{
        active, {X76C_TOKEN_ID("selection.inactive"), QPalette::Inactive, QPalette::Highlight}};
    const Result<QPalette> rejected = generatePalette(snapshot, selection, input);
    const Diagnostic *reason = rejected.failureReason();
    if (rejected.hasValue() || input != original || !reason || reason->id() != PaletteDiagnostics::missingValue())
    {
        qFatal("Expected a missing value without a partial candidate or input changes");
    }
    if (argument<QString>(*reason, QStringLiteral("tokenId")) != QStringLiteral("selection.inactive") ||
        argument<qint64>(*reason, QStringLiteral("group")) != QPalette::Inactive ||
        argument<qint64>(*reason, QStringLiteral("role")) != QPalette::Highlight)
    {
        qFatal("Missing value diagnostic did not identify the inactive highlight mapping");
    }
    return 0;
}
