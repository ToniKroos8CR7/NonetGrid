#include "net/OnlinePeer.h"

#include "core/generator/RandomPuzzleGenerator.h"
#include "net/LanProtocol.h"
#include "net/ProfileStore.h"

#include <QAbstractSocket>
#include <QDateTime>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTcpSocket>
#include <QTimer>

namespace nonetgrid {
namespace {

Difficulty difficultyFromKey(const QString &key)
{
    for (const DifficultyInfo &info : Puzzle::allDifficulties()) {
        if (key.compare(info.key, Qt::CaseInsensitive) == 0)
            return info.level;
    }
    return Difficulty::Easy;
}

quint32 puzzleSeed(const Puzzle &puzzle)
{
    const QByteArray content = (puzzle.id + QLatin1Char('\n') +
                                puzzle.rows.join(QLatin1Char('\n'))).toUtf8();
    quint32 seed = 2166136261u;
    for (const char byte : content) {
        seed ^= static_cast<quint8>(byte);
        seed *= 16777619u;
    }
    return seed;
}

QString describeError(const QString &code)
{
    if (code == QLatin1String("bad-frame"))
        return QStringLiteral("服务器无法解析请求，请更新客户端");
    if (code == QLatin1String("unauthorized"))
        return QStringLiteral("身份尚未建立，请稍后重试");
    if (code == QLatin1String("already-in-room"))
        return QStringLiteral("你已经在一个房间里了");
    if (code == QLatin1String("room-not-found"))
        return QStringLiteral("房号不存在，请确认后重试");
    if (code == QLatin1String("room-full"))
        return QStringLiteral("房间已满或已开始对战");
    if (code == QLatin1String("waiting-for-opponent"))
        return QStringLiteral("还在等对手加入");
    if (code == QLatin1String("no-puzzle"))
        return QStringLiteral("服务器没有这个难度的题目");
    if (code == QLatin1String("not-racing"))
        return QStringLiteral("当前不在对局中");
    if (code == QLatin1String("server-busy"))
        return QStringLiteral("服务器繁忙，请稍后再试");
    if (code == QLatin1String("unknown-frame"))
        return QStringLiteral("服务器不认识该请求，请更新客户端");
    return QStringLiteral("服务器返回错误：%1").arg(code);
}

}  // namespace

OnlinePeer::OnlinePeer(ProfileStore *profile, QObject *parent)
    : QObject(parent), m_profile(profile)
{
    m_socket = new QTcpSocket(this);

    m_pingTimer = new QTimer(this);
    m_pingTimer->setInterval(15000);

    connect(m_socket, &QTcpSocket::connected, this, [this] {
        setState(State::Identifying);
        QJsonObject payload;
        const QString token = m_profile ? m_profile->token() : QString();
        if (!token.isEmpty())
            payload.insert(QStringLiteral("token"), token);
        payload.insert(QStringLiteral("name"),
                       m_profile ? m_profile->ensureNickname() : QStringLiteral("玩家"));
        sendFrame(QStringLiteral("identify"), payload);
        m_pingTimer->start();
        emit connected();
    });

    connect(m_socket, &QTcpSocket::disconnected, this, [this] {
        m_pingTimer->stop();
        m_buffer.clear();
        const bool wasBusy = (m_state == State::Racing || m_state == State::Room);
        resetRoom();
        setState(State::Idle);
        if (wasBusy)
            emit opponentLeft();
    });

    connect(m_socket, &QTcpSocket::readyRead, this, &OnlinePeer::handleLineBuffer);

    connect(m_socket, &QTcpSocket::errorOccurred, this, [this](QAbstractSocket::SocketError) {
        emit failed(QStringLiteral("无法连接服务器：%1").arg(m_socket->errorString()));
        m_pingTimer->stop();
        setState(State::Idle);
    });

    connect(m_pingTimer, &QTimer::timeout, this, [this] {
        if (m_socket->state() != QAbstractSocket::ConnectedState)
            return;
        QJsonObject payload;
        payload.insert(QStringLiteral("ts"),
                       static_cast<double>(QDateTime::currentMSecsSinceEpoch()));
        sendFrame(QStringLiteral("ping"), payload);
    });
}

OnlinePeer::~OnlinePeer()
{
    if (m_socket && m_socket->state() == QAbstractSocket::ConnectedState) {
        if (!m_roomCode.isEmpty())
            sendFrame(QStringLiteral("room-leave"));
        m_socket->flush();
        m_socket->disconnectFromHost();
    }
}

bool OnlinePeer::parseServerAddress(const QString &address, QString *host, quint16 *port)
{
    QString work = address.trimmed();
    if (work.isEmpty())
        return false;
    const int scheme = work.indexOf(QLatin1String("://"));
    if (scheme >= 0)
        work = work.mid(scheme + 3);
    const int slash = work.indexOf(QLatin1Char('/'));
    if (slash >= 0)
        work = work.left(slash);
    if (work.isEmpty())
        return false;

    quint16 parsedPort = 11451;
    QString parsedHost = work;
    const int colon = work.lastIndexOf(QLatin1Char(':'));
    if (colon > 0) {
        parsedHost = work.left(colon);
        bool ok = false;
        const uint value = work.mid(colon + 1).toUInt(&ok);
        if (!ok || value == 0 || value > 65535)
            return false;
        parsedPort = static_cast<quint16>(value);
    }
    if (parsedHost.isEmpty())
        return false;
    *host = parsedHost;
    *port = parsedPort;
    return true;
}

void OnlinePeer::connectToServer(const QString &address)
{
    if (!m_profile && address.isEmpty())
        return;
    if (m_socket->state() == QAbstractSocket::ConnectedState
        || m_socket->state() == QAbstractSocket::ConnectingState) {
        return;
    }
    QString host;
    quint16 port = 11451;
    const QString target = address.isEmpty() ? m_profile->serverUrl() : address;
    if (!parseServerAddress(target, &host, &port)) {
        emit failed(QStringLiteral("服务器地址格式不对，应形如 boardbuddy.cn:11451"));
        return;
    }
    setState(State::Connecting);
    m_socket->connectToHost(host, port);
}

void OnlinePeer::disconnectFromServer()
{
    m_pingTimer->stop();
    m_socket->abort();
    resetRoom();
    setState(State::Idle);
}

bool OnlinePeer::isConnected() const
{
    return m_socket && m_socket->state() == QAbstractSocket::ConnectedState;
}

void OnlinePeer::requestRooms()
{
    sendFrame(QStringLiteral("room-list"));
}

void OnlinePeer::createRoom(Difficulty difficulty)
{
    m_difficulty = difficulty;
    m_readySent = false;
    m_opponentReady = false;
    QJsonObject payload;
    payload.insert(QStringLiteral("difficulty"), Puzzle::infoFor(difficulty).key);
    sendFrame(QStringLiteral("room-create"), payload);
}

void OnlinePeer::joinRoom(const QString &roomCode)
{
    m_readySent = false;
    m_opponentReady = false;
    QJsonObject payload;
    payload.insert(QStringLiteral("room"), roomCode.trimmed().toUpper());
    sendFrame(QStringLiteral("room-join"), payload);
}

void OnlinePeer::setReady()
{
    if (m_readySent)
        return;
    m_readySent = true;
    sendFrame(QStringLiteral("ready"));
    emit readyChanged();
}

void OnlinePeer::reannounceReady()
{
    if (!m_readySent)
        return;
    sendFrame(QStringLiteral("ready"));
}

void OnlinePeer::surrender()
{
    sendFrame(QStringLiteral("surrender"));
}

void OnlinePeer::leaveRoom()
{
    if (!m_roomCode.isEmpty())
        sendFrame(QStringLiteral("room-leave"));
    resetRoom();
    if (m_socket->state() == QAbstractSocket::ConnectedState)
        setState(State::Lobby);
}

void OnlinePeer::reportFinished(qint64 elapsedMs, int hintsUsed)
{
    QJsonObject payload;
    payload.insert(QStringLiteral("elapsedMs"), static_cast<double>(qMax<qint64>(0, elapsedMs)));
    payload.insert(QStringLiteral("hints"), qMax(0, hintsUsed));
    sendFrame(QStringLiteral("finish"), payload);
}

void OnlinePeer::reportProgress(int percent)
{
    if (m_state != State::Racing)
        return;
    QJsonObject payload;
    payload.insert(QStringLiteral("percent"), qBound(0, percent, 100));
    sendFrame(QStringLiteral("progress"), payload);
}

void OnlinePeer::rename(const QString &name)
{
    const QString trimmed = name.trimmed();
    if (trimmed.isEmpty())
        return;
    m_playerName = trimmed;
    QJsonObject payload;
    payload.insert(QStringLiteral("name"), trimmed);
    sendFrame(QStringLiteral("rename"), payload);
}

void OnlinePeer::sendFrame(const QString &type, const QJsonObject &payload)
{
    if (!m_socket || m_socket->state() != QAbstractSocket::ConnectedState)
        return;
    QJsonObject frame = payload;
    frame.insert(QStringLiteral("t"), type);
    frame.insert(QStringLiteral("v"), 1);
    QByteArray bytes = QJsonDocument(frame).toJson(QJsonDocument::Compact);
    bytes.append(static_cast<char>('\n'));
    m_socket->write(bytes);
}

void OnlinePeer::handleLineBuffer()
{
    m_buffer.append(m_socket->readAll());
    int index = m_buffer.indexOf('\n');
    while (index >= 0) {
        const QByteArray line = m_buffer.left(index).trimmed();
        m_buffer.remove(0, index + 1);
        if (!line.isEmpty())
            handleFrame(QString::fromUtf8(line));
        index = m_buffer.indexOf('\n');
    }
}

void OnlinePeer::handleFrame(const QString &text)
{
    QJsonParseError error{};
    const QJsonDocument document = QJsonDocument::fromJson(text.toUtf8(), &error);
    if (error.error != QJsonParseError::NoError || !document.isObject())
        return;

    const QJsonObject object = document.object();
    const QString type = object.value(QStringLiteral("t")).toString();

    if (type == QLatin1String("welcome"))
        return;

    if (type == QLatin1String("identified")) {
        const QJsonObject player = object.value(QStringLiteral("player")).toObject();
        m_playerName = player.value(QStringLiteral("name")).toString();
        const QString token = object.value(QStringLiteral("token")).toString();
        if (!token.isEmpty() && m_profile)
            m_profile->setToken(token);
        const bool created = object.value(QStringLiteral("created")).toBool();
        setState(State::Lobby);
        emit identified(m_playerName, created);
        return;
    }

    if (type == QLatin1String("room-created")) {
        m_roomCode = object.value(QStringLiteral("room")).toString();
        m_difficulty = difficultyFromKey(object.value(QStringLiteral("difficulty")).toString());
        m_opponentName.clear();
        setState(State::Room);
        emit roomCreated(m_roomCode);
        return;
    }

    if (type == QLatin1String("room-joined")) {
        m_roomCode = object.value(QStringLiteral("room")).toString();
        m_opponentName = object.value(QStringLiteral("host")).toString();
        m_difficulty = difficultyFromKey(object.value(QStringLiteral("difficulty")).toString());
        setState(State::Room);
        emit roomJoined(m_opponentName);
        return;
    }

    if (type == QLatin1String("peer-joined")) {
        m_opponentName = object.value(QStringLiteral("name")).toString();
        // A ready pressed before the room was full must be repeated, otherwise
        // the room can never reach "both ready".
        if (m_readySent)
            reannounceReady();
        emit opponentJoined(m_opponentName);
        return;
    }

    if (type == QLatin1String("peer-surrender") || type == QLatin1String("surrender")) {
        emit opponentSurrendered();
        return;
    }

    if (type == QLatin1String("room-list")) {
        const QJsonArray rooms = object.value(QStringLiteral("rooms")).toArray();
        QVector<OnlineRoomInfo> result;
        result.reserve(rooms.size());
        for (const QJsonValue &value : rooms) {
            const QJsonObject room = value.toObject();
            OnlineRoomInfo info;
            info.room = room.value(QStringLiteral("room")).toString();
            info.host = room.value(QStringLiteral("host")).toString();
            info.difficulty = room.value(QStringLiteral("difficulty")).toString();
            info.players = room.value(QStringLiteral("players")).toInt();
            result.append(info);
        }
        emit roomsListed(result);
        return;
    }

    if (type == QLatin1String("start")) {
        const lan::Message message = lan::Message::decode(text.toUtf8());
        const Puzzle puzzle = lan::puzzleOf(message);
        if (!puzzle.valid) {
            emit failed(QStringLiteral("收到无法解析的关卡数据"));
            return;
        }
        m_puzzle = RandomPuzzleGenerator::generate(puzzle.difficulty, puzzleSeed(puzzle));
        m_difficulty = m_puzzle.difficulty;
        m_readySent = false;
        m_opponentReady = false;
        const int countdownMs = object.value(QStringLiteral("countdownMs")).toInt(3000);
        setState(State::Racing);
        emit raceStarting(m_puzzle, countdownMs);
        return;
    }

    if (type == QLatin1String("peer-ready")) {
        m_opponentReady = true;
        emit opponentReady();
        return;
    }

    if (type == QLatin1String("peer-progress")) {
        if (m_state != State::Racing)
            return;
        emit opponentProgress(qBound(0, object.value(QStringLiteral("percent")).toInt(), 100));
        return;
    }

    if (type == QLatin1String("peer-finished")) {
        if (m_state != State::Racing && m_state != State::Finished)
            return;
        emit opponentFinished(static_cast<qint64>(object.value(QStringLiteral("ms")).toDouble()));
        return;
    }

    if (type == QLatin1String("result")) {
        // A late result after the player already left the room must not drag
        // them back onto the result screen.
        if (m_state != State::Racing && m_state != State::Finished)
            return;
        const QString winner = object.value(QStringLiteral("winner")).toString();
        const auto millisOf = [](const QJsonValue &value) -> qint64 {
            if (value.isNull() || !value.isDouble())
                return -1;
            const double ms = value.toDouble();
            return ms > 0.0 ? static_cast<qint64>(ms) : -1;
        };
        const qint64 hostMs = millisOf(object.value(QStringLiteral("hostMs")));
        const qint64 guestMs = millisOf(object.value(QStringLiteral("guestMs")));
        const QString you = object.value(QStringLiteral("you")).toString();
        const QString reason = object.value(QStringLiteral("reason")).toString();
        const QString outcome = object.value(QStringLiteral("outcome")).toString();
        setState(State::Finished);
        emit raceResult(winner, hostMs, guestMs, you, reason, outcome);
        return;
    }

    if (type == QLatin1String("peer-left")) {
        m_opponentName.clear();
        emit opponentLeft();
        return;
    }

    if (type == QLatin1String("error")) {
        emit failed(describeError(object.value(QStringLiteral("code")).toString()));
        return;
    }
}

void OnlinePeer::setState(State state)
{
    if (m_state == state)
        return;
    m_state = state;
    emit stateChanged();
}

void OnlinePeer::resetRoom()
{
    m_roomCode.clear();
    m_opponentName.clear();
    m_readySent = false;
    m_opponentReady = false;
    m_puzzle = Puzzle();
}

}  // namespace nonetgrid
