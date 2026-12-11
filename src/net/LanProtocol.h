#pragma once

#include "core/model/Puzzle.h"

#include <QByteArray>
#include <QJsonObject>
#include <QString>

namespace nonetgrid {
namespace lan {

/// Fixed ports: LAN races are meant to be zero-configuration. The TCP port can
/// be overridden per room (tests use an ephemeral one).
inline constexpr quint16 kDefaultTcpPort = 11451;
inline constexpr quint16 kDiscoveryPort = 11452;
inline constexpr int kProtocolVersion = 1;
inline constexpr int kDefaultCountdownMs = 3000;
inline constexpr int kMaxLineBytes = 64 * 1024;

enum class MessageType {
    Hello,
    Welcome,
    Start,
    Finish,
    Progress,
    Surrender,
    PeerLeft,
    Announce,
    Unknown
};

QString typeKey(MessageType type);
MessageType typeFromKey(const QString &key);

/// One newline terminated JSON frame. `payload` carries the typed fields; the
/// envelope adds the protocol version and the message type.
struct Message
{
    MessageType type = MessageType::Unknown;
    QJsonObject payload;

    QByteArray encode() const;  // includes the trailing newline
    static Message decode(const QByteArray &line);
};

Message makeHello(const QString &playerName);
Message makeWelcome(const QString &roomId, const QString &hostName, Difficulty difficulty);
Message makeStart(const Puzzle &puzzle, int countdownMs);
Message makeFinish(qint64 elapsedMs, int hintsUsed);
Message makeProgress(int percent);
Message makeSurrender();
Message makePeerLeft();
Message makeAnnounce(const QString &roomId, const QString &hostName, Difficulty difficulty,
                     quint16 tcpPort);

QString playerNameOf(const Message &message);
QString roomIdOf(const Message &message);
QString hostNameOf(const Message &message);
Difficulty difficultyOf(const Message &message, bool *ok = nullptr);
Puzzle puzzleOf(const Message &message);
int countdownOf(const Message &message);
qint64 elapsedMsOf(const Message &message);
int hintsOf(const Message &message);
int percentOf(const Message &message);
quint16 tcpPortOf(const Message &message);

}  // namespace lan
}  // namespace nonetgrid
