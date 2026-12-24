#pragma once

#include <QObject>
#include <QString>
#include <QVector>

class QNetworkAccessManager;

namespace nonetgrid {

/// Read-only HTTP client for the leaderboard. The game socket carries play
/// traffic; this only serves the leaderboard page.
class OnlineApi : public QObject
{
    Q_OBJECT

public:
    /// One leaderboard entry: the only thing this board ranks is the player's
    /// historical fastest run for the selected difficulty.
    struct Row
    {
        int rank = 0;
        qint64 playerId = 0;
        QString name;
        qint64 bestMs = 0;
    };

    explicit OnlineApi(QObject *parent = nullptr);

    void setBaseUrl(const QString &baseUrl);
    QString baseUrl() const { return m_base; }

    void fetchLeaderboard(const QString &difficulty);

    /// wss://host/nonetgrid/ws -> https://host/nonetgrid/api/v1
    static QString apiBaseFromServerUrl(const QString &serverUrl);

signals:
    void leaderboardReady(const QString &difficulty, const QVector<OnlineApi::Row> &rows);
    void failed(const QString &message);

private:
    QNetworkAccessManager *m_net = nullptr;
    QString m_base;
};

}  // namespace nonetgrid
