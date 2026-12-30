#ifndef X76C_STYLE_EXAMPLES_BUSINESSSUPPLY_H
#define X76C_STYLE_EXAMPLES_BUSINESSSUPPLY_H

#include "BaseDelivery.h"
#include "MenuBase.h"

#include <QApplication>
#include <QPointer>
#include <QString>
#include <QStyle>
#include <functional>
#include <memory>
#include <utility>

namespace x76c::style::examples
{
using BusinessCreator = std::function<std::unique_ptr<QStyle>()>;

/** @brief 宿主只借用当前业务样式。GUI 线程同步调用明确的创建途径，只接收可独占的新实例。 */
[[nodiscard]] inline BaseDelivery rebuildBusiness(QPointer<MenuBase> current, const BusinessCreator &create)
{
    if (!current || current != QApplication::style() || !create)
    {
        return rejectBase(BaseDiagnostics::identifier(QStringLiteral("CannotRebuildBusiness")),
                          QStringLiteral("No independent creation path for the current business style."));
    }
    std::unique_ptr<QStyle> supplied = create();
    if (!supplied)
    {
        return rejectBase(BaseDiagnostics::identifier(QStringLiteral("BusinessCreationEmpty")),
                          QStringLiteral("The business creator returned no style."));
    }
    // MenuBase 是宿主自己的 final 实现。展示名称或 QObject 名称都不能证明实现身份。
    if (!dynamic_cast<MenuBase *>(supplied.get()))
    {
        return rejectBase(BaseDiagnostics::identifier(QStringLiteral("BusinessImplementationMismatch")),
                          QStringLiteral("The supplied style is not the requested business implementation."));
    }
    if (!current || current != QApplication::style())
    {
        return rejectBase(BaseDiagnostics::identifier(QStringLiteral("BusinessSourceChanged")),
                          QStringLiteral("The current business style changed during creation."));
    }
    return deliverBase(std::move(supplied));
}
} // namespace x76c::style::examples
#endif // X76C_STYLE_EXAMPLES_BUSINESSSUPPLY_H
