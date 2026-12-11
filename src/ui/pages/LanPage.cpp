#include "ui/pages/LanPage.h"

#include "audio/PianoAudioEngine.h"
#include "net/LanDiscovery.h"
#include "theme/MonumentTheme.h"
#include "ui/components/MonumentButton.h"
#include "ui/components/MonumentCard.h"

#include <QHostAddress>
#include <QHostInfo>
#include <QHBoxLayout>
#include <QLabel>
#include <QLayoutItem>
#include <QLineEdit>
#include <QScrollArea>
#include <QStackedLayout>
#include <QTimer>
#include <QVBoxLayout>

namespace nonetgrid {

using lan::LanDiscovery;
using lan::LanPeer;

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

}  // namespace

LanPage::LanPage(QWidget *parent)
    : QWidget(parent)
{
    const ChapterPalette pal = MonumentTheme::coverPalette();

    m_peer = new LanPeer(this);
    m_scan = new LanDiscovery(this);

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
    topBar->addWidget(makeLabel(QStringLiteral("局域网对战"),
                                MonumentTheme::uiFont(17, QFont::Medium), pal.inkPrimary,
                                Qt::AlignLeft | Qt::AlignVCenter));
    topBar->addStretch();
    root->addLayout(topBar);

    m_stack = new QStackedLayout;
    m_lobbyStage = buildLobbyStage();
    m_hostStage = buildHostSetupStage();
    m_joinStage = buildJoinStage();
    m_roomStage = buildRoomStage();
    m_countdownStage = buildCountdownStage();
    m_resultStage = buildResultStage();
    m_stack->addWidget(m_lobbyStage);
    m_stack->addWidget(m_hostStage);
    m_stack->addWidget(m_joinStage);
    m_stack->addWidget(m_roomStage);
    m_stack->addWidget(m_countdownStage);
    m_stack->addWidget(m_resultStage);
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
            emit playRequested(m_pendingPuzzle, m_peer->opponentName(), 0);
            return;
        }
        if (m_countdownLabel)
            m_countdownLabel->setText(QString::number(m_countdownValue));
    });

    connect(m_backBtn, &MonumentButton::clicked, this, [this] {
        if (m_stack->currentWidget() != m_lobbyStage) {
            leaveRoom();
            showStage(m_lobbyStage);
            return;
        }
        emit backRequested();
    });

    connect(m_peer, &LanPeer::joined, this, [this] {
        m_role = Role::Guest;
        m_scan->stopListening();
        if (m_ipEdit)
            m_ipEdit->clear();
        showRoomStage();
        setStatus(QStringLiteral("已加入房间"), false);
    });
    connect(m_peer, &LanPeer::opponentJoined, this, [this](const QString &) {
        updateRoomUi();
        setStatus(QStringLiteral("对手已加入，房主可以开始对战"), false);
    });
    connect(m_peer, &LanPeer::raceStarting, this, [this](const Puzzle &puzzle, int countdownMs) {
        m_pendingPuzzle = puzzle;
        m_difficulty = puzzle.difficulty;
        beginCountdown(countdownMs);
    });
    connect(m_peer, &LanPeer::opponentFinished, this, [this](qint64 elapsedMs, int) {
        m_remoteFinished = true;
        m_remoteMs = elapsedMs;
        emit opponentFinished(elapsedMs);
        if (m_localFinished)
            finishRace();
    });
    connect(m_peer, &LanPeer::opponentSurrendered, this, [this] {
        if (m_resultShown)
            return;
        m_remoteFinished = true;
        m_remoteMs = -1;
        showResult(Outcome::Win, QStringLiteral("对手投降"));
        emit raceFinished();
    });
    connect(m_peer, &LanPeer::opponentLeft, this, [this] {
        m_opponentGone = true;
        if (m_localFinished) {
            finishRace();
            return;
        }
        setStatus(QStringLiteral("对手已离开房间"), true);
        if (m_stack->currentWidget() == m_roomStage || m_stack->currentWidget() == m_countdownStage)
            showRoomStage();
        updateRoomUi();
    });
    connect(m_peer, &LanPeer::failed, this, [this](const QString &message) {
        setStatus(message, true);
        if (m_stack->currentWidget() != m_roomStage)
            showStage(m_lobbyStage);
    });
    connect(m_peer, &LanPeer::stateChanged, this, &LanPage::updateRoomUi);

    connect(m_scan, &LanDiscovery::roomsChanged, this, &LanPage::refreshRoomList);

    setStatus(QString(), false);
    showStage(m_lobbyStage);
}

