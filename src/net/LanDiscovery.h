#pragma once

#include "core/model/Puzzle.h"
#include "net/LanProtocol.h"

#include <QHostAddress>
#include <QList>
#include <QObject>
#include <QString>

class QUdpSocket;
class QTimer;

namespace nonetgrid {
namespace lan {

/// UDP beacon + listener that makes rooms discoverable without typing an IP.
/// The host broadcasts one small JSON datagram per second; clients on the same
/// LAN collect them into a room list and age stale entries out.
class LanDiscovery : public QObject
{
    Q_OBJECT

public:
    struct Room
    {
        QString roomId;
        QString hostName;
        Difficulty difficulty = Difficulty::Easy;
        QHostAddress address;
        quint16 port = kDefaultTcpPort;
        qint64 lastSeenMs = 0;
    };

    explicit LanDiscovery(QObject *parent = nullptr);
    ~LanDiscovery() override;

    bool startBroadcasting(const QString &roomId, const QString &hostName,
                           Difficulty difficulty, quint16 tcpPort, QString *error = nullptr);
    void stopBroadcasting();

    bool startListening(QString *error = nullptr);
    void stopListening();
    bool isListening() const;

    /// Fresh rooms only (stale beacons are dropped).
    QList<Room> rooms() const;

    static int staleTimeoutMs();

signals:
    void roomsChanged();

private:
    void sendBeacon();
    void readPendingDatagrams();
    void sweepRooms();

    QUdpSocket *m_beacon = nullptr;
    QUdpSocket *m_listener = nullptr;
    QTimer *m_beaconTimer = nullptr;
    QTimer *m_sweepTimer = nullptr;

    QString m_roomId;
    QString m_hostName;
    Difficulty m_difficulty = Difficulty::Easy;
    quint16 m_tcpPort = kDefaultTcpPort;

    QList<Room> m_rooms;
};

}  // namespace lan
}  // namespace nonetgrid
