#include "net/LanProtocol.h"

#include "core/model/MapDocument.h"

#include <QJsonDocument>
#include <QJsonParseError>

namespace nonetgrid {
namespace lan {

QString typeKey(MessageType type)
{
    switch (type) {
    case MessageType::Hello:
        return QStringLiteral("hello");
    case MessageType::Welcome:
        return QStringLiteral("welcome");
    case MessageType::Start:
        return QStringLiteral("start");
    case MessageType::Finish:
        return QStringLiteral("finish");
    case MessageType::Progress:
        return QStringLiteral("progress");
    case MessageType::Surrender:
        return QStringLiteral("surrender");
    case MessageType::PeerLeft:
        return QStringLiteral("peer-left");
    case MessageType::Announce:
        return QStringLiteral("announce");
    case MessageType::Unknown:
        break;
    }
    return QStringLiteral("unknown");
}

MessageType typeFromKey(const QString &key)
{
    if (key == QLatin1String("hello"))
        return MessageType::Hello;
    if (key == QLatin1String("welcome"))
        return MessageType::Welcome;
    if (key == QLatin1String("start"))
        return MessageType::Start;
    if (key == QLatin1String("finish"))
        return MessageType::Finish;
    if (key == QLatin1String("progress"))
        return MessageType::Progress;
    if (key == QLatin1String("surrender"))
        return MessageType::Surrender;
    if (key == QLatin1String("peer-left"))
        return MessageType::PeerLeft;
    if (key == QLatin1String("announce"))
        return MessageType::Announce;
    return MessageType::Unknown;
}

QByteArray Message::encode() const
{
    QJsonObject object = payload;
    object.insert(QStringLiteral("t"), typeKey(type));
    object.insert(QStringLiteral("v"), kProtocolVersion);
    QByteArray bytes = QJsonDocument(object).toJson(QJsonDocument::Compact);
    bytes.append('\n');
    return bytes;
}

Message Message::decode(const QByteArray &line)
{
    Message message;
    if (line.isEmpty() || line.size() > kMaxLineBytes)
        return message;

    QJsonParseError error{};
    const QJsonDocument document = QJsonDocument::fromJson(line, &error);
    if (error.error != QJsonParseError::NoError || !document.isObject())
        return message;

    const QJsonObject object = document.object();
    message.type = typeFromKey(object.value(QStringLiteral("t")).toString());
    message.payload = object;
    message.payload.remove(QStringLiteral("t"));
    message.payload.remove(QStringLiteral("v"));
    return message;
}

Message makeHello(const QString &playerName)
{
    Message message;
    message.type = MessageType::Hello;
    message.payload.insert(QStringLiteral("name"), playerName);
    return message;
}

Message makeWelcome(const QString &roomId, const QString &hostName, Difficulty difficulty)
{
    Message message;
    message.type = MessageType::Welcome;
    message.payload.insert(QStringLiteral("room"), roomId);
    message.payload.insert(QStringLiteral("host"), hostName);
    message.payload.insert(QStringLiteral("difficulty"), Puzzle::infoFor(difficulty).key);
    return message;
}

Message makeStart(const Puzzle &puzzle, int countdownMs)
{
    Message message;
    message.type = MessageType::Start;
    const QByteArray encoded = MapDocument::fromPuzzle(puzzle).encode();
    message.payload.insert(QStringLiteral("puzzle"),
                           QJsonDocument::fromJson(encoded).object());
    // Keep the original library id so both peers agree on the puzzle identity.
    message.payload.insert(QStringLiteral("puzzleId"), puzzle.id);
    message.payload.insert(QStringLiteral("countdownMs"), qMax(0, countdownMs));
    return message;
}

Message makeFinish(qint64 elapsedMs, int hintsUsed)
{
    Message message;
    message.type = MessageType::Finish;
    message.payload.insert(QStringLiteral("elapsedMs"), static_cast<double>(qMax<qint64>(0, elapsedMs)));
    message.payload.insert(QStringLiteral("hints"), qMax(0, hintsUsed));
    return message;
}

Message makeProgress(int percent)
{
    Message message;
    message.type = MessageType::Progress;
    message.payload.insert(QStringLiteral("percent"), qBound(0, percent, 100));
    return message;
}

Message makeSurrender()
{
    Message message;
    message.type = MessageType::Surrender;
    return message;
}

Message makePeerLeft()
{
    Message message;
    message.type = MessageType::PeerLeft;
    return message;
}

Message makeAnnounce(const QString &roomId, const QString &hostName, Difficulty difficulty,
                     quint16 tcpPort)
{
    Message message;
    message.type = MessageType::Announce;
    message.payload.insert(QStringLiteral("room"), roomId);
    message.payload.insert(QStringLiteral("host"), hostName);
    message.payload.insert(QStringLiteral("difficulty"), Puzzle::infoFor(difficulty).key);
    message.payload.insert(QStringLiteral("port"), static_cast<int>(tcpPort));
    return message;
}

QString playerNameOf(const Message &message)
{
    return message.payload.value(QStringLiteral("name")).toString();
}

QString roomIdOf(const Message &message)
{
    return message.payload.value(QStringLiteral("room")).toString();
}

QString hostNameOf(const Message &message)
{
    return message.payload.value(QStringLiteral("host")).toString();
}

Difficulty difficultyOf(const Message &message, bool *ok)
{
    const QString key = message.payload.value(QStringLiteral("difficulty")).toString();
    for (const DifficultyInfo &info : Puzzle::allDifficulties()) {
        if (key.compare(info.key, Qt::CaseInsensitive) == 0) {
            if (ok)
                *ok = true;
            return info.level;
        }
    }
    if (ok)
        *ok = false;
    return Difficulty::Easy;
}

Puzzle puzzleOf(const Message &message)
{
    const QJsonValue value = message.payload.value(QStringLiteral("puzzle"));
    if (!value.isObject())
        return Puzzle();

    const QByteArray bytes = QJsonDocument(value.toObject()).toJson();
    MapDocument document = MapDocument::decode(bytes);
    Puzzle puzzle = document.toPuzzle();
    if (puzzle.valid) {
        const QString originalId = message.payload.value(QStringLiteral("puzzleId")).toString();
        if (!originalId.isEmpty())
            puzzle.id = originalId;
    }
    return puzzle;
}

int countdownOf(const Message &message)
{
    return message.payload.value(QStringLiteral("countdownMs")).toInt(kDefaultCountdownMs);
}

qint64 elapsedMsOf(const Message &message)
{
    return static_cast<qint64>(message.payload.value(QStringLiteral("elapsedMs")).toDouble(-1));
}

int hintsOf(const Message &message)
{
    return message.payload.value(QStringLiteral("hints")).toInt(0);
}

int percentOf(const Message &message)
{
    return qBound(0, message.payload.value(QStringLiteral("percent")).toInt(), 100);
}

quint16 tcpPortOf(const Message &message)
{
    const int port = message.payload.value(QStringLiteral("port")).toInt(0);
    if (port <= 0 || port > 65535)
        return kDefaultTcpPort;
    return static_cast<quint16>(port);
}

}  // namespace lan
}  // namespace nonetgrid
