#include <x76c/style/PaletteMapping.h>
#include <x76c/style/ThemeSnapshot.h>

#include <QBrush>
#include <QColor>
#include <QPalette>
#include <QVector>
#include <QtGlobal>

#include <algorithm>
#include <optional>
#include <tuple>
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

// 先按具体目标和完整标识归并，冲突定位不依赖声明顺序或快照中的值。
std::optional<Diagnostic> normalizeMapping(std::vector<PaletteMappingEntry> &sources)
{
    std::sort(sources.begin(),
              sources.end(),
              [](const PaletteMappingEntry &left, const PaletteMappingEntry &right)
              {
                  return std::tie(left.m_group, left.m_role, left.m_source) <
                         std::tie(right.m_group, right.m_role, right.m_source);
              });
    const auto end = std::unique(
        sources.begin(),
        sources.end(),
        [](const PaletteMappingEntry &left, const PaletteMappingEntry &right)
        { return left.m_group == right.m_group && left.m_role == right.m_role && left.m_source == right.m_source; });
    sources.erase(end, sources.end());

    const PaletteMappingEntry *previous = nullptr;
    for (const PaletteMappingEntry &entry : sources)
    {
        if (entry.m_group < QPalette::Active || entry.m_group >= QPalette::NColorGroups ||
            entry.m_role < QPalette::WindowText || entry.m_role >= QPalette::NColorRoles ||
            entry.m_role == QPalette::NoRole)
        {
            return reject(entry,
                          PaletteDiagnostics::invalidTarget(),
                          QStringLiteral("A concrete palette group and role are required."));
        }

        if (previous && previous->m_group == entry.m_group && previous->m_role == entry.m_role)
        {
            return reject(*previous,
                          PaletteDiagnostics::sourceConflict(),
                          QStringLiteral("Conflicting sources for one palette target."),
                          {{QStringLiteral("otherTokenId"), entry.m_source.toString()}});
        }
        previous = &entry;
    }
    return std::nullopt;
}

std::optional<Diagnostic> mapEntry(const ThemeSnapshot &snapshot,
                                   const PaletteMappingEntry &mapping,
                                   QPalette &candidate)
{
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
    const QColor replacement = QColor::fromRgba64(color->red(), color->green(), color->blue(), color->alpha());
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
    // Qt 5 设置文字颜色时可能连带修改占位文字。恢复原画刷，不改变其显式设置状态。
    if (mapping.m_role == QPalette::Text || mapping.m_role == QPalette::WindowText ||
        mapping.m_role == QPalette::ButtonText)
    {
        const QBrush placeholder = candidate.brush(mapping.m_group, QPalette::PlaceholderText);
        // 由 Qt 给出占位文字新增的标记，不假定 resolve 掩码的位布局。
        const uint original = candidate.resolve();
        candidate.setBrush(mapping.m_group, QPalette::PlaceholderText, placeholder);
        const uint temporary = candidate.resolve() & ~original;
        candidate.setColor(mapping.m_group, mapping.m_role, replacement);
        candidate.setBrush(mapping.m_group, QPalette::PlaceholderText, placeholder);
        candidate.resolve(candidate.resolve() & ~temporary);
        return std::nullopt;
    }
#endif
    candidate.setColor(mapping.m_group, mapping.m_role, replacement);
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
    std::vector<PaletteMappingEntry> sources = mapping;
    if (const std::optional<Diagnostic> failure = normalizeMapping(sources))
    {
        return Result<QPalette>::failure(*failure);
    }

    QPalette candidate = input;
    for (const PaletteMappingEntry &source : sources)
    {
        if (const std::optional<Diagnostic> failure = mapEntry(snapshot, source, candidate))
        {
            return Result<QPalette>::failure(*failure);
        }
    }
    return Result<QPalette>::success(candidate);
}
} // namespace x76c::style
