#include "net/ProfileStore.h"

#include <QRandomGenerator>
#include <QSettings>
#include <QStringList>

namespace nonetgrid {
namespace {

QSettings &settings()
{
    static QSettings store(QStringLiteral("NonetGrid"), QStringLiteral("Online"));
    return store;
}

QString hostOf(const QString &address)
{
    QString work = address.trimmed();
    const int scheme = work.indexOf(QStringLiteral("://"));
    if (scheme >= 0)
        work = work.mid(scheme + 3);
    const int slash = work.indexOf(QLatin1Char('/'));
    if (slash >= 0)
        work = work.left(slash);
    const int colon = work.lastIndexOf(QLatin1Char(':'));
    if (colon > 0)
        work = work.left(colon);
    return work;
}

}  // namespace

ProfileStore::ProfileStore() = default;

QString ProfileStore::key(const char *name)
{
    return QLatin1String(name);
}

QString ProfileStore::serverUrl() const
{
    return defaultServerUrl();
}

QString ProfileStore::apiBase() const
{
    const QString override = settings().value(key("apiBase")).toString().trimmed();
    if (!override.isEmpty())
        return override;
    const QString host = hostOf(serverUrl());
    if (host.isEmpty())
        return defaultApiBase();
    return QStringLiteral("http://%1:11470/api/v1").arg(host);
}

void ProfileStore::setApiBase(const QString &baseUrl)
{
    settings().setValue(key("apiBase"), baseUrl.trimmed());
}

QString ProfileStore::nickname() const
{
    return settings().value(key("nickname")).toString().trimmed();
}

void ProfileStore::setNickname(const QString &name)
{
    settings().setValue(key("nickname"), name.trimmed());
}

QString ProfileStore::ensureNickname()
{
    QString name = nickname();
    if (name.isEmpty()) {
        name = suggestNickname();
        setNickname(name);
    }
    return name;
}

QString ProfileStore::token() const
{
    return settings().value(key("token")).toString().trimmed();
}

void ProfileStore::setToken(const QString &token)
{
    settings().setValue(key("token"), token.trimmed());
}

QString ProfileStore::defaultServerUrl()
{
    return QStringLiteral("boardbuddy.cn:11451");
}

QString ProfileStore::defaultApiBase()
{
    return QStringLiteral("https://boardbuddy.cn/nonetgrid/api/v1");
}

QString ProfileStore::suggestNickname()
{
    const quint32 value = QRandomGenerator::global()->generate() & 0xFFFFu;
    return QStringLiteral("玩家%1").arg(value, 4, 16, QLatin1Char('0')).toUpper();
}

}  // namespace nonetgrid
