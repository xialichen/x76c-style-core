#ifndef X76C_STYLE_EXAMPLES_PREVIEWSEQUENCE_H
#define X76C_STYLE_EXAMPLES_PREVIEWSEQUENCE_H

#include "Adoption.h"
#include "ButtonPreview.h"
#include "FillStyle.h"
#include "OutlineStyle.h"
#include "PreviewAppearance.h"
#include "PreviewTheme.h"

#include <x76c/style/ThemeContext.h>
#include <x76c/style/ThemePreparation.h>
#include <x76c/style/ThemeState.h>
#include <x76c/style/ThemeSubmissionResult.h>

#include <QColor>
#include <QCommonStyle>
#include <QString>
#include <QUuid>
#include <QtGlobal>
#include <memory>
#include <optional>

namespace x76c::style::examples
{
/** @brief 区分初始同步与变更，检查收到和实际采用的来源及版本。 */
void checkAdopted(const Adoption &received, const QUuid &source, quint64 version, quint64 changes);
/** @brief 对照等价按钮的同色填充与宽度 2 的描边。 */
void checkPair(ButtonPreview &filled, ButtonPreview &outlined, const QColor &accent, const QColor &text = Qt::white);
/** @brief 在上层把强调色改成紫色并撤掉宽度覆盖，按下层定义和本次要求重新准备。 */
ThemePreparationResult removeUpperWidth(std::optional<int> lowerWidth = {},
                                        ThemePreparationOptions options = previewOptions());
/** @brief 在同一上下文验证 0、1、2、3 的提交、独立采用与呈现。 */
void sharedPreview(PreviewAppearance &probe);
/** @brief 仅由宿主改变选区色，不提交主题。 */
void highlightOnly();
/** @brief 固定强调色和应用调色板，只提交文字色。 */
void textOnly();
/** @brief 上层移除宽度后，如果下层仍提供宽度，则描边也能采用。 */
void lowerWidthRemains();

/** @brief 每次从独立的蓝色状态提交到绿色，避免对照改变路径 C 的版本序列。 */
struct GreenPair final
{
    GreenPair()
    {
        CHECK(m_outline);
        m_outline->bind(m_context, m_source);
        CHECK(m_context.submit(previewTheme(QStringLiteral("#00ff00"), 2)).confirmedRevision() == 1);
        checkAdopted(m_fill.adoption(), m_source, 1, 1);
        checkAdopted(m_outline->adoption().value(), m_source, 1, 1);
    }

    const QUuid m_source = QUuid::createUuid();
    ThemeContext m_context{previewTheme(QStringLiteral("#0000ff"), 2)};
    FillStyle m_fill{m_context, m_source};
    std::unique_ptr<OutlineStyle> m_outline = OutlineStyle::create(std::make_unique<QCommonStyle>());
};

} // namespace x76c::style::examples
#endif // X76C_STYLE_EXAMPLES_PREVIEWSEQUENCE_H
