#include "net/OnlineApi.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QUrl>
#include <QUrlQuery>

namespace nonetgrid {

OnlineApi::OnlineApi(QObject *parent)
    : QObject(parent)
{
    m_net = new QNetworkAccessManager(this);
}

void OnlineApi::setBaseUrl(const QString &baseUrl)
{
    m_base = baseUrl.trimmed();
    while (m_base.endsWith(QLatin1Char('/')))
        m_base.chop(1);
}

void OnlineApi::fetchLeaderboard(const QString &difficulty)
{
    if (m_base.isEmpty()) {
        emit failed(QStringLiteral("未配置榜单地址"));
        return;
    }

    QUrl url(m_base + QStringLiteral("/leaderboard"));
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("difficulty"), difficulty);
    query.addQueryItem(QStringLiteral("limit"), QStringLiteral("20"));
    url.setQuery(query);

    QNetworkRequest request(url);
    request.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("NonetGrid/2.1"));

    QNetworkReply *reply = m_net->get(request);
    connect(reply, &QNetworkReply::finished, this, [this, reply, difficulty] {
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError) {
            emit failed(QStringLiteral("战绩榜加载失败：%1").arg(reply->errorString()));
            return;
        }

        const QJsonDocument document = QJsonDocument::fromJson(reply->readAll());
        if (!document.isObject()) {
            emit failed(QStringLiteral("战绩榜数据异常"));
            return;
        }

        const QJsonArray rows = document.object().value(QStringLiteral("rows")).toArray();
        QVector<Row> result;
        result.reserve(rows.size());
        for (const QJsonValue &value : rows) {
            const QJsonObject object = value.toObject();
            Row row;
            row.rank = object.value(QStringLiteral("rank")).toInt();
            row.playerId = static_cast<qint64>(object.value(QStringLiteral("playerId")).toDouble());
            row.name = object.value(QStringLiteral("name")).toString();
            row.bestMs = static_cast<qint64>(object.value(QStringLiteral("bestMs")).toDouble());
            row.games = object.value(QStringLiteral("games")).toInt();
            row.wins = object.value(QStringLiteral("wins")).toInt();
            result.append(row);
        }
        emit leaderboardReady(difficulty, result);
    });
}

QString OnlineApi::apiBaseFromServerUrl(const QString &serverUrl)
{
    QUrl url(serverUrl.trimmed());
    if (!url.isValid() || url.host().isEmpty())
        return QString();

    const QString scheme = (url.scheme() == QLatin1String("wss")) ? QStringLiteral("https")
                                                                  : QStringLiteral("http");
    QString path = url.path();
    while (path.endsWith(QLatin1Char('/')))
        path.chop(1);
    if (path.endsWith(QLatin1String("/ws")))
        path.chop(3);

    int port = url.port();
    if (url.scheme() == QLatin1String("wss") && port == 443)
        port = -1;
    if (url.scheme() == QLatin1String("ws") && port == 80)
        port = -1;
    // Tailscale / local development: the socket listens on 11460, the API on 11470.
    if (url.scheme() == QLatin1String("ws") && port == 11460)
        port = 11470;

    QString base = scheme + QStringLiteral("://") + url.host();
    if (port > 0)
        base += QLatin1Char(':') + QString::number(port);
    base += path + QStringLiteral("/api/v1");
    return base;
}

}  // namespace nonetgrid
