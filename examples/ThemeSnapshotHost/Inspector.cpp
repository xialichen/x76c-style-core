#include "Inspector.h"
#include <x76c/style/TypeRegistry.h>

#include <QtCore/qscopeguard.h>
#include <QtGlobal>
#include <atomic>
#include <cstdio>
#include <limits>
#include <optional>
#include <typeindex>
#include <variant>
#include <vector>

namespace inspector
{
using namespace x76c::style;

namespace
{
QString display(const ThemeSnapshot &snapshot, const TokenId &id, const std::optional<ThemeSnapshot::ActualType> &type)
{
    if (!type)
    {
        return QStringLiteral("-");
    }
    if (const std::type_index *native = std::get_if<std::type_index>(&*type))
    {
        if (*native == std::type_index(typeid(int)))
        {
            return QString::number(snapshot.nativeValue<int>(id).value());
        }
        return QString::fromLatin1(native->name());
    }
    const DesignValue value = snapshot.designValue(id).value();
    if (const std::optional<Color> color = value.asColor())
    {
        // 仅在 RGB 能精确缩回 8 位且完全不透明时采用短写。
        if (color->alpha() != 65535 || color->red() % 257 != 0 || color->green() % 257 != 0 || color->blue() % 257 != 0)
        {
            return QStringLiteral("rgba16(%1,%2,%3,%4)")
                .arg(color->red())
                .arg(color->green())
                .arg(color->blue())
                .arg(color->alpha());
        }
        const QChar zero = QLatin1Char('0');
        return QStringLiteral("#%1%2%3")
            .arg(color->red() / 257, 2, 16, zero)
            .arg(color->green() / 257, 2, 16, zero)
            .arg(color->blue() / 257, 2, 16, zero);
    }
    if (const std::optional<Dimension> dimension = value.asDimension())
    {
        return QString::number(dimension->pixels(), 'g', std::numeric_limits<double>::max_digits10) +
               QStringLiteral(" px");
    }
    if (const std::optional<Duration> duration = value.asDuration())
    {
        return QString::number(duration->milliseconds(), 'g', std::numeric_limits<double>::max_digits10) +
               QStringLiteral(" ms");
    }
    const TypeId &design = std::get<TypeId>(*type);
    return design.nameSpace() + QStringLiteral("::") + design.localName();
}

const char *label(std::optional<ThemeChangeSet::Kind> kind)
{
    if (!kind)
    {
        return "-";
    }
    switch (*kind)
    {
        case ThemeChangeSet::Kind::Added:
            return "Added";
        case ThemeChangeSet::Kind::Removed:
            return "Removed";
        case ThemeChangeSet::Kind::Modified:
            return "Modified";
    }
    return "?";
}
} // namespace

Report inspect(const ThemeSnapshot &before, const ThemeSnapshot &after)
{
    Report report{{}, ThemeChangeSet::compare(before, after)};
    for (const ThemeSnapshot *snapshot : {&before, &after})
    {
        for (const TokenId &id : snapshot->tokenIds())
        {
            report.m_rows.try_emplace(id);
        }
    }
    std::puts("Token | Before | After | Change");
    for (auto &[id, row] : report.m_rows)
    {
        row.m_beforeType = before.actualType(id);
        row.m_afterType = after.actualType(id);
        row.m_before = display(before, id, row.m_beforeType);
        row.m_after = display(after, id, row.m_afterType);
        std::printf("%s | %s | %s | %s\n",
                    id.toByteArray().constData(),
                    row.m_before.toUtf8().constData(),
                    row.m_after.toUtf8().constData(),
                    label(report.m_changes.kind(id)));
    }
    return report;
}

// SNAP-39、SNAP-41：检查方自行选择预期类型和要探测的缺值标识。
bool verifyLookups(const ThemeSnapshot &snapshot)
{
    const std::vector<TokenId> ids = snapshot.tokenIds();
    if (ids.size() != 1)
    {
        return false;
    }
    const TokenId &id = ids.front();
    const TypeRegistry builtins;
    const auto builtin = [&builtins](const QString &name) -> DesignType
    {
        const Result<TypeId> type = TypeId::create(QStringLiteral("x76c.style"), name);
        const Result<DesignType> found = builtins.find(type.value());
        return found.value();
    };
    if (!std::holds_alternative<ThemeSnapshot::TypeMismatch>(
            snapshot.lookupDesign(id, builtin(QStringLiteral("Dimension")))))
    {
        return false;
    }
    const DesignType duration = builtin(QStringLiteral("Duration"));
    const auto readsTwelveMilliseconds = [&snapshot, &id, &duration]()
    {
        const ThemeSnapshot::LookupResult<DesignValue> result = snapshot.lookupDesign(id, duration);
        const DesignValue *value = std::get_if<DesignValue>(&result);
        const std::optional<Duration> time = value ? value->asDuration() : std::nullopt;
        return time && time->milliseconds() == 12;
    };
    if (snapshot.actualType(id) != ThemeSnapshot::ActualType{duration.id()} || !readsTwelveMilliseconds())
    {
        return false;
    }

    const TokenId probe = X76C_TOKEN_ID("optional.color");
    const DesignType color = builtin(QStringLiteral("Color"));
    static std::atomic<int> messages{0};
    messages.store(0);
    {
        const QtMessageHandler previous =
            qInstallMessageHandler([](QtMsgType, const QMessageLogContext &, const QString &) { ++messages; });
        const auto restore = qScopeGuard([previous]() { qInstallMessageHandler(previous); });
        for (int attempt = 0; attempt < 3; ++attempt)
        {
            if (!std::holds_alternative<ThemeSnapshot::Missing>(snapshot.lookupDesign(probe, color)) ||
                snapshot.actualType(probe) || snapshot.designValue(probe) || snapshot.tokenIds() != ids)
            {
                return false;
            }
        }
    }
    return messages.load() == 0 && readsTwelveMilliseconds();
}
} // namespace inspector