LanPage::~LanPage()
{
    if (m_peer)
        m_peer->leave();
    if (m_scan)
        m_scan->stopListening();
}

QWidget *LanPage::buildLobbyStage()
{
    const ChapterPalette pal = MonumentTheme::coverPalette();

    auto *stage = new QWidget;
    auto *v = new QVBoxLayout(stage);
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(10);
    v->addStretch(1);
    v->addWidget(makeLabel(QStringLiteral("1 v 1 竞速"),
                           MonumentTheme::serifDisplayFont(26), pal.inkPrimary));
    v->addWidget(makeLabel(QStringLiteral("同一局域网 · 同一道题 · 先完成者胜"),
                           MonumentTheme::uiFont(13), pal.inkMuted));
    v->addSpacing(14);

    auto *row = new QHBoxLayout;
    row->setSpacing(14);
    row->addStretch();

    auto *hostCard = new MonumentCard;
    hostCard->setFixedSize(184, 132);
    hostCard->setCornerRadius(20.0);
    hostCard->setChapterPalette(pal);
    hostCard->setInteractive(true);
    auto *hostLayout = new QVBoxLayout(hostCard);
    hostLayout->setContentsMargins(10, 14, 10, 14);
    hostLayout->addStretch(1);
    hostLayout->addWidget(makeLabel(QStringLiteral("创建房间"),
                                    MonumentTheme::uiFont(16, QFont::Medium), pal.inkPrimary));
    hostLayout->addWidget(makeLabel(QStringLiteral("选难度并等待对手"),
                                    MonumentTheme::uiFont(11), pal.inkMuted));
    hostLayout->addStretch(1);
    connect(hostCard, &MonumentCard::clicked, this, [this] {
        PianoAudioEngine::instance().playUiClick();
        showStage(m_hostStage);
    });

    auto *joinCard = new MonumentCard;
    joinCard->setFixedSize(184, 132);
    joinCard->setCornerRadius(20.0);
    joinCard->setChapterPalette(pal);
    joinCard->setInteractive(true);
    auto *joinLayout = new QVBoxLayout(joinCard);
    joinLayout->setContentsMargins(10, 14, 10, 14);
    joinLayout->addStretch(1);
    joinLayout->addWidget(makeLabel(QStringLiteral("加入房间"),
                                    MonumentTheme::uiFont(16, QFont::Medium), pal.inkPrimary));
    joinLayout->addWidget(makeLabel(QStringLiteral("扫描局域网或输入 IP"),
                                    MonumentTheme::uiFont(11), pal.inkMuted));
    joinLayout->addStretch(1);
    connect(joinCard, &MonumentCard::clicked, this, [this] {
        PianoAudioEngine::instance().playUiClick();
        enterJoinStage();
    });

    row->addWidget(hostCard);
    row->addWidget(joinCard);
    row->addStretch();
    v->addLayout(row);
    v->addStretch(1);
    return stage;
}

