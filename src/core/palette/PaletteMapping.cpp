#include <x76c/style/PaletteMapping.h>
#include <x76c/style/ThemeSnapshot.h>

#include <QColor>
#include <QVector>

#include <map>
#include <optional>
#include <utility>

namespace x76c::style
{
namespace
{
DiagnosticId paletteDiagnosticId(const QString &code)
{
    return DiagnosticId::create(QStringLiteral("x76c.style.palette"), code).value();
}
} // namespace

DiagnosticId PaletteDiagnostics::missingValue()
{
    return paletteDiagnosticId(QStringLiteral("MissingValue"));
}

DiagnosticId PaletteDiagnostics::typeMismatch()
{
    return paletteDiagnosticId(QStringLiteral("TypeMismatch"));
}

DiagnosticId PaletteDiagnostics::invalidTarget()
{
    return paletteDiagnosticId(QStringLiteral("InvalidTarget"));
}

DiagnosticId PaletteDiagnostics::sourceConflict()
{
    return paletteDiagnosticId(QStringLiteral("SourceConflict"));
}

namespace
{
Diagnostic reject(const PaletteMappingEntry &mapping,
                  const DiagnosticId &id,
                  const QString &message,
                  QVector<DiagnosticArgumentEntry> entries = {})
{
    entries.append({QStringLiteral("tokenId"), mapping.m_source.toString()});
    entries.append({QStringLiteral("group"), static_cast<qint64>(mapping.m_group)});
    entries.append({QStringLiteral("role"), static_cast<qint64>(mapping.m_role)});
    const DiagnosticArgumentsCreationResult arguments = DiagnosticArguments::create(entries);
    return Diagnostic::create(id, DiagnosticSeverity::Error, message, *arguments.valueOrNull()).value();
}

std::optional<Diagnostic> mapEntry(const ThemeSnapshot &snapshot,
                                   const PaletteMappingEntry &mapping,
                                   QPalette &candidate)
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
    candidate.setColor(mapping.m_group,
                       mapping.m_role,
                       QColor::fromRgba64(color->red(), color->green(), color->blue(), color->alpha()));
    return std::nullopt;
}
} // namespace

Result<QPalette> generatePalette(const ThemeSnapshot &snapshot,
                                 const PaletteMappingEntry &mapping,
                                 const QPalette &input)
{
    return generatePalette(snapshot, std::vector<PaletteMappingEntry>{mapping}, input);
}

Result<QPalette> generatePalette(const ThemeSnapshot &snapshot,
                                 const std::vector<PaletteMappingEntry> &mapping,
                                 const QPalette &input)
{
    using Target = std::pair<QPalette::ColorGroup, QPalette::ColorRole>;
    std::map<Target, const PaletteMappingEntry *> sources;
    QPalette candidate = input;
    for (const PaletteMappingEntry &entry : mapping)
    {
        const auto inserted = sources.emplace(Target{entry.m_group, entry.m_role}, &entry);
        if (!inserted.second)
        {
            const PaletteMappingEntry &previous = *inserted.first->second;
            if (previous.m_source == entry.m_source)
            {
                continue;
            }
            const bool previousFirst = previous.m_source < entry.m_source;
            const TokenId &other = previousFirst ? entry.m_source : previous.m_source;
            return Result<QPalette>::failure(reject(previousFirst ? previous : entry,
                                                    PaletteDiagnostics::sourceConflict(),
                                                    QStringLiteral("Conflicting sources for one palette target."),
                                                    {{QStringLiteral("otherTokenId"), other.toString()}}));
        }
        if (const std::optional<Diagnostic> failure = mapEntry(snapshot, entry, candidate))
        {
            return Result<QPalette>::failure(*failure);
        }
    }
    return Result<QPalette>::success(candidate);
}
} // namespace x76c::style
