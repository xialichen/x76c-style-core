#include <x76c/style/TokenId.h>

#include <QCoreApplication>
#include <QEvent>
#include <QMetaType>

#include <cstdio>
#include <optional>
#include <type_traits>

using x76c::style::TokenId;

// Qt 5 的元类型要求默认构造；空事件不需要伪造一个有效标识。
struct TokenEvent
{
    std::optional<TokenId> id;
};
Q_DECLARE_METATYPE(TokenEvent)

class Sender final : public QObject
{
    Q_OBJECT

Q_SIGNALS:
    void sig_posted(const TokenEvent &event);
};

namespace
{
static_assert(!std::is_default_constructible_v<TokenId>);
static_assert(!QMetaTypeId2<TokenId>::Defined);

bool isUnregistered()
{
    return QMetaType::type("x76c::style::TokenId") == QMetaType::UnknownType &&
           QMetaType::type("TokenId") == QMetaType::UnknownType;
}
} // namespace

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    qRegisterMetaType<TokenEvent>();
    Sender sender;
    int deliveries = 0;
    QString name;
    QObject receiver;
    const auto connection = QObject::connect(
        &sender,
        &Sender::sig_posted,
        &receiver,
        [&deliveries, &name](const TokenEvent &event)
        {
            ++deliveries;
            if (event.id)
            {
                name = event.id->toString();
            }
        },
        Qt::QueuedConnection);
    if (!connection || !isUnregistered())
    {
        std::fputs("Unexpected connection or TokenId registration before delivery\n", stderr);
        return 1;
    }
    {
        const TokenId id = X76C_TOKEN_ID("color.primary");
        const TokenEvent event{id};
        Q_EMIT sender.sig_posted(event);
    }
    if (deliveries != 0)
    {
        std::fputs("Token event was delivered synchronously\n", stderr);
        return 1;
    }

    QCoreApplication::sendPostedEvents(&receiver, QEvent::MetaCall);
    if (deliveries != 1 || name != QStringLiteral("color.primary") || !isUnregistered())
    {
        std::fputs("Expected one intact queued identifier without TokenId registration\n", stderr);
        return 1;
    }
    return 0;
}

#include "TokenIdQueueTest.moc"