QWidget *LanPage::buildHostSetupStage()
{
    const ChapterPalette pal = MonumentTheme::coverPalette();

    auto *stage = new QWidget;
    auto *v = new QVBoxLayout(stage);
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(10);
    v->addStretch(1);
    v->addWidget(makeLabel(QStringLiteral("选择对局难度"),
                           MonumentTheme::serifDisplayFont(23), pal.inkPrimary));
    v->addWidget(makeLabel(QStringLiteral("房主决定棋盘大小，双方同一道题"),
                           MonumentTheme::uiFont(12), pal.inkMuted));
    v->addSpacing(10);

    auto *cards = new QHBoxLayout;
    cards->setSpacing(10);
    cards->addStretch();
    for (const DifficultyInfo &info : Puzzle::allDifficulties()) {
        const ChapterPalette cardPal = MonumentTheme::paletteFor(info.level);
        auto *card = new MonumentCard;
        card->setFixedSize(112, 146);
        card->setCornerRadius(18.0);
        card->setChapterPalette(cardPal);
        card->setInteractive(true);
        auto *layout = new QVBoxLayout(card);
        layout->setContentsMargins(8, 12, 8, 12);
        layout->setSpacing(2);
        layout->addStretch(1);
        layout->addWidget(makeLabel(info.chapterRoman, MonumentTheme::serifDisplayFont(19),
                                    cardPal.warmGold.darker(112)));
        layout->addWidget(makeLabel(info.name, MonumentTheme::uiFont(14, QFont::Medium),
                                    cardPal.inkPrimary));
        layout->addWidget(makeLabel(QStringLiteral("%1 × %2").arg(info.gridSize).arg(info.gridSize),
                                    MonumentTheme::tabularFont(11), cardPal.inkMuted));
        layout->addStretch(1);
        const Difficulty level = info.level;
        connect(card, &MonumentCard::clicked, this, [this, level] {
            PianoAudioEngine::instance().playUiClick();
            startHosting(level);
        });
        cards->addWidget(card);
    }
    cards->addStretch();
    v->addLayout(cards);
    v->addStretch(1);
    return stage;
}

QWidget *LanPage::buildJoinStage()
{
    const ChapterPalette pal = MonumentTheme::coverPalette();

    auto *stage = new QWidget;
    auto *v = new QVBoxLayout(stage);
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(8);

    auto *head = new QHBoxLayout;
    head->addWidget(makeLabel(QStringLiteral("加入房间"),
                              MonumentTheme::serifDisplayFont(22), pal.inkPrimary,
                              Qt::AlignLeft | Qt::AlignVCenter), 1);
    m_refreshBtn = new MonumentButton(QStringLiteral("刷新"), MonumentButton::Variant::StoneVellum);
    m_refreshBtn->setFixedSize(78, 34);
    m_refreshBtn->setFontSize(12);
    m_refreshBtn->setChapterPalette(pal);
    head->addWidget(m_refreshBtn);
    v->addLayout(head);

    m_joinHint = makeLabel(QString(), MonumentTheme::uiFont(12), pal.inkMuted,
                           Qt::AlignLeft | Qt::AlignVCenter);
    v->addWidget(m_joinHint);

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

    auto *manual = new QHBoxLayout;
    m_ipEdit = new QLineEdit;
    m_ipEdit->setPlaceholderText(QStringLiteral("手动输入房主 IP，例如 192.168.1.10"));
    m_ipEdit->setFont(MonumentTheme::uiFont(13));
    m_ipEdit->setFixedHeight(38);
    m_ipEdit->setStyleSheet(QStringLiteral(
        "QLineEdit { background: rgba(255,255,255,0.72); border: 1px solid %1;"
        " border-radius: 12px; padding: 4px 10px; color: %2; }")
                                .arg(pal.hairline.name(), pal.inkPrimary.name()));
    m_joinBtn = new MonumentButton(QStringLiteral("加入"), MonumentButton::Variant::PrimaryMonument);
    m_joinBtn->setFixedSize(96, 40);
    m_joinBtn->setFontSize(13);
    m_joinBtn->setChapterPalette(pal);
    manual->addWidget(m_ipEdit, 1);
    manual->addWidget(m_joinBtn);
    v->addLayout(manual);

    connect(m_refreshBtn, &MonumentButton::clicked, this, [this] {
        PianoAudioEngine::instance().playUiClick();
        refreshRoomList();
    });
    connect(m_joinBtn, &MonumentButton::clicked, this, [this] {
        joinAddress(m_ipEdit->text());
    });
    connect(m_ipEdit, &QLineEdit::returnPressed, this, [this] {
        joinAddress(m_ipEdit->text());
    });

    return stage;
}

