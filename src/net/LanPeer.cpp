#include "net/LanPeer.h"

#include "core/generator/RandomPuzzleGenerator.h"
#include "net/LanDiscovery.h"

#include <QNetworkInterface>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTimer>
#include <QUuid>

namespace nonetgrid {
namespace lan {

LanPeer::LanPeer(QObject *parent)
    : QObject(parent)
{
}

LanPeer::~LanPeer()
{
    leave();
}

bool LanPeer::host(quint16 tcpPort, const QString &playerName, const QString &roomName,
                   Difficulty difficulty, QString *error)
{
    leave();

    m_role = Role::Host;
    m_localName = playerName.trimmed().isEmpty() ? QStringLiteral("房主") : playerName.trimmed();
    m_roomName = roomName.trimmed().isEmpty() ? m_localName : roomName.trimmed();
    m_difficulty = difficulty;
    m_roomId = QUuid::createUuid().toString(QUuid::WithoutBraces).left(8);
    choosePuzzle(difficulty);

    m_server = new QTcpServer(this);
    if (!m_server->listen(QHostAddress::Any, tcpPort)) {
        const QString reason = QStringLiteral("无法监听端口 %1：%2")
                                   .arg(tcpPort)
                                   .arg(m_server->errorString());
        fail(reason);
        if (error)
            *error = reason;
        return false;
    }
    m_tcpPort = m_server->serverPort();
    connect(m_server, &QTcpServer::newConnection, this, &LanPeer::acceptConnection);

    if (m_discoveryEnabled) {
        m_discovery = new LanDiscovery(this);
        m_discovery->startBroadcasting(m_roomId, m_roomName, m_difficulty, m_tcpPort);
    }

    setState(State::Lobby);
    if (error)
        error->clear();
    emit hosted();
    return true;
}

bool LanPeer::join(const QHostAddress &address, quint16 tcpPort, const QString &playerName,
                   QString *error)
{
    leave();

    if (address.isNull()) {
        if (error)
            *error = QStringLiteral("目标地址为空");
        return false;
    }

    m_role = Role::Guest;
    m_localName = playerName.trimmed().isEmpty() ? QStringLiteral("玩家") : playerName.trimmed();

    m_socket = new QTcpSocket(this);
    connect(m_socket, &QTcpSocket::connected, this, [this] {
        sendMessage(makeHello(m_localName));
    });
    connect(m_socket, &QTcpSocket::readyRead, this, &LanPeer::handleSocketReady);
    connect(m_socket, &QTcpSocket::disconnected, this, [this] {
        if (m_role == Role::None)
            return;
        const bool hadOpponent = !m_opponentName.isEmpty();
        closeSockets();
        if (hadOpponent)
            emit opponentLeft();
        setState(State::Idle);
    });
    connect(m_socket, &QTcpSocket::errorOccurred, this, [this](QAbstractSocket::SocketError) {
        if (m_role == Role::None || m_state != State::Idle)
            return;
        fail(QStringLiteral("无法连接房间：%1").arg(m_socket ? m_socket->errorString()
                                                            : QStringLiteral("未知错误")));
    });

    m_socket->connectToHost(address, tcpPort);

    // No answer at all -> tell the player instead of hanging forever.
    QTimer::singleShot(6000, this, [this] {
        if (m_role == Role::Guest && m_state == State::Idle)
            fail(QStringLiteral("连接超时，请确认对方已创建房间且防火墙放行"));
    });

    if (error)
        error->clear();
    return true;
}

void LanPeer::leave()
{
    if (m_socket && m_socket->state() == QAbstractSocket::ConnectedState)
        sendMessage(makePeerLeft());

    closeSockets();

    if (m_server) {
        m_server->close();
        m_server->deleteLater();
        m_server = nullptr;
    }
    if (m_discovery) {
        m_discovery->stopBroadcasting();
        m_discovery->stopListening();
        m_discovery->deleteLater();
        m_discovery = nullptr;
    }

    m_role = Role::None;
    m_state = State::Idle;
    m_roomId.clear();
    m_roomName.clear();
    m_opponentName.clear();
    m_puzzle = Puzzle();
    emit stateChanged();
}

LanPeer::Role LanPeer::role() const { return m_role; }
LanPeer::State LanPeer::state() const { return m_state; }
bool LanPeer::isConnected() const
{
    return m_socket && m_socket->state() == QAbstractSocket::ConnectedState;
}
quint16 LanPeer::tcpPort() const { return m_tcpPort; }
QString LanPeer::roomId() const { return m_roomId; }
QString LanPeer::roomName() const { return m_roomName; }
QString LanPeer::localPlayerName() const { return m_localName; }
QString LanPeer::opponentName() const { return m_opponentName; }
Difficulty LanPeer::difficulty() const { return m_difficulty; }
const Puzzle &LanPeer::puzzle() const { return m_puzzle; }

void LanPeer::setDiscoveryEnabled(bool enabled)
{
    m_discoveryEnabled = enabled;
}

bool LanPeer::discoveryEnabled() const
{
    return m_discoveryEnabled;
}

QStringList LanPeer::localAddresses() const
{
    QStringList result;
    for (const QHostAddress &address : QNetworkInterface::allAddresses()) {
        if (address.protocol() != QAbstractSocket::IPv4Protocol || address.isLoopback())
            continue;
        const QString text = address.toString();
        if (text.startsWith(QLatin1String("169.254.")))
            continue;
        result.append(text);
    }
    return result;
}

void LanPeer::choosePuzzle(Difficulty difficulty)
{
    m_difficulty = difficulty;
    m_puzzle = RandomPuzzleGenerator::generate(difficulty);
}

void LanPeer::setPuzzle(const Puzzle &puzzle)
{
    m_puzzle = puzzle;
    if (puzzle.valid)
        m_difficulty = puzzle.difficulty;
}

bool LanPeer::beginRace(int countdownMs)
{
    if (m_role != Role::Host || !isConnected() || !m_puzzle.valid)
        return false;

    sendMessage(makeStart(m_puzzle, countdownMs));
    setState(State::Starting);
    emit raceStarting(m_puzzle, countdownMs);
    return true;
}

void LanPeer::reportLocalFinished(qint64 elapsedMs, int hintsUsed)
{
    if (!isConnected())
        return;
    sendMessage(makeFinish(elapsedMs, hintsUsed));
    setState(State::LocalFinished);
}

void LanPeer::reportProgress(int percent)
{
    if (m_state != State::Racing && m_state != State::Starting)
        return;
    sendMessage(makeProgress(percent));
}

void LanPeer::surrender()
{
    if (!isConnected())
        return;
    sendMessage(makeSurrender());
    setState(State::Finished);
}

void LanPeer::acceptConnection()
{
    if (!m_server)
        return;

    while (m_server->hasPendingConnections()) {
        QTcpSocket *socket = m_server->nextPendingConnection();
        if (m_socket) {
            socket->disconnectFromHost();
            socket->deleteLater();
            continue;
        }

        m_socket = socket;
        m_buffer.clear();
        connect(m_socket, &QTcpSocket::readyRead, this, &LanPeer::handleSocketReady);
        connect(m_socket, &QTcpSocket::disconnected, this, [this] {
            if (m_role == Role::None)
                return;
            const bool hadOpponent = !m_opponentName.isEmpty();
            closeSockets();
            m_opponentName.clear();
            if (hadOpponent)
                emit opponentLeft();
            if (m_role == Role::Host)
                setState(State::Lobby);
            else
                setState(State::Idle);
        });
    }
}

void LanPeer::handleSocketReady()
{
    if (!m_socket)
        return;

    m_buffer.append(m_socket->readAll());
    while (true) {
        const int newline = m_buffer.indexOf('\n');
        if (newline < 0)
            break;
        const QByteArray line = m_buffer.left(newline);
        m_buffer.remove(0, newline + 1);
        if (!line.trimmed().isEmpty())
            handleLine(line);
    }
}

void LanPeer::handleLine(const QByteArray &line)
{
    const Message message = Message::decode(line);

    switch (message.type) {
    case MessageType::Hello: {
        if (m_role != Role::Host)
            break;
        m_opponentName = playerNameOf(message).trimmed();
        if (m_opponentName.isEmpty())
            m_opponentName = QStringLiteral("对手");
        sendMessage(makeWelcome(m_roomId, m_localName, m_difficulty));
        setState(State::Lobby);
        emit opponentJoined(m_opponentName);
        break;
    }
    case MessageType::Welcome: {
        if (m_role != Role::Guest)
            break;
        m_roomId = roomIdOf(message);
        m_opponentName = hostNameOf(message).trimmed();
        if (m_opponentName.isEmpty())
            m_opponentName = QStringLiteral("对手");
        m_difficulty = difficultyOf(message);
        setState(State::Lobby);
        emit joined();
        break;
    }
    case MessageType::Start: {
        if (m_role != Role::Guest)
            break;
        const Puzzle puzzle = puzzleOf(message);
        if (!puzzle.valid) {
            fail(QStringLiteral("收到无法解析的关卡数据"));
            break;
        }
        m_puzzle = puzzle;
        m_difficulty = puzzle.difficulty;
        setState(State::Starting);
        emit raceStarting(puzzle, countdownOf(message));
        break;
    }
    case MessageType::Finish: {
        const qint64 elapsed = elapsedMsOf(message);
        emit opponentFinished(elapsed, hintsOf(message));
        if (m_state == State::LocalFinished)
            setState(State::Finished);
        break;
    }
    case MessageType::Progress:
        emit opponentProgress(percentOf(message));
        break;
    case MessageType::Surrender:
        emit opponentSurrendered();
        setState(State::Finished);
        break;
    case MessageType::PeerLeft:
        m_opponentName.clear();
        emit opponentLeft();
        setState(State::Idle);
        break;
    case MessageType::Announce:
    case MessageType::Unknown:
        break;
    }
}

void LanPeer::sendMessage(const Message &message)
{
    if (!m_socket || m_socket->state() != QAbstractSocket::ConnectedState)
        return;
    m_socket->write(message.encode());
    m_socket->flush();
}

void LanPeer::setState(State state)
{
    if (m_state == state)
        return;
    m_state = state;
    emit stateChanged();
}

void LanPeer::closeSockets()
{
    if (!m_socket)
        return;
    m_socket->disconnect(this);
    m_socket->abort();
    m_socket->deleteLater();
    m_socket = nullptr;
    m_buffer.clear();
}

void LanPeer::fail(const QString &message)
{
    emit failed(message);
}

}  // namespace lan
}  // namespace nonetgrid
