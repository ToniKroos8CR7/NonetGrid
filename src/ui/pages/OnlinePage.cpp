#include "ui/pages/OnlinePage.h"

#include "audio/PianoAudioEngine.h"
#include "theme/MonumentTheme.h"
#include "ui/components/MonumentButton.h"
#include "ui/components/MonumentCard.h"

#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QLayoutItem>
#include <QLineEdit>
#include <QRegularExpression>
#include <QRegularExpressionValidator>
#include <QScrollArea>
#include <QStackedLayout>
#include <QTimer>
#include <QVBoxLayout>

namespace nonetgrid {
namespace {

QLabel *makeLabel(const QString &text, const QFont &font, const QColor &color,
                  Qt::Alignment alignment = Qt::AlignCenter)
{
    auto *label = new QLabel(text);
    label->setFont(font);
    label->setAlignment(alignment);
    label->setStyleSheet(QStringLiteral("background: transparent; color: %1;").arg(color.name()));
    return label;
}

QString difficultyLabel(const QString &key)
{
    for (const DifficultyInfo &info : Puzzle::allDifficulties()) {
        if (info.key.compare(key, Qt::CaseInsensitive) == 0)
            return info.name;
    }
    return key;
}

RaceFlow::Outcome outcomeFromKey(const QString &key, const QString &winner, const QString &you)
{
    if (key == QLatin1String("win"))
        return RaceFlow::Outcome::Win;
    if (key == QLatin1String("lose"))
        return RaceFlow::Outcome::Lose;
    if (key == QLatin1String("draw"))
        return RaceFlow::Outcome::Draw;
    if (key == QLatin1String("abandoned"))
        return RaceFlow::Outcome::Abandoned;
    // Fallback for older servers that only report the winner seat.
    if (winner == QLatin1String("draw"))
        return RaceFlow::Outcome::Draw;
    if (winner.isEmpty() || winner == QLatin1String("abandoned"))
        return RaceFlow::Outcome::Abandoned;
    return winner == you ? RaceFlow::Outcome::Win : RaceFlow::Outcome::Lose;
}

RaceFlow::EndReason endReasonFromKey(const QString &key, RaceFlow::Outcome outcome)
{
    if (key == QLatin1String("surrender"))
        return outcome == RaceFlow::Outcome::Win ? RaceFlow::EndReason::OpponentSurrendered
                                                 : RaceFlow::EndReason::Surrendered;
    if (key == QLatin1String("left"))
        return outcome == RaceFlow::Outcome::Win ? RaceFlow::EndReason::OpponentLeft
                                                 : RaceFlow::EndReason::LeftByMe;
    if (key == QLatin1String("expired"))
        return RaceFlow::EndReason::Expired;
    if (key == QLatin1String("finish"))
        return RaceFlow::EndReason::Finished;
    return RaceFlow::EndReason::Finished;
}

QString formatSeconds(qint64 millis)
{
    if (millis < 0)
        return QStringLiteral("--");
    return QString::number(millis / 1000.0, 'f', 2) + QStringLiteral(" 秒");
}

}  // namespace

OnlinePage::OnlinePage(QWidget *parent)
    : QWidget(parent)
{
    const ChapterPalette pal = MonumentTheme::coverPalette();

    m_peer = new OnlinePeer(&m_profile, this);
    m_api = new OnlineApi(this);
    m_api->setBaseUrl(m_profile.apiBase());

    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(18, 14, 18, 18);
    root->setSpacing(8);

    auto *topBar = new QHBoxLayout;
    topBar->setSpacing(6);
    m_backBtn = new MonumentButton(QString(), MonumentButton::Variant::CircleStone);
    m_backBtn->setFixedSize(40, 40);
    m_backBtn->setMonumentIcon(MonumentIcon::Back);
    m_backBtn->setChapterPalette(pal);
    m_backBtn->setToolTip(QStringLiteral("返回首页"));
    topBar->addWidget(m_backBtn);
    topBar->addSpacing(4);
    topBar->addWidget(makeLabel(QStringLiteral("在线对战"),
                                MonumentTheme::uiFont(17, QFont::Medium), pal.inkPrimary,
                                Qt::AlignLeft | Qt::AlignVCenter));
    topBar->addStretch();
    auto *reconnectBtn = makeButton(QStringLiteral("重连"), MonumentButton::Variant::StoneVellum,
                                    72, 30);
    topBar->addWidget(reconnectBtn);
    connect(reconnectBtn, &MonumentButton::clicked, this, [this] {
        m_peer->disconnectFromServer();
        startConnection();
    });
    root->addLayout(topBar);

    m_stack = new QStackedLayout;
    m_lobbyStage = buildLobbyStage();
    m_createStage = buildCreateStage();
    m_joinStage = buildJoinStage();
    m_roomStage = buildRoomStage();
    m_countdownStage = buildCountdownStage();
    m_resultStage = buildResultStage();
    m_boardStage = buildLeaderboardStage();
    m_stack->addWidget(m_lobbyStage);
    m_stack->addWidget(m_createStage);
    m_stack->addWidget(m_joinStage);
    m_stack->addWidget(m_roomStage);
    m_stack->addWidget(m_countdownStage);
    m_stack->addWidget(m_resultStage);
    m_stack->addWidget(m_boardStage);
    root->addLayout(m_stack, 1);

    m_statusLabel = makeLabel(QString(), MonumentTheme::uiFont(12), pal.inkMuted);
    m_statusLabel->setWordWrap(true);
    m_statusLabel->setMinimumHeight(18);
    root->addWidget(m_statusLabel);

    m_countdownTimer = new QTimer(this);
    m_countdownTimer->setInterval(1000);
    connect(m_countdownTimer, &QTimer::timeout, this, [this] {
        --m_countdownValue;
        if (m_countdownValue <= 0) {
            m_countdownTimer->stop();
            if (m_countdownLabel)
                m_countdownLabel->setText(QStringLiteral("开始"));
            m_flow.raceStarted();
            emit playRequested(m_pendingPuzzle, m_peer->opponentName(), 0);
            return;
        }
        if (m_countdownLabel)
            m_countdownLabel->setText(QString::number(m_countdownValue));
    });

    connect(m_backBtn, &MonumentButton::clicked, this, [this] {
        if (m_stack->currentWidget() != m_lobbyStage) {
            leaveRoom();
            return;
        }
        emit backRequested();
    });

    connect(m_peer, &OnlinePeer::identified, this, [this](const QString &name, bool created) {
        if (m_nameEdit)
            m_nameEdit->setText(name);
        setStatus(created ? QStringLiteral("已创建新身份：%1").arg(name)
                          : QStringLiteral("已连接：%1").arg(name),
                  false);
        refreshRooms();
    });
    connect(m_peer, &OnlinePeer::roomsListed, this,
            [this](const QVector<OnlineRoomInfo> &rooms) { rebuildRoomList(rooms); });
    connect(m_peer, &OnlinePeer::roomCreated, this, [this](const QString &code) {
        m_flow.beginRoom(RaceFlow::Role::Host);
        m_endEmitted = false;
        updateRoomUi();
        showStage(m_roomStage);
        setStatus(QStringLiteral("房间已创建：%1，等对手加入后双方准备").arg(code), false);
    });
    connect(m_peer, &OnlinePeer::roomJoined, this, [this](const QString &hostName) {
        m_flow.beginRoom(RaceFlow::Role::Guest);
        m_endEmitted = false;
        if (m_codeEdit)
            m_codeEdit->clear();
        updateRoomUi();
        showStage(m_roomStage);
        setStatus(QStringLiteral("已加入 %1 的房间").arg(hostName), false);
    });
    connect(m_peer, &OnlinePeer::opponentJoined, this, [this](const QString &name) {
        m_flow.opponentJoined();
        updateRoomUi();
        setStatus(QStringLiteral("%1 加入了房间").arg(name), false);
    });
    connect(m_peer, &OnlinePeer::readyChanged, this, &OnlinePage::updateRoomUi);
    connect(m_peer, &OnlinePeer::opponentReady, this, [this] {
        updateRoomUi();
        setStatus(m_peer->readySent() ? QStringLiteral("双方已准备，即将开始")
                                      : QStringLiteral("对手已准备，请点击「准备」"),
                  false);
    });
    connect(m_peer, &OnlinePeer::raceStarting, this, [this](const Puzzle &puzzle, int countdownMs) {
        m_flow.countdownStarted();
        m_pendingPuzzle = puzzle;
        m_difficulty = puzzle.difficulty;
        beginCountdown(countdownMs);
    });
    connect(m_peer, &OnlinePeer::opponentFinished, this, [this](qint64 elapsedMs) {
        m_flow.remoteFinished(elapsedMs);
        emit opponentFinished(elapsedMs);
        // Losing on the opponent's clock means the server still needs a settle,
        // so close the room; either way the flow now owns the result.
        if (m_flow.isSettled() && m_flow.reason() == RaceFlow::EndReason::OpponentFirst
            && m_peer) {
            m_peer->leaveRoom();
        }
        endIfSettled();
    });

    connect(m_peer, &OnlinePeer::opponentProgress, this, [this](int percent) {
        emit opponentProgress(percent);
    });
    connect(m_peer, &OnlinePeer::raceResult, this,
            [this](const QString &winner, qint64 hostMs, qint64 guestMs, const QString &you,
                   const QString &reason, const QString &outcomeKey) {
                // The server frame is only an alignment step: if this side has
                // already settled (opponent finished / we surrendered), the
                // flow ignores it and the screen never changes underneath us.
                const bool isHost = (you == QLatin1String("host"));
                const RaceFlow::Outcome outcome = outcomeFromKey(outcomeKey, winner, you);

                m_flow.settleFromServer(outcome, endReasonFromKey(reason, outcome),
                                        isHost ? hostMs : guestMs,
                                        isHost ? guestMs : hostMs);
                endIfSettled();
            });
    connect(m_peer, &OnlinePeer::opponentSurrendered, this, [this] {
        m_flow.remoteSurrender();
        endIfSettled();
    });
    connect(m_peer, &OnlinePeer::opponentLeft, this, [this] {
        m_flow.opponentLeft();
        if (m_flow.isSettled()) {
            endIfSettled();
            return;
        }
        setStatus(QStringLiteral("对手已离开房间"), true);
        m_peer->leaveRoom();
        showStage(m_lobbyStage);
        refreshRooms();
    });
    connect(m_peer, &OnlinePeer::failed, this, [this](const QString &message) {
        setStatus(message, true);
        if (m_peer->state() == OnlinePeer::State::Idle)
            showStage(m_lobbyStage);
    });
    connect(m_peer, &OnlinePeer::stateChanged, this, [this] {
        updateRoomUi();
        if (m_peer->state() == OnlinePeer::State::Idle)
            setStatus(QStringLiteral("与服务器的连接已断开，可点「重连」"), true);
    });

    connect(m_api, &OnlineApi::leaderboardReady, this,
            [this](const QString &difficulty, const QVector<OnlineApi::Row> &rows) {
                renderLeaderboard(difficulty, rows);
            });
    connect(m_api, &OnlineApi::failed, this, [this](const QString &message) {
        setStatus(message, true);
    });

    if (m_nameEdit)
        m_nameEdit->setText(m_profile.ensureNickname());

    setStatus(QString(), false);
    showStage(m_lobbyStage);
}

OnlinePage::~OnlinePage() = default;

MonumentButton *OnlinePage::makeButton(const QString &text, MonumentButton::Variant variant,
                                       int width, int height)
{
    auto *button = new MonumentButton(text, variant);
    button->setChapterPalette(MonumentTheme::coverPalette());
    button->setFixedSize(width, height);
    m_buttons.append(button);
    return button;
}

QWidget *OnlinePage::buildLobbyStage()
{
    const ChapterPalette pal = MonumentTheme::coverPalette();

    auto *stage = new QWidget;
    auto *v = new QVBoxLayout(stage);
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(8);
    v->addStretch(1);

    const QString lineEditStyle =
        QStringLiteral("QLineEdit { background: rgba(250,247,243,0.72); border: 1px solid %1;"
                       " border-radius: 9px; padding: 6px 10px; color: %2; }")
            .arg(pal.hairline.name(), pal.inkPrimary.name());

    auto *nameRow = new QHBoxLayout;
    nameRow->setSpacing(8);
    nameRow->addWidget(makeLabel(QStringLiteral("昵称"), MonumentTheme::uiFont(12), pal.inkMuted,
                                 Qt::AlignRight | Qt::AlignVCenter));
    m_nameEdit = new QLineEdit(m_profile.ensureNickname());
    m_nameEdit->setFont(MonumentTheme::uiFont(12));
    m_nameEdit->setMaxLength(16);
    m_nameEdit->setStyleSheet(lineEditStyle);
    auto *renameBtn = makeButton(QStringLiteral("改名"), MonumentButton::Variant::StoneVellum,
                                 76, 32);
    nameRow->addWidget(m_nameEdit, 1);
    nameRow->addWidget(renameBtn);
    v->addLayout(nameRow);

    v->addSpacing(10);

    auto *cards = new QHBoxLayout;
    cards->setSpacing(12);
    cards->addStretch();

    auto *createCard = new MonumentCard;
    createCard->setFixedSize(150, 104);
    createCard->setCornerRadius(18.0);
    createCard->setChapterPalette(pal);
    createCard->setInteractive(true);
    auto *createLayout = new QVBoxLayout(createCard);
    createLayout->setContentsMargins(8, 12, 8, 12);
    createLayout->addStretch(1);
    createLayout->addWidget(makeLabel(QStringLiteral("创建房间"), MonumentTheme::uiFont(15, QFont::Medium),
                                      pal.inkPrimary));
    createLayout->addWidget(makeLabel(QStringLiteral("随机生成唯一解关卡"), MonumentTheme::uiFont(10), pal.inkMuted));
    createLayout->addStretch(1);

    auto *joinCard = new MonumentCard;
    joinCard->setFixedSize(150, 104);
    joinCard->setCornerRadius(18.0);
    joinCard->setChapterPalette(pal);
    joinCard->setInteractive(true);
    auto *joinLayout = new QVBoxLayout(joinCard);
    joinLayout->setContentsMargins(8, 12, 8, 12);
    joinLayout->addStretch(1);
    joinLayout->addWidget(makeLabel(QStringLiteral("加入房间"), MonumentTheme::uiFont(15, QFont::Medium),
                                    pal.inkPrimary));
    joinLayout->addWidget(makeLabel(QStringLiteral("输 4 位房号"), MonumentTheme::uiFont(10), pal.inkMuted));
    joinLayout->addStretch(1);

    auto *boardCard = new MonumentCard;
    boardCard->setFixedSize(150, 104);
    boardCard->setCornerRadius(18.0);
    boardCard->setChapterPalette(pal);
    boardCard->setInteractive(true);
    auto *boardLayout = new QVBoxLayout(boardCard);
    boardLayout->setContentsMargins(8, 12, 8, 12);
    boardLayout->addStretch(1);
    boardLayout->addWidget(makeLabel(QStringLiteral("战绩榜"), MonumentTheme::uiFont(15, QFont::Medium),
                                     pal.inkPrimary));
    boardLayout->addWidget(makeLabel(QStringLiteral("最快通关"), MonumentTheme::uiFont(10), pal.inkMuted));
    boardLayout->addStretch(1);

    cards->addWidget(createCard);
    cards->addWidget(joinCard);
    cards->addWidget(boardCard);
    cards->addStretch();
    v->addLayout(cards);

    v->addSpacing(10);
    auto *listHeader = new QHBoxLayout;
    listHeader->addWidget(makeLabel(QStringLiteral("公开房间"), MonumentTheme::uiFont(12),
                                    pal.inkMuted, Qt::AlignLeft));
    listHeader->addStretch();
    auto *refreshBtn = makeButton(QStringLiteral("刷新"), MonumentButton::Variant::StoneVellum, 72, 30);
    listHeader->addWidget(refreshBtn);
    v->addLayout(listHeader);

    m_roomListLabel = makeLabel(QStringLiteral("点「刷新」看看有没有人在等"), MonumentTheme::uiFont(12),
                                pal.inkPrimary, Qt::AlignLeft | Qt::AlignVCenter);
    m_roomListLabel->setWordWrap(true);
    m_roomListLabel->setMinimumHeight(20);
    v->addWidget(m_roomListLabel);

    auto *scroll = new QScrollArea;
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll->viewport()->setAutoFillBackground(false);
    scroll->setStyleSheet(QStringLiteral(
        "QScrollArea { background: transparent; border: none; }"
        "QScrollBar:vertical { background: transparent; width: 8px; }"
        "QScrollBar::handle:vertical { background: rgba(130,122,168,0.35); border-radius: 4px; min-height: 24px; }"
        "QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height: 0; }"
        "QScrollBar::add-page:vertical, QScrollBar::sub-page:vertical { background: transparent; }"));

    m_roomListContent = new QWidget;
    m_roomListContent->setAttribute(Qt::WA_TranslucentBackground, true);
    m_roomListLayout = new QVBoxLayout(m_roomListContent);
    m_roomListLayout->setContentsMargins(2, 2, 8, 2);
    m_roomListLayout->setSpacing(8);
    scroll->setWidget(m_roomListContent);
    v->addWidget(scroll, 1);

    connect(renameBtn, &MonumentButton::clicked, this, [this] {
        const QString name = m_nameEdit->text().trimmed();
        if (name.isEmpty())
            return;
        m_profile.setNickname(name);
        m_peer->rename(name);
        setStatus(QStringLiteral("昵称已改为 %1").arg(name), false);
    });
    connect(refreshBtn, &MonumentButton::clicked, this, [this] { refreshRooms(); });
    connect(createCard, &MonumentCard::clicked, this, [this] {
        PianoAudioEngine::instance().playUiClick();
        showStage(m_createStage);
    });
    connect(joinCard, &MonumentCard::clicked, this, [this] {
        PianoAudioEngine::instance().playUiClick();
        showStage(m_joinStage);
    });
    connect(boardCard, &MonumentCard::clicked, this, [this] {
        PianoAudioEngine::instance().playUiClick();
        showLeaderboard(m_boardDifficulty);
    });

    return stage;
}

QWidget *OnlinePage::buildCreateStage()
{
    const ChapterPalette pal = MonumentTheme::coverPalette();
    auto *stage = new QWidget;
    auto *v = new QVBoxLayout(stage);
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(10);
    v->addStretch(1);
    v->addWidget(makeLabel(QStringLiteral("选择难度"), MonumentTheme::serifDisplayFont(24),
                           pal.inkPrimary));
    v->addWidget(makeLabel(QStringLiteral("系统随机生成唯一解关卡，双方同一道题"), MonumentTheme::uiFont(12),
                           pal.inkMuted));
    v->addSpacing(12);

    auto *row = new QHBoxLayout;
    row->setSpacing(10);
    row->addStretch();
    for (const DifficultyInfo &info : Puzzle::allDifficulties()) {
        const QString sizeText = QStringLiteral("%1×%1").arg(info.gridSize);
        auto *button = makeButton(QStringLiteral("%1\n%2").arg(info.name, sizeText),
                                  MonumentButton::Variant::StoneVellum, 96, 52);
        button->setFontSize(12);
        connect(button, &MonumentButton::clicked, this, [this, level = info.level] {
            if (!m_peer->isConnected()) {
                setStatus(QStringLiteral("尚未连接服务器"), true);
                return;
            }
            setStatus(QStringLiteral("正在创建房间…"), false);
            m_peer->createRoom(level);
        });
        row->addWidget(button);
    }
    row->addStretch();
    v->addLayout(row);
    v->addStretch(2);
    return stage;
}

QWidget *OnlinePage::buildJoinStage()
{
    const ChapterPalette pal = MonumentTheme::coverPalette();
    auto *stage = new QWidget;
    auto *v = new QVBoxLayout(stage);
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(10);
    v->addStretch(1);
    v->addWidget(makeLabel(QStringLiteral("输入房号"), MonumentTheme::serifDisplayFont(24),
                           pal.inkPrimary));
    v->addWidget(makeLabel(QStringLiteral("4 位大写字母或数字"), MonumentTheme::uiFont(12),
                           pal.inkMuted));
    v->addSpacing(8);

    m_codeEdit = new QLineEdit;
    m_codeEdit->setMaxLength(4);
    m_codeEdit->setAlignment(Qt::AlignCenter);
    m_codeEdit->setFont(MonumentTheme::serifDisplayFont(26));
    m_codeEdit->setFixedSize(180, 56);
    m_codeEdit->setStyleSheet(
        QStringLiteral("QLineEdit { background: rgba(250,247,243,0.8); border: 1px solid %1;"
                       " border-radius: 14px; color: %2; letter-spacing: 8px; }")
            .arg(pal.hairline.name(), pal.inkPrimary.name()));
    m_codeEdit->setValidator(new QRegularExpressionValidator(
        QRegularExpression(QStringLiteral("[A-Za-z0-9]{0,4}")), m_codeEdit));
    v->addWidget(m_codeEdit, 0, Qt::AlignCenter);

    auto *joinBtn = makeButton(QStringLiteral("加入房间"), MonumentButton::Variant::PrimaryMonument,
                               180, 46);
    v->addWidget(joinBtn, 0, Qt::AlignCenter);
    v->addStretch(2);

    connect(joinBtn, &MonumentButton::clicked, this, [this] {
        const QString code = m_codeEdit->text().trimmed().toUpper();
        if (code.size() != 4) {
            setStatus(QStringLiteral("房号是 4 位"), true);
            return;
        }
        if (!m_peer->isConnected()) {
            setStatus(QStringLiteral("尚未连接服务器"), true);
            return;
        }
        setStatus(QStringLiteral("正在加入 %1…").arg(code), false);
        m_peer->joinRoom(code);
    });
    return stage;
}

QWidget *OnlinePage::buildRoomStage()
{
    const ChapterPalette pal = MonumentTheme::coverPalette();
    auto *stage = new QWidget;
    auto *v = new QVBoxLayout(stage);
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(10);
    v->addStretch(1);
    v->addWidget(makeLabel(QStringLiteral("房号"), MonumentTheme::uiFont(12), pal.inkMuted));
    m_roomCodeLabel = makeLabel(QStringLiteral("----"), MonumentTheme::serifDisplayFont(36),
                                pal.inkPrimary);
    v->addWidget(m_roomCodeLabel);
    m_roomOpponentLabel = makeLabel(QStringLiteral("等待对手…"), MonumentTheme::uiFont(14),
                                    pal.inkPrimary);
    v->addWidget(m_roomOpponentLabel);
    m_roomHintLabel = makeLabel(QStringLiteral("双方都点「准备」后开始"), MonumentTheme::uiFont(11),
                                pal.inkMuted);
    v->addWidget(m_roomHintLabel);
    v->addSpacing(12);

    m_readyBtn = makeButton(QStringLiteral("准备"), MonumentButton::Variant::PrimaryMonument, 180, 46);
    v->addWidget(m_readyBtn, 0, Qt::AlignCenter);

    auto *leaveBtn = makeButton(QStringLiteral("离开房间"), MonumentButton::Variant::StoneVellum, 128, 34);
    v->addWidget(leaveBtn, 0, Qt::AlignCenter);
    v->addStretch(2);

    connect(m_readyBtn, &MonumentButton::clicked, this, [this] {
        if (!m_peer->isConnected()) {
            setStatus(QStringLiteral("尚未连接服务器"), true);
            return;
        }
        if (m_peer->opponentName().isEmpty()) {
            setStatus(QStringLiteral("等对手进来再准备，否则房间开不了局"), true);
            return;
        }
        m_peer->setReady();
        updateRoomUi();
        setStatus(QStringLiteral("已准备，等待对手"), false);
    });
    connect(leaveBtn, &MonumentButton::clicked, this, [this] { leaveRoom(); });
    return stage;
}

QWidget *OnlinePage::buildCountdownStage()
{
    const ChapterPalette pal = MonumentTheme::coverPalette();
    auto *stage = new QWidget;
    auto *v = new QVBoxLayout(stage);
    v->setContentsMargins(0, 0, 0, 0);
    v->addStretch(1);
    v->addWidget(makeLabel(QStringLiteral("准备开始"), MonumentTheme::uiFont(13), pal.inkMuted));
    m_countdownLabel = makeLabel(QStringLiteral("3"), MonumentTheme::serifDisplayFont(64),
                                 pal.inkPrimary);
    v->addWidget(m_countdownLabel);
    v->addWidget(makeLabel(QStringLiteral("同一道题 · 先解完者胜"), MonumentTheme::uiFont(12),
                           pal.inkMuted));
    v->addStretch(2);
    return stage;
}

QWidget *OnlinePage::buildResultStage()
{
    const ChapterPalette pal = MonumentTheme::coverPalette();
    auto *stage = new QWidget;
    auto *v = new QVBoxLayout(stage);
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(8);
    v->addStretch(1);
    m_resultTitle = makeLabel(QStringLiteral("结算"), MonumentTheme::serifDisplayFont(30),
                              pal.inkPrimary);
    v->addWidget(m_resultTitle);
    m_resultDetail = makeLabel(QString(), MonumentTheme::uiFont(14), pal.inkPrimary);
    v->addWidget(m_resultDetail);
    m_resultNote = makeLabel(QString(), MonumentTheme::uiFont(11), pal.inkMuted);
    v->addWidget(m_resultNote);
    v->addSpacing(14);

    auto *backBtn = makeButton(QStringLiteral("返回大厅"), MonumentButton::Variant::PrimaryMonument,
                               180, 46);
    v->addWidget(backBtn, 0, Qt::AlignCenter);
    v->addStretch(2);

    connect(backBtn, &MonumentButton::clicked, this, [this] { leaveRoom(); });
    return stage;
}

QWidget *OnlinePage::buildLeaderboardStage()
{
    const ChapterPalette pal = MonumentTheme::coverPalette();
    auto *stage = new QWidget;
    auto *v = new QVBoxLayout(stage);
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(10);
    v->addWidget(makeLabel(QStringLiteral("战绩榜"), MonumentTheme::serifDisplayFont(24),
                           pal.inkPrimary));

    auto *row = new QHBoxLayout;
    row->setSpacing(8);
    row->addStretch();
    for (const DifficultyInfo &info : Puzzle::allDifficulties()) {
        auto *button = makeButton(info.name, MonumentButton::Variant::StoneVellum, 84, 32);
        button->setFontSize(12);
        connect(button, &MonumentButton::clicked, this, [this, key = info.key] {
            showLeaderboard(key);
        });
        row->addWidget(button);
    }
    row->addStretch();
    v->addLayout(row);

    m_boardTitle = makeLabel(QStringLiteral("最快通关"), MonumentTheme::uiFont(12), pal.inkMuted,
                             Qt::AlignLeft);
    v->addWidget(m_boardTitle);

    m_boardRows = makeLabel(QStringLiteral("加载中…"), MonumentTheme::uiFont(12), pal.inkPrimary,
                            Qt::AlignLeft | Qt::AlignTop);
    m_boardRows->setTextFormat(Qt::RichText);
    m_boardRows->setWordWrap(true);
    m_boardRows->setMinimumHeight(180);
    v->addWidget(m_boardRows, 1);

    auto *backBtn = makeButton(QStringLiteral("返回大厅"), MonumentButton::Variant::StoneVellum,
                               128, 34);
    v->addWidget(backBtn, 0, Qt::AlignCenter);

    connect(backBtn, &MonumentButton::clicked, this, [this] { showStage(m_lobbyStage); });
    return stage;
}

void OnlinePage::showStage(QWidget *stage)
{
    if (stage && m_stack)
        m_stack->setCurrentWidget(stage);
}

void OnlinePage::startConnection()
{
    m_api->setBaseUrl(m_profile.apiBase());
    setStatus(QStringLiteral("正在连接 %1 …").arg(m_profile.serverUrl()), false);
    m_peer->connectToServer();
}


void OnlinePage::refreshRooms()
{
    if (!m_peer)
        return;
    if (!m_peer->isConnected()) {
        startConnection();
        return;
    }
    m_peer->requestRooms();
}

void OnlinePage::joinCode(const QString &code)
{
    const QString trimmed = code.trimmed().toUpper();
    if (trimmed.isEmpty())
        return;
    if (!m_peer->isConnected()) {
        setStatus(QStringLiteral("尚未连接服务器"), true);
        return;
    }
    setStatus(QStringLiteral("正在加入 %1…").arg(trimmed), false);
    m_peer->joinRoom(trimmed);
}

void OnlinePage::rebuildRoomList(const QVector<OnlineRoomInfo> &rooms)
{
    if (!m_roomListLayout)
        return;

    while (QLayoutItem *item = m_roomListLayout->takeAt(0)) {
        if (QWidget *widget = item->widget())
            widget->deleteLater();
        delete item;
    }

    if (rooms.isEmpty()) {
        if (m_roomListLabel) {
            m_roomListLabel->setText(QStringLiteral("暂无公开房间，去创建一个，或稍后刷新"));
            m_roomListLabel->show();
        }
        m_roomListLayout->addStretch(1);
        return;
    }

    if (m_roomListLabel) {
        m_roomListLabel->setText(QStringLiteral("点房间即可加入（共 %1 个）").arg(rooms.size()));
        m_roomListLabel->show();
    }

    const ChapterPalette pal = MonumentTheme::coverPalette();
    for (const OnlineRoomInfo &room : rooms) {
        auto *card = new MonumentCard;
        card->setFixedHeight(58);
        card->setCornerRadius(14.0);
        card->setChapterPalette(pal);
        card->setInteractive(true);

        auto *row = new QHBoxLayout(card);
        // The card paints its panel inset by (8, 6, 8, 10); matching margins keep
        // the label and the join button optically centred inside the panel.
        row->setContentsMargins(16, 4, 16, 8);
        row->setSpacing(8);
        row->addWidget(makeLabel(QStringLiteral("%1 · %2 · %3")
                                     .arg(room.room, room.host, difficultyLabel(room.difficulty)),
                                 MonumentTheme::uiFont(12), pal.inkPrimary,
                                 Qt::AlignLeft | Qt::AlignVCenter),
                       1);

        auto *joinBtn = makeButton(QStringLiteral("加入"), MonumentButton::Variant::StoneVellum,
                                   64, 30);
        joinBtn->setFontSize(12);
        row->addWidget(joinBtn, 0, Qt::AlignVCenter);

        const QString code = room.room;
        connect(joinBtn, &MonumentButton::clicked, this, [this, code] { joinCode(code); });
        connect(card, &MonumentCard::clicked, this, [this, code] { joinCode(code); });
        m_roomListLayout->addWidget(card);
    }
    m_roomListLayout->addStretch(1);
}

void OnlinePage::updateRoomUi()
{
    if (m_roomCodeLabel)
        m_roomCodeLabel->setText(m_peer->roomCode().isEmpty() ? QStringLiteral("----")
                                                             : m_peer->roomCode());
    if (m_roomOpponentLabel) {
        const QString name = m_peer->opponentName();
        m_roomOpponentLabel->setText(
            name.isEmpty() ? QStringLiteral("等待对手…")
                           : QStringLiteral("对手：%1").arg(name));
    }
    const bool hasOpponent = !m_peer->opponentName().isEmpty();
    if (m_readyBtn) {
        if (m_peer->readySent()) {
            m_readyBtn->setText(QStringLiteral("已准备"));
            m_readyBtn->setEnabled(false);
        } else if (hasOpponent) {
            m_readyBtn->setText(QStringLiteral("准备"));
            m_readyBtn->setEnabled(true);
        } else {
            // Pressing ready in an empty room used to wedge the room: the flag
            // was already sent, so the game could never start afterwards.
            m_readyBtn->setText(QStringLiteral("等待对手"));
            m_readyBtn->setEnabled(false);
        }
    }
    if (m_roomHintLabel) {
        if (!hasOpponent)
            m_roomHintLabel->setText(QStringLiteral("把房号发给朋友，对手加入后才能准备"));
        else if (m_peer->isOpponentReady())
            m_roomHintLabel->setText(QStringLiteral("对手已准备，等你点准备"));
        else
            m_roomHintLabel->setText(QStringLiteral("双方都准备后自动开局"));
    }
}

void OnlinePage::beginCountdown(int countdownMs)
{
    m_endEmitted = false;
    m_countdownValue = qMax(1, (countdownMs + 999) / 1000);
    if (m_countdownLabel)
        m_countdownLabel->setText(QString::number(m_countdownValue));
    showStage(m_countdownStage);
    m_countdownTimer->start();
}

void OnlinePage::stopCountdown()
{
    if (m_countdownTimer)
        m_countdownTimer->stop();
}

void OnlinePage::handleLocalFinished(qint64 elapsedMs, int hintsUsed)
{
    if (m_flow.isSettled())
        return;
    m_peer->reportFinished(elapsedMs, hintsUsed);
    m_flow.localFinished(elapsedMs);
    if (m_flow.isSettled())
        endIfSettled();
    else
        setStatus(QStringLiteral("已完成，等待对手…"), false);
}

void OnlinePage::handleLocalProgress(int percent)
{
    if (m_peer && m_peer->state() == OnlinePeer::State::Racing)
        m_peer->reportProgress(percent);
}

void OnlinePage::handleGameBackRequested()
{
    m_flow.reset();
    m_endEmitted = false;
    leaveRoom();
}

void OnlinePage::handleLocalSurrender()
{
    if (m_flow.isSettled())
        return;
    m_peer->surrender();
    m_peer->leaveRoom();
    m_flow.localSurrender();
    endIfSettled();
}

void OnlinePage::endIfSettled()
{
    if (!m_flow.isSettled())
        return;
    renderResult();
    if (m_endEmitted)
        return;
    m_endEmitted = true;
    emit raceFinished();
}

void OnlinePage::renderResult()
{
    if (!m_resultTitle || !m_resultDetail || !m_resultNote)
        return;

    // The flow is the only source of truth for the outcome; the page just
    // renders its codes. No race chatter may survive on the status line.
    setStatus(QString(), false);

    const ChapterPalette pal = MonumentTheme::coverPalette();
    m_resultTitle->setText(RaceFlow::titleText(m_flow.outcome()));

    const QString mine = m_flow.localMs() >= 0 ? formatSeconds(m_flow.localMs())
                                               : QStringLiteral("--");
    const QString theirs = m_flow.remoteMs() >= 0 ? formatSeconds(m_flow.remoteMs())
                                                 : QStringLiteral("--");
    m_resultDetail->setText(QStringLiteral("你 %1  ·  %2 %3")
                                .arg(mine, m_peer->opponentName(), theirs));
    m_resultDetail->setStyleSheet(
        QStringLiteral("background: transparent; color: %1;").arg(pal.inkPrimary.name()));

    m_resultNote->setText(RaceFlow::noteText(m_flow.outcome(), m_flow.reason()));
    showStage(m_resultStage);
}

void OnlinePage::leaveRoom()
{
    setStatus(QString(), false);
    stopCountdown();
    if (m_peer)
        m_peer->leaveRoom();
    m_flow.reset();
    m_endEmitted = false;
    m_pendingPuzzle = Puzzle();
    if (m_codeEdit)
        m_codeEdit->clear();
    showStage(m_lobbyStage);
    refreshRooms();
}

void OnlinePage::setStatus(const QString &text, bool isError)
{
    if (!m_statusLabel)
        return;
    const ChapterPalette pal = MonumentTheme::coverPalette();
    const QColor color = isError ? QColor(168, 92, 84) : pal.inkMuted;
    m_statusLabel->setText(text);
    m_statusLabel->setStyleSheet(
        QStringLiteral("background: transparent; color: %1;").arg(color.name()));
}

void OnlinePage::showLeaderboard(const QString &difficulty)
{
    m_boardDifficulty = difficulty;
    if (m_boardTitle)
        m_boardTitle->setText(QStringLiteral("%1 · 最快通关").arg(difficultyLabel(difficulty)));
    if (m_boardRows)
        m_boardRows->setText(QStringLiteral("加载中…"));
    showStage(m_boardStage);
    m_api->fetchLeaderboard(difficulty);
}

void OnlinePage::renderLeaderboard(const QString &difficulty,
                                   const QVector<OnlineApi::Row> &rows)
{
    if (!m_boardRows)
        return;
    if (difficulty != m_boardDifficulty)
        return;

    if (rows.isEmpty()) {
        m_boardRows->setText(QStringLiteral("还没有人上榜，去赢下第一局吧。"));
        return;
    }

    QStringList lines;
    for (const OnlineApi::Row &row : rows) {
        // Only the historical best run is meaningful here; games/wins are not
        // part of this board and are deliberately not shown.
        lines << QStringLiteral("%1. <b>%2</b> — %3")
                     .arg(row.rank)
                     .arg(row.name.toHtmlEscaped())
                     .arg(formatSeconds(row.bestMs));
    }
    m_boardRows->setText(lines.join(QStringLiteral("<br/>")));
}

void OnlinePage::resetToLobby()
{
    stopCountdown();
    m_flow.reset();
    m_endEmitted = false;
    m_pendingPuzzle = Puzzle();
    if (m_peer)
        m_peer->leaveRoom();
    if (m_nameEdit)
        m_nameEdit->setText(m_profile.ensureNickname());
    showStage(m_lobbyStage);
    if (m_peer && m_peer->state() == OnlinePeer::State::Idle)
        startConnection();
    else
        refreshRooms();
}

void OnlinePage::setAnimationsEnabled(bool enabled)
{
    for (MonumentButton *button : m_buttons) {
        if (button)
            button->setAnimationsEnabled(enabled);
    }
    if (m_backBtn)
        m_backBtn->setAnimationsEnabled(enabled);
}

}  // namespace nonetgrid