QWidget *LanPage::buildRoomStage()
{
    const ChapterPalette pal = MonumentTheme::coverPalette();

    auto *stage = new QWidget;
    auto *v = new QVBoxLayout(stage);
    v->setContentsMargins(0, 0, 0, 0);
    v->addStretch(1);

    auto *card = new MonumentCard;
    card->setFixedWidth(380);
    card->setCornerRadius(24.0);
    card->setChapterPalette(pal);
    auto *cardLayout = new QVBoxLayout(card);
    cardLayout->setContentsMargins(24, 22, 24, 22);
    cardLayout->setSpacing(8);

    m_roleLabel = makeLabel(QString(), MonumentTheme::uiFont(15, QFont::Medium), pal.inkPrimary);
    m_roomInfoLabel = makeLabel(QString(), MonumentTheme::tabularFont(12), pal.inkMuted);
    m_addressLabel = makeLabel(QString(), MonumentTheme::tabularFont(11), pal.inkMuted);
    m_opponentLabel = makeLabel(QString(), MonumentTheme::uiFont(13), pal.accent);

    m_startBtn = new MonumentButton(QStringLiteral("开始对战"),
                                    MonumentButton::Variant::PrimaryMonument);
    m_startBtn->setFixedSize(200, 44);
    m_startBtn->setMonumentIcon(MonumentIcon::Play);
    m_startBtn->setChapterPalette(pal);
    m_startBtn->setEnabled(false);

    m_leaveBtn = new MonumentButton(QStringLiteral("离开房间"),
                                    MonumentButton::Variant::StoneVellum);
    m_leaveBtn->setFixedSize(120, 36);
    m_leaveBtn->setFontSize(12);
    m_leaveBtn->setChapterPalette(pal);

    cardLayout->addWidget(makeLabel(QStringLiteral("房间已就绪"),
                                    MonumentTheme::serifDisplayFont(20), pal.inkPrimary));
    cardLayout->addSpacing(4);
    cardLayout->addWidget(m_roleLabel);
    cardLayout->addWidget(m_roomInfoLabel);
    cardLayout->addWidget(m_addressLabel);
    cardLayout->addSpacing(6);
    cardLayout->addWidget(m_opponentLabel);
    cardLayout->addSpacing(8);
    cardLayout->addWidget(m_startBtn, 0, Qt::AlignCenter);
    cardLayout->addWidget(m_leaveBtn, 0, Qt::AlignCenter);

    v->addWidget(card, 0, Qt::AlignCenter);
    v->addStretch(1);

    connect(m_startBtn, &MonumentButton::clicked, this, [this] {
        if (m_role != Role::Host)
            return;
        PianoAudioEngine::instance().playPortalChord();
        m_peer->choosePuzzle(m_difficulty);
        if (!m_peer->beginRace(lan::kDefaultCountdownMs))
            setStatus(QStringLiteral("开局失败，请确认对手仍在房间"), true);
    });
    connect(m_leaveBtn, &MonumentButton::clicked, this, [this] {
        leaveRoom();
        showStage(m_lobbyStage);
    });

    return stage;
}

QWidget *LanPage::buildCountdownStage()
{
    const ChapterPalette pal = MonumentTheme::coverPalette();
    auto *stage = new QWidget;
    auto *v = new QVBoxLayout(stage);
    v->setContentsMargins(0, 0, 0, 0);
    v->addStretch(1);
    m_countdownLabel = makeLabel(QStringLiteral("3"), MonumentTheme::serifDisplayFont(84),
                                 pal.inkPrimary);
    v->addWidget(m_countdownLabel);
    v->addWidget(makeLabel(QStringLiteral("准备开始"), MonumentTheme::uiFont(14), pal.inkMuted));
    v->addStretch(1);
    return stage;
}

