#include <x76c/style/PaletteMapping.h>
#include <x76c/style/ThemeSnapshot.h>

#include <QColor>
#include <QVector>

#include <optional>
#include <utility>

namespace x76c::style
{
DiagnosticId PaletteDiagnostics::missingValue()
{
    return DiagnosticId::create(QStringLiteral("x76c.style.palette"), QStringLiteral("MissingValue")).value();
}

DiagnosticId PaletteDiagnostics::typeMismatch()
{
    return DiagnosticId::create(QStringLiteral("x76c.style.palette"), QStringLiteral("TypeMismatch")).value();
}

DiagnosticId PaletteDiagnostics::invalidTarget()
{
    return DiagnosticId::create(QStringLiteral("x76c.style.palette"), QStringLiteral("InvalidTarget")).value();
}

namespace
{
Result<QPalette> reject(const PaletteMappingEntry &mapping,
                        const DiagnosticId &id,
                        const QString &message,
                        QVector<DiagnosticArgumentEntry> entries = {})
{
    entries.append({QStringLiteral("tokenId"), mapping.m_source.toString()});
    entries.append({QStringLiteral("group"), static_cast<qint64>(mapping.m_group)});
    entries.append({QStringLiteral("role"), static_cast<qint64>(mapping.m_role)});
    const DiagnosticArgumentsCreationResult arguments = DiagnosticArguments::create(entries);
    return Result<QPalette>::failure(
        Diagnostic::create(id, DiagnosticSeverity::Error, message, *arguments.valueOrNull()).value());
}
} // namespace

Result<QPalette> generatePalette(const ThemeSnapshot &snapshot,
                                 const PaletteMappingEntry &mapping,
                                 const QPalette &input)
{
    if (mapping.m_group < QPalette::Active || mapping.m_group >= QPalette::NColorGroups ||
        mapping.m_role < QPalette::WindowText || mapping.m_role >= QPalette::NColorRoles ||
        mapping.m_role == QPalette::NoRole)
    {
        return reject(mapping,
                      PaletteDiagnostics::invalidTarget(),
                      QStringLiteral("A concrete palette group and role are required."));
    }

    const std::optional<DesignValue> value = snapshot.designValue(mapping.m_source);
    if (!value && !snapshot.contains(mapping.m_source))
    {
        return reject(
            mapping, PaletteDiagnostics::missingValue(), QStringLiteral("No value available for the palette source."));
    }
    const std::optional<Color> color = value ? value->asColor() : std::nullopt;
    if (!color)
    {
        QVector<DiagnosticArgumentEntry> entries{{QStringLiteral("expectedNamespace"), QStringLiteral("x76c.style")},
                                                 {QStringLiteral("expectedLocalName"), QStringLiteral("Color")}};
        if (value)
        {
            const TypeId actual = value->type().id();
            entries.append({QStringLiteral("actualNamespace"), actual.nameSpace()});
            entries.append({QStringLiteral("actualLocalName"), actual.localName()});
        }
        return reject(mapping,
                      PaletteDiagnostics::typeMismatch(),
                      QStringLiteral("Palette source requires a Color value."),
                      std::move(entries));
    }
    QPalette candidate = input;
    candidate.setColor(mapping.m_group,
                       mapping.m_role,
                       QColor::fromRgba64(color->red(), color->green(), color->blue(), color->alpha()));
    return Result<QPalette>::success(candidate);
}
} // namespace x76c::style
