#include "net/LanDiscovery.h"

#include <QDateTime>
#include <QTimer>
#include <QUdpSocket>

namespace nonetgrid {
namespace lan {
namespace {

constexpr int kBeaconIntervalMs = 1000;
constexpr int kStaleTimeoutMs = 3500;

}  // namespace

int LanDiscovery::staleTimeoutMs()
{
    return kStaleTimeoutMs;
}

LanDiscovery::LanDiscovery(QObject *parent)
    : QObject(parent)
{
}

LanDiscovery::~LanDiscovery()
{
    stopBroadcasting();
    stopListening();
}

bool LanDiscovery::startBroadcasting(const QString &roomId, const QString &hostName,
                                     Difficulty difficulty, quint16 tcpPort, QString *error)
{
    stopBroadcasting();

    m_roomId = roomId;
    m_hostName = hostName;
    m_difficulty = difficulty;
    m_tcpPort = tcpPort;

    m_beacon = new QUdpSocket(this);
    m_beacon->setSocketOption(QAbstractSocket::MulticastTtlOption, 1);

    m_beaconTimer = new QTimer(this);
    m_beaconTimer->setInterval(kBeaconIntervalMs);
    connect(m_beaconTimer, &QTimer::timeout, this, &LanDiscovery::sendBeacon);

    sendBeacon();
    m_beaconTimer->start();
    if (error)
        error->clear();
    return true;
}

void LanDiscovery::stopBroadcasting()
{
    if (m_beaconTimer) {
        m_beaconTimer->stop();
        m_beaconTimer->deleteLater();
        m_beaconTimer = nullptr;
    }
    if (m_beacon) {
        m_beacon->close();
        m_beacon->deleteLater();
        m_beacon = nullptr;
    }
}

void LanDiscovery::sendBeacon()
{
    if (!m_beacon || m_roomId.isEmpty())
        return;
    const QByteArray datagram = makeAnnounce(m_roomId, m_hostName, m_difficulty, m_tcpPort).encode();
    m_beacon->writeDatagram(datagram, QHostAddress::Broadcast, kDiscoveryPort);
}

bool LanDiscovery::startListening(QString *error)
{
    if (m_listener)
        return true;

    m_listener = new QUdpSocket(this);
    const bool bound = m_listener->bind(QHostAddress::AnyIPv4, kDiscoveryPort,
                                        QUdpSocket::ShareAddress | QUdpSocket::ReuseAddressHint);
    if (!bound) {
        if (error)
            *error = m_listener->errorString();
        m_listener->deleteLater();
        m_listener = nullptr;
        return false;
    }

    connect(m_listener, &QUdpSocket::readyRead, this, &LanDiscovery::readPendingDatagrams);

    m_sweepTimer = new QTimer(this);
    m_sweepTimer->setInterval(1000);
    connect(m_sweepTimer, &QTimer::timeout, this, &LanDiscovery::sweepRooms);
    m_sweepTimer->start();

    if (error)
        error->clear();
    return true;
}

void LanDiscovery::stopListening()
{
    if (m_sweepTimer) {
        m_sweepTimer->stop();
        m_sweepTimer->deleteLater();
        m_sweepTimer = nullptr;
    }
    if (m_listener) {
        m_listener->close();
        m_listener->deleteLater();
        m_listener = nullptr;
    }
    if (!m_rooms.isEmpty()) {
        m_rooms.clear();
        emit roomsChanged();
    }
}

bool LanDiscovery::isListening() const
{
    return m_listener != nullptr;
}

QList<LanDiscovery::Room> LanDiscovery::rooms() const
{
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    QList<Room> fresh;
    fresh.reserve(m_rooms.size());
    for (const Room &room : m_rooms) {
        if (now - room.lastSeenMs <= kStaleTimeoutMs)
            fresh.append(room);
    }
    return fresh;
}

void LanDiscovery::readPendingDatagrams()
{
    if (!m_listener)
        return;

    bool changed = false;
    while (m_listener->hasPendingDatagrams()) {
        QByteArray buffer;
        buffer.resize(static_cast<int>(m_listener->pendingDatagramSize()));
        QHostAddress sender;
        quint16 senderPort = 0;
        const qint64 read = m_listener->readDatagram(buffer.data(), buffer.size(), &sender, &senderPort);
        if (read <= 0)
            continue;

        const Message message = Message::decode(buffer);
        if (message.type != MessageType::Announce)
            continue;

        const QString roomId = roomIdOf(message);
        if (roomId.isEmpty())
            continue;

        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        bool updated = false;
        for (Room &room : m_rooms) {
            if (room.roomId == roomId) {
                room.hostName = hostNameOf(message);
                room.difficulty = difficultyOf(message);
                room.address = sender;
                room.port = tcpPortOf(message);
                room.lastSeenMs = now;
                updated = true;
                break;
            }
        }
        if (!updated) {
            Room room;
            room.roomId = roomId;
            room.hostName = hostNameOf(message);
            room.difficulty = difficultyOf(message);
            room.address = sender;
            room.port = tcpPortOf(message);
            room.lastSeenMs = now;
            m_rooms.append(room);
        }
        changed = true;
    }

    if (changed)
        emit roomsChanged();
}

void LanDiscovery::sweepRooms()
{
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    const int before = m_rooms.size();
    for (int i = m_rooms.size() - 1; i >= 0; --i) {
        if (now - m_rooms.at(i).lastSeenMs > kStaleTimeoutMs)
            m_rooms.removeAt(i);
    }
    if (m_rooms.size() != before)
        emit roomsChanged();
}

}  // namespace lan
}  // namespace nonetgrid