QWidget *LanPage::buildResultStage()
{
    const ChapterPalette pal = MonumentTheme::coverPalette();
    auto *stage = new QWidget;
    auto *v = new QVBoxLayout(stage);
    v->setContentsMargins(0, 0, 0, 0);
    v->addStretch(1);

    auto *card = new MonumentCard;
    card->setFixedWidth(380);
    card->setCornerRadius(24.0);
    card->setChapterPalette(pal);
    auto *cardLayout = new QVBoxLayout(card);
    cardLayout->setContentsMargins(24, 22, 24, 22);
    cardLayout->setSpacing(8);

    m_resultTitle = makeLabel(QString(), MonumentTheme::serifDisplayFont(30), pal.inkPrimary);
    m_resultDetail = makeLabel(QString(), MonumentTheme::tabularFont(14), pal.inkPrimary);
    m_resultDetail->setWordWrap(true);
    m_resultNote = makeLabel(QString(), MonumentTheme::uiFont(12), pal.inkMuted);
    m_resultNote->setWordWrap(true);

    m_rematchBtn = new MonumentButton(QStringLiteral("再来一局"),
                                      MonumentButton::Variant::PrimaryMonument);
    m_rematchBtn->setFixedSize(200, 44);
    m_rematchBtn->setChapterPalette(pal);

    m_resultLobbyBtn = new MonumentButton(QStringLiteral("返回大厅"),
                                          MonumentButton::Variant::StoneVellum);
    m_resultLobbyBtn->setFixedSize(140, 38);
    m_resultLobbyBtn->setFontSize(12);
    m_resultLobbyBtn->setChapterPalette(pal);

    cardLayout->addWidget(m_resultTitle);
    cardLayout->addWidget(m_resultDetail);
    cardLayout->addWidget(m_resultNote);
    cardLayout->addSpacing(6);
    cardLayout->addWidget(m_rematchBtn, 0, Qt::AlignCenter);
    cardLayout->addWidget(m_resultLobbyBtn, 0, Qt::AlignCenter);

    v->addWidget(card, 0, Qt::AlignCenter);
    v->addStretch(1);

    connect(m_rematchBtn, &MonumentButton::clicked, this, [this] {
        if (m_role != Role::Host || !m_peer->isConnected())
            return;
        PianoAudioEngine::instance().playPortalChord();
        m_peer->choosePuzzle(m_difficulty);
        if (!m_peer->beginRace(lan::kDefaultCountdownMs))
            setStatus(QStringLiteral("无法开始新对局"), true);
    });
    connect(m_resultLobbyBtn, &MonumentButton::clicked, this, [this] {
        leaveRoom();
        showStage(m_lobbyStage);
    });

    return stage;
}

void LanPage::showStage(QWidget *stage)
{
    if (!stage || !m_stack)
        return;
    m_stack->setCurrentWidget(stage);
}

void LanPage::startHosting(Difficulty difficulty)
{
    m_difficulty = difficulty;
    const QString roomName = localPlayerName() + QStringLiteral(" 的房间");
    QString error;
    if (!m_peer->host(lan::kDefaultTcpPort, localPlayerName(), roomName, difficulty, &error)) {
        setStatus(error.isEmpty() ? QStringLiteral("创建房间失败") : error, true);
        return;
    }
    m_role = Role::Host;
    m_localFinished = false;
    m_remoteFinished = false;
    m_localMs = -1;
    m_remoteMs = -1;
    m_opponentGone = false;
    showRoomStage();
    setStatus(QStringLiteral("房间已创建，等待对手加入"), false);
}

