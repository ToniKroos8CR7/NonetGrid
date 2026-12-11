#pragma once

#include "core/model/Puzzle.h"

#include <QByteArray>
#include <QJsonObject>
#include <QObject>
#include <QString>
#include <QVector>

class QTcpSocket;
class QTimer;

namespace nonetgrid {

class ProfileStore;

struct OnlineRoomInfo
{
    QString room;
    QString host;
    QString difficulty;
    int players = 0;
};

/// One seat in an online 1v1 race. Transport is a plain TCP socket carrying one
/// JSON frame per line (same dialect as the LAN peer), so the online mode needs
/// no Qt module beyond Network. Signals mirror LanPeer.
class OnlinePeer : public QObject
{
    Q_OBJECT

public:
    enum class State {
        Idle,
        Connecting,
        Identifying,
        Lobby,
        Room,
        Racing,
        Finished
    };

    explicit OnlinePeer(ProfileStore *profile, QObject *parent = nullptr);
    ~OnlinePeer() override;

    void connectToServer(const QString &address = QString());
    void disconnectFromServer();

    void requestRooms();
    void createRoom(Difficulty difficulty);
    void joinRoom(const QString &roomCode);
    void setReady();
    /// Re-send the ready flag after the opponent joined (some servers drop a
    /// ready that arrived while the room was still empty).
    void reannounceReady();
    /// Best-effort surrender: tells the server, then the caller leaves the room.
    void surrender();
    void leaveRoom();
    void reportFinished(qint64 elapsedMs, int hintsUsed);
    /// Share the local fill percentage so the opponent's strip can follow it.
    void reportProgress(int percent);
    void rename(const QString &name);

    State state() const { return m_state; }
    bool isConnected() const;
    QString playerName() const { return m_playerName; }
    QString opponentName() const { return m_opponentName; }
    QString roomCode() const { return m_roomCode; }
    Difficulty difficulty() const { return m_difficulty; }
    const Puzzle &puzzle() const { return m_puzzle; }
    bool readySent() const { return m_readySent; }
    bool isOpponentReady() const { return m_opponentReady; }

    /// "host:port" / "tcp://host:port" / "host" (default port 11451).
    static bool parseServerAddress(const QString &address, QString *host, quint16 *port);

signals:
    void connected();
    void identified(const QString &name, bool created);
    void roomsListed(const QVector<OnlineRoomInfo> &rooms);
    void roomCreated(const QString &code);
    void roomJoined(const QString &hostName);
    void opponentJoined(const QString &name);
    void readyChanged();
    void opponentReady();
    void raceStarting(const Puzzle &puzzle, int countdownMs);
    void opponentFinished(qint64 elapsedMs);
    void opponentProgress(int percent);
    void raceResult(const QString &winner, qint64 hostMs, qint64 guestMs, const QString &you,
                    const QString &reason, const QString &outcome);
    void opponentLeft();
    void opponentSurrendered();
    void failed(const QString &message);
    void stateChanged();

private:
    void sendFrame(const QString &type, const QJsonObject &payload = QJsonObject());
    void handleFrame(const QString &text);
    void handleLineBuffer();
    void setState(State state);
    void resetRoom();
    QTcpSocket *m_socket = nullptr;
    QTimer *m_pingTimer = nullptr;
    ProfileStore *m_profile = nullptr;
    QByteArray m_buffer;
    State m_state = State::Idle;
    QString m_playerName;
    QString m_opponentName;
    QString m_roomCode;
    Difficulty m_difficulty = Difficulty::Easy;
    Puzzle m_puzzle;
    bool m_readySent = false;
    bool m_opponentReady = false;
};

}  // namespace nonetgrid
