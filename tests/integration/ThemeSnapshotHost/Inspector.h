#ifndef THEME_SNAPSHOT_HOST_INSPECTOR_H
#define THEME_SNAPSHOT_HOST_INSPECTOR_H

#include <QString>
#include <map>
#include <optional>
#include <x76c/style/ThemeChangeSet.h>
#include <x76c/style/ThemeSnapshot.h>
#include <x76c/style/TokenId.h>

namespace inspector
{
/** 每个可用标识对应两端的显示值，缺值用短横线表示。 */
struct Row
{
    QString m_before;
    QString m_after;
    std::optional<x76c::style::ThemeSnapshot::ActualType> m_beforeType;
    std::optional<x76c::style::ThemeSnapshot::ActualType> m_afterType;
};

/** 独立持有对照表与变化类别，不借用输入快照。 */
struct Report
{
    std::map<x76c::style::TokenId, Row> m_rows;
    x76c::style::ThemeChangeSet m_changes;
};

/** 仅从两份就绪快照发现可用项并生成前后对照。 */
Report inspect(const x76c::style::ThemeSnapshot &before, const x76c::style::ThemeSnapshot &after);

/** 仅凭一份只含时长的快照验证误读后的恢复和缺值查询的静默性。 */
bool verifyLookups(const x76c::style::ThemeSnapshot &snapshot);
} // namespace inspector
#endif