void LanPage::enterJoinStage()
{
    if (m_ipEdit)
        m_ipEdit->clear();
    QString error;
    if (!m_scan->isListening() && !m_scan->startListening(&error)) {
        setStatus(QStringLiteral("无法扫描局域网：%1").arg(error), true);
    }
    refreshRoomList();
    showStage(m_joinStage);
}

void LanPage::refreshRoomList()
{
    if (!m_roomListLayout)
        return;

    while (QLayoutItem *item = m_roomListLayout->takeAt(0)) {
        if (QWidget *widget = item->widget())
            widget->deleteLater();
        delete item;
    }

    const QList<LanDiscovery::Room> rooms = m_scan ? m_scan->rooms()
                                                   : QList<LanDiscovery::Room>();
    if (rooms.isEmpty()) {
        if (m_joinHint)
            m_joinHint->setText(QStringLiteral("正在扫描局域网房间… 也可以手动输入房主 IP"));
        auto *empty = makeLabel(QStringLiteral("暂未发现房间\n请确认双方在同一 Wi-Fi，或直接输入房主 IP"),
                                MonumentTheme::uiFont(13), MonumentTheme::coverPalette().inkMuted,
                                Qt::AlignCenter);
        empty->setWordWrap(true);
        empty->setMinimumHeight(140);
        m_roomListLayout->addWidget(empty);
        m_roomListLayout->addStretch(1);
        return;
    }

    if (m_joinHint)
        m_joinHint->setText(QStringLiteral("发现 %1 个房间").arg(rooms.size()));

    const ChapterPalette pal = MonumentTheme::coverPalette();
    for (const LanDiscovery::Room &room : rooms) {
        const ChapterPalette cardPal = MonumentTheme::paletteFor(room.difficulty);
        auto *card = new MonumentCard;
        card->setFixedHeight(70);
        card->setCornerRadius(16.0);
        card->setChapterPalette(cardPal);
        card->setInteractive(true);
        card->setAnimationsEnabled(m_animationsEnabled);

        auto *row = new QHBoxLayout(card);
        row->setContentsMargins(16, 8, 16, 8);
        auto *left = new QVBoxLayout;
        left->setSpacing(2);
        left->addWidget(makeLabel(room.hostName.isEmpty() ? QStringLiteral("未知房主") : room.hostName,
                                  MonumentTheme::uiFont(14, QFont::Medium), cardPal.inkPrimary,
                                  Qt::AlignLeft | Qt::AlignVCenter));
        left->addWidget(makeLabel(QStringLiteral("%1 · %2:%3")
                                      .arg(Puzzle::infoFor(room.difficulty).name)
                                      .arg(room.address.toString())
                                      .arg(room.port),
                                  MonumentTheme::tabularFont(11), cardPal.inkMuted,
                                  Qt::AlignLeft | Qt::AlignVCenter));
        row->addLayout(left, 1);

        const QString address = QStringLiteral("%1:%2").arg(room.address.toString()).arg(room.port);
        connect(card, &MonumentCard::clicked, this, [this, address] {
            PianoAudioEngine::instance().playUiClick();
            joinAddress(address);
        });
        m_roomListLayout->addWidget(card);
    }
    m_roomListLayout->addStretch(1);
    Q_UNUSED(pal)
}

void LanPage::joinAddress(const QString &address)
{
    const QString trimmed = address.trimmed();
    if (trimmed.isEmpty()) {
        setStatus(QStringLiteral("请输入房主 IP"), true);
        return;
    }

    QString hostPart = trimmed;
    quint16 port = lan::kDefaultTcpPort;
    const int colon = trimmed.lastIndexOf(QLatin1Char(':'));
    if (colon > 0) {
        hostPart = trimmed.left(colon);
        const int parsed = trimmed.mid(colon + 1).toInt();
        if (parsed > 0 && parsed <= 65535)
            port = static_cast<quint16>(parsed);
    }

    QHostAddress host(hostPart);
    if (host.isNull()) {
        setStatus(QStringLiteral("地址格式不正确：%1").arg(hostPart), true);
        return;
    }

    m_role = Role::Guest;
    QString error;
    if (!m_peer->join(host, port, localPlayerName(), &error)) {
        setStatus(error.isEmpty() ? QStringLiteral("加入失败") : error, true);
        return;
    }
    setStatus(QStringLiteral("正在连接 %1…").arg(trimmed), false);
}

