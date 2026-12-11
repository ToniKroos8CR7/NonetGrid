#pragma once

#include "core/model/Puzzle.h"
#include "net/LanProtocol.h"

#include <QHostAddress>
#include <QObject>
#include <QString>
#include <QStringList>

class QTcpServer;
class QTcpSocket;

namespace nonetgrid {
namespace lan {

class LanDiscovery;

/// One 1v1 LAN room. A host owns a QTcpServer plus the UDP beacon; a guest owns
/// a single QTcpSocket. Both sides are symmetric after the handshake: the host
/// picks the puzzle, sends it with the start frame, and each side reports its
/// own finish time. The shorter time wins.
class LanPeer : public QObject
{
    Q_OBJECT

public:
    enum class Role { None, Host, Guest };
    enum class State {
        Idle,          ///< nothing open
        Lobby,         ///< host listening / guest connected, waiting for a player or a start
        Starting,      ///< start frame exchanged, countdown running in the UI
        Racing,        ///< both players solving
        LocalFinished, ///< this side solved, waiting for the opponent
        Finished       ///< both sides solved
    };

    explicit LanPeer(QObject *parent = nullptr);
    ~LanPeer() override;

    bool host(quint16 tcpPort, const QString &playerName, const QString &roomName,
              Difficulty difficulty, QString *error = nullptr);
    bool join(const QHostAddress &address, quint16 tcpPort, const QString &playerName,
              QString *error = nullptr);
    void leave();

    void setDiscoveryEnabled(bool enabled);
    bool discoveryEnabled() const;

    Role role() const;
    State state() const;
    bool isConnected() const;

    quint16 tcpPort() const;
    QString roomId() const;
    QString roomName() const;
    QString localPlayerName() const;
    QString opponentName() const;
    Difficulty difficulty() const;
    const Puzzle &puzzle() const;

    QStringList localAddresses() const;

    /// Host side: generate a unique random puzzle shared with the guest.
    void choosePuzzle(Difficulty difficulty);
    void setPuzzle(const Puzzle &puzzle);

    /// Host side: broadcast the start frame; both ends react with raceStarting().
    bool beginRace(int countdownMs = kDefaultCountdownMs);

    /// Send this side's result to the opponent.
    void reportLocalFinished(qint64 elapsedMs, int hintsUsed);
    /// Tell the opponent this side gives up (they win immediately).
    void surrender();
    /// Share the local fill percentage for the opponent's progress strip.
    void reportProgress(int percent);

signals:
    void hosted();                              ///< server up and beaconing
    void joined();                              ///< guest accepted by the host
    void opponentJoined(const QString &name);   ///< host: someone entered the room
    void raceStarting(const Puzzle &puzzle, int countdownMs);
    void opponentFinished(qint64 elapsedMs, int hintsUsed);
    void opponentSurrendered();
    void opponentProgress(int percent);
    void opponentLeft();
    void failed(const QString &message);
    void stateChanged();

private:
    void acceptConnection();
    void handleSocketReady();
    void handleLine(const QByteArray &line);
    void sendMessage(const Message &message);
    void setState(State state);
    void closeSockets();
    void fail(const QString &message);

    Role m_role = Role::None;
    State m_state = State::Idle;

    QTcpServer *m_server = nullptr;
    QTcpSocket *m_socket = nullptr;
    LanDiscovery *m_discovery = nullptr;
    QByteArray m_buffer;

    bool m_discoveryEnabled = true;
    quint16 m_tcpPort = kDefaultTcpPort;
    QString m_roomId;
    QString m_roomName;
    QString m_localName;
    QString m_opponentName;
    Difficulty m_difficulty = Difficulty::Easy;
    Puzzle m_puzzle;
};

}  // namespace lan
}  // namespace nonetgrid
