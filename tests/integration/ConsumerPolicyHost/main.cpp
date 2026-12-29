#include <x76c/style/Dimension.h>
#include <x76c/style/Duration.h>
#include <x76c/style/Result.h>
#include <x76c/style/ThemeChangeSet.h>
#include <x76c/style/ThemeContext.h>
#include <x76c/style/ThemeDefinition.h>
#include <x76c/style/ThemePreparation.h>
#include <x76c/style/ThemeSnapshot.h>
#include <x76c/style/ThemeState.h>
#include <x76c/style/TokenId.h>
#include <x76c/style/TypeRegistry.h>

#include <QImage>
#include <QObject>
#include <QString>
#include <QtGlobal>

#include <cstdio>
#include <optional>

#define CHECK(condition)                                                                                               \
    do                                                                                                                 \
    {                                                                                                                  \
        if (!(condition))                                                                                              \
        {                                                                                                              \
            qFatal("%s:%d: %s", __FILE__, __LINE__, #condition);                                                       \
        }                                                                                                              \
    } while (false)

namespace
{
using namespace x76c::style;
const TokenId RADIUS = X76C_TOKEN_ID("button.radius");
const TokenId ANIMATION = X76C_TOKEN_ID("animation.duration");

TypeId builtIn(const QString &name)
{
    const Result<TypeId> type = TypeId::create(QStringLiteral("x76c.style"), name);
    return type.value();
}

struct Consumer
{
    double logicalRadius(const ThemeSnapshot &snapshot) const
    {
        return snapshot.designValue(RADIUS).value().asDimension().value().pixels();
    }

    double physicalRadius(const ThemeSnapshot &snapshot) const
    {
        return logicalRadius(snapshot) * m_device.devicePixelRatio();
    }

    double milliseconds(const ThemeSnapshot &snapshot) const
    {
        return snapshot.designValue(ANIMATION).value().asDuration().value().milliseconds();
    }

    std::optional<double> playback(const ThemeSnapshot &snapshot) const
    {
        if (m_reduceMotion)
        {
            return std::nullopt;
        }
        return milliseconds(snapshot) / m_speed;
    }

    QImage m_device{24, 24, QImage::Format_ARGB32};
    bool m_reduceMotion = false;
    double m_speed = 1;
};
} // namespace

int main()
{
    const ThemePreparationResult prepared = ThemePreparation::prepareDeclarations(
        {{RADIUS, TokenDefinition::literal(6, builtIn(QStringLiteral("Dimension")))},
         {ANIMATION, TokenDefinition::literal(200, builtIn(QStringLiteral("Duration")))}});
    const ThemeSnapshot shared = prepared.snapshot().value();
    int changes = 0;
    ThemeContext context(ThemeState(shared, EffectiveAppearance::Light));
    QObject::connect(&context, &ThemeContext::sig_stateChanged, &context, [&changes]() { ++changes; });
    Consumer first;
    Consumer second;
    first.m_device.setDevicePixelRatio(1);
    second.m_device.setDevicePixelRatio(2);
    CHECK(first.logicalRadius(shared) == 6 && second.logicalRadius(shared) == 6);
    CHECK(first.physicalRadius(shared) == 6 && second.physicalRadius(shared) == 12);

    const auto unchanged = [&changes, &context, &shared]()
    {
        const ThemeState current = context.state();
        return changes == 0 && context.revision() == 0 && current.appearance() == EffectiveAppearance::Light &&
               ThemeChangeSet::compare(shared, current.snapshot()).isEmpty();
    };
    first.m_device.setDevicePixelRatio(2);
    CHECK(first.physicalRadius(shared) == 12);
    CHECK(first.logicalRadius(context.state().snapshot()) == 6);
    CHECK(unchanged());

    first.m_reduceMotion = true;
    CHECK(!first.playback(shared));
    CHECK(first.milliseconds(shared) == 200 && second.playback(shared) == 200);
    CHECK(unchanged());

    first.m_reduceMotion = false;
    first.m_speed = 2;
    CHECK(first.playback(shared) == 100);
    CHECK(first.milliseconds(shared) == 200 && second.playback(shared) == 200);
    CHECK(unchanged());
    std::printf("PASS Qt=%s compile=%s DIM-09/10 6=>6 px 6=>12 DUR-10/11 skip/100 vs 200 revision=0 signals=0\n",
                qVersion(),
                QT_VERSION_STR);
    return 0;
}