void LanPage::showRoomStage()
{
    updateRoomUi();
    showStage(m_roomStage);
}

void LanPage::updateRoomUi()
{
    if (!m_roomStage)
        return;

    const bool isHost = (m_role == Role::Host);
    if (m_roleLabel) {
        m_roleLabel->setText(isHost ? QStringLiteral("你是房主")
                                    : (m_role == Role::Guest ? QStringLiteral("你是挑战者")
                                                             : QStringLiteral("未加入房间")));
    }
    if (m_roomInfoLabel) {
        const DifficultyInfo info = Puzzle::infoFor(m_peer->difficulty());
        m_roomInfoLabel->setText(QStringLiteral("房间 %1 · %2 · %3 × %4")
                                     .arg(m_peer->roomId().isEmpty() ? QStringLiteral("—")
                                                                     : m_peer->roomId(),
                                          info.name,
                                          QString::number(info.gridSize),
                                          QString::number(info.gridSize)));
    }
    if (m_addressLabel) {
        const QStringList addresses = m_peer->localAddresses();
        m_addressLabel->setVisible(isHost && !addresses.isEmpty());
        if (!addresses.isEmpty()) {
            m_addressLabel->setText(QStringLiteral("本机地址 %1:%2")
                                        .arg(addresses.first())
                                        .arg(m_peer->tcpPort()));
        }
    }
    if (m_opponentLabel) {
        const QString opponent = m_peer->opponentName();
        if (!opponent.isEmpty())
            m_opponentLabel->setText(QStringLiteral("对手：%1").arg(opponent));
        else
            m_opponentLabel->setText(isHost ? QStringLiteral("等待对手加入…")
                                            : QStringLiteral("等待房主开始…"));
    }
    if (m_startBtn) {
        m_startBtn->setVisible(isHost);
        m_startBtn->setEnabled(isHost && m_peer->isConnected()
                               && !m_peer->opponentName().isEmpty());
    }
}

void LanPage::beginCountdown(int countdownMs)
{
    m_localFinished = false;
    m_remoteFinished = false;
    m_localMs = -1;
    m_remoteMs = -1;
    m_opponentGone = false;
    m_resultShown = false;
    m_countdownValue = qMax(1, (countdownMs + 999) / 1000);
    if (m_countdownLabel)
        m_countdownLabel->setText(QString::number(m_countdownValue));
    showStage(m_countdownStage);
    emit paletteHint(m_difficulty);
    m_countdownTimer->start();
}

void LanPage::stopCountdown()
{
    if (m_countdownTimer)
        m_countdownTimer->stop();
}

void LanPage::handleLocalFinished(qint64 elapsedMs, int hintsUsed)
{
    if (m_localFinished)
        return;
    m_localFinished = true;
    m_localMs = elapsedMs;
    m_peer->reportLocalFinished(elapsedMs, hintsUsed);
    if (m_remoteFinished || m_opponentGone)
        finishRace();
}

void LanPage::handleGameBackRequested()
{
    leaveRoom();
    showStage(m_lobbyStage);
}

void LanPage::handleLocalSurrender()
{
    if (m_resultShown || m_localFinished)
        return;
    m_localFinished = true;
    m_localMs = -1;
    m_peer->surrender();
    showResult(Outcome::Lose, QStringLiteral("你已投降"));
    emit raceFinished();
}

void LanPage::finishRace()
{
    if (m_resultShown)
        return;
    if (!m_localFinished && !m_remoteFinished)
        return;

    Outcome outcome = Outcome::None;
    QString note;

    if (m_remoteFinished && m_localFinished && m_localMs >= 0 && m_remoteMs >= 0) {
        if (m_localMs < m_remoteMs)
            outcome = Outcome::Win;
        else if (m_localMs > m_remoteMs)
            outcome = Outcome::Lose;
        else
            outcome = Outcome::Draw;
    } else if (m_localFinished && m_opponentGone) {
        outcome = Outcome::Win;
        note = QStringLiteral("对手已离开房间");
    } else if (m_remoteFinished && !m_localFinished) {
        // Opponent solved first; the local player may still finish, but the race
        // is already decided. Wait for the local finish to show the summary.
        return;
    }

    if (outcome == Outcome::None)
        return;

    showResult(outcome, note);
    emit raceFinished();
}

void LanPage::showResult(Outcome outcome, const QString &note)
{
    const ChapterPalette pal = MonumentTheme::coverPalette();
    QString title;
    QColor color = pal.inkPrimary;
    if (outcome == Outcome::Win) {
        title = QStringLiteral("胜利");
        color = pal.warmGold.darker(108);
    } else if (outcome == Outcome::Lose) {
        title = QStringLiteral("惜败");
        color = pal.inkMuted;
    } else {
        title = QStringLiteral("平局");
    }

    if (m_resultTitle) {
        m_resultTitle->setText(title);
        m_resultTitle->setStyleSheet(QStringLiteral("background: transparent; color: %1;")
                                         .arg(color.name()));
    }
    if (m_resultDetail) {
        m_resultDetail->setText(QStringLiteral("你　%1\n对手 %2")
                                    .arg(m_localMs >= 0 ? formatSeconds(m_localMs)
                                                        : QStringLiteral("—"),
                                         m_remoteMs >= 0 ? formatSeconds(m_remoteMs)
                                                         : QStringLiteral("—")));
    }
    if (m_resultNote) {
        m_resultNote->setText(note);
        m_resultNote->setVisible(!note.isEmpty());
    }
    if (m_rematchBtn)
        m_rematchBtn->setVisible(m_role == Role::Host);
    m_resultShown = true;
    showStage(m_resultStage);
}

void LanPage::leaveRoom()
{
    stopCountdown();
    if (m_peer)
        m_peer->leave();
    if (m_scan)
        m_scan->stopListening();
    m_role = Role::None;
    m_localFinished = false;
    m_remoteFinished = false;
    m_localMs = -1;
    m_remoteMs = -1;
    m_opponentGone = false;
    m_resultShown = false;
    m_pendingPuzzle = Puzzle();
    updateRoomUi();
}

void LanPage::resetToLobby()
{
    leaveRoom();
    setStatus(QString(), false);
    showStage(m_lobbyStage);
}

void LanPage::setStatus(const QString &text, bool isError)
{
    if (!m_statusLabel)
        return;
    const QColor color = isError ? QColor(176, 96, 84) : MonumentTheme::coverPalette().inkMuted;
    m_statusLabel->setStyleSheet(QStringLiteral("background: transparent; color: %1;")
                                     .arg(color.name()));
    m_statusLabel->setText(text);
}

QString LanPage::localPlayerName() const
{
    const QString host = QHostInfo::localHostName();
    if (!host.isEmpty())
        return host.left(16);
    return QStringLiteral("玩家");
}

QString LanPage::formatSeconds(qint64 millis)
{
    const qint64 clamped = qMax<qint64>(0, millis) / 10;  // centiseconds
    const int minutes = static_cast<int>(clamped / 6000);
    const int seconds = static_cast<int>((clamped / 100) % 60);
    const int cents = static_cast<int>(clamped % 100);
    return QStringLiteral("%1:%2.%3")
        .arg(minutes, 2, 10, QLatin1Char('0'))
        .arg(seconds, 2, 10, QLatin1Char('0'))
        .arg(cents, 2, 10, QLatin1Char('0'));
}

void LanPage::setAnimationsEnabled(bool enabled)
{
    m_animationsEnabled = enabled;
}

}  // namespace nonetgrid
