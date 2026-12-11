#include "ui/pages/GamePage.h"

#include "audio/PianoAudioEngine.h"
#include "core/model/PuzzleLibrary.h"
#include "core/session/GameSession.h"
#include "core/storage/ProgressStore.h"
#include "theme/MonumentTheme.h"
#include "ui/components/BoardWidget.h"
#include "ui/components/IsometricPreview.h"
#include "ui/components/ModeSwitchWidget.h"
#include "ui/components/MonumentButton.h"
#include "ui/components/MonumentCard.h"
#include "ui/components/ProgressStrip.h"

#include <QFrame>
#include <QGraphicsOpacityEffect>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QTimer>
#include <QVBoxLayout>
#include <QVariantAnimation>

namespace nonetgrid {
namespace {

QFrame *hairlineSep()
{
    auto *sep = new QFrame;
    sep->setFixedSize(1, 24);
    sep->setStyleSheet(QStringLiteral("background: rgba(130, 122, 168, 0.24); border: none;"));
    return sep;
}

}  // namespace

GamePage::GamePage(GameSession *session, ProgressStore *progressStore, QWidget *parent)
    : QWidget(parent), m_session(session), m_progressStore(progressStore)
{
    setFocusPolicy(Qt::StrongFocus);

    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(18, 14, 18, 18);
    root->setSpacing(6);

    // Clean, focused top header
    auto *topBar = new QHBoxLayout;
    topBar->setSpacing(6);

    m_backBtn = new MonumentButton(QString(), MonumentButton::Variant::CircleStone);
    m_backBtn->setFixedSize(40, 40);
    m_backBtn->setMonumentIcon(MonumentIcon::Back);

    auto *leftPad = new QWidget;
    leftPad->setFixedSize(40, 40);

    auto *centerTitle = new QVBoxLayout;
    centerTitle->setSpacing(1);
    m_titleLabel = new QLabel;
    m_titleLabel->setAlignment(Qt::AlignCenter);
    m_titleLabel->setFont(MonumentTheme::uiFont(17, QFont::Medium));

    m_timeLabel = new QLabel(QStringLiteral("00:00"));
    m_timeLabel->setAlignment(Qt::AlignCenter);
    m_timeLabel->setFont(MonumentTheme::tabularFont(12, QFont::Normal));

    m_opponentLabel = new QLabel;
    m_opponentLabel->setAlignment(Qt::AlignCenter);
    m_opponentLabel->setFont(MonumentTheme::uiFont(11));
    m_opponentLabel->hide();

    centerTitle->addWidget(m_titleLabel);
    centerTitle->addWidget(m_timeLabel);
    centerTitle->addWidget(m_opponentLabel);

    m_rulesBtn = new MonumentButton(QString(), MonumentButton::Variant::CircleStone);
    m_rulesBtn->setFixedSize(38, 38);
    m_rulesBtn->setMonumentIcon(MonumentIcon::Book);
    m_rulesBtn->setToolTip(QStringLiteral("玩法"));

    m_settingsBtn = new MonumentButton(QString(), MonumentButton::Variant::CircleStone);
    m_settingsBtn->setFixedSize(38, 38);
    m_settingsBtn->setMonumentIcon(MonumentIcon::Gear);
    m_settingsBtn->setToolTip(QStringLiteral("设置"));

    topBar->addWidget(m_backBtn);
    topBar->addWidget(leftPad);
    topBar->addStretch();
    topBar->addLayout(centerTitle);
    topBar->addStretch();
    topBar->addWidget(m_rulesBtn);
    topBar->addWidget(m_settingsBtn);
    root->addLayout(topBar);

    // Center square Nonogram board (takes maximum available space!)
    m_board = new BoardWidget(m_session);
    root->addWidget(m_board, 1);

    // Cell-accurate progress: correctly filled target cells / all target cells.
    m_progressStrip = new ProgressStrip;
    root->addWidget(m_progressStrip, 0);

    // Unified precision toolbar with sliding dual-mode switch & Lantern hint
    m_dockCard = new MonumentCard;
    m_dockCard->setCornerRadius(24.0);
    m_dockCard->setOpacityScale(1.0);
    m_dockCard->setFixedHeight(68);
    auto *dockLayout = new QHBoxLayout(m_dockCard);
    dockLayout->setContentsMargins(18, 10, 18, 10);
    dockLayout->setSpacing(6);

    m_undoButton = new MonumentButton(QStringLiteral("撤销"), MonumentButton::Variant::ToolbarItem);
    m_undoButton->setFixedSize(48, 46);
    m_undoButton->setMonumentIcon(MonumentIcon::Undo);
    m_undoButton->setToolTip(QStringLiteral("撤销 (Ctrl+Z)"));

    m_redoButton = new MonumentButton(QStringLiteral("重做"), MonumentButton::Variant::ToolbarItem);
    m_redoButton->setFixedSize(48, 46);
    m_redoButton->setMonumentIcon(MonumentIcon::Redo);
    m_redoButton->setToolTip(QStringLiteral("重做 (Ctrl+Y)"));

    m_modeSwitch = new ModeSwitchWidget;

    m_hintButton = new MonumentButton(QStringLiteral("提示"), MonumentButton::Variant::ToolbarItem);
    m_hintButton->setFixedSize(48, 46);
    m_hintButton->setMonumentIcon(MonumentIcon::Lantern);
    m_hintButton->setToolTip(QStringLiteral("提示 (H)"));

    m_resetButton = new MonumentButton(QStringLiteral("重置"), MonumentButton::Variant::ToolbarItem);
    m_resetButton->setFixedSize(48, 46);
    m_resetButton->setMonumentIcon(MonumentIcon::Reset);
    m_resetButton->setToolTip(QStringLiteral("重置 (R)"));

    m_surrenderBtn = new MonumentButton(QStringLiteral("投降"),
                                        MonumentButton::Variant::ToolbarItem);
    m_surrenderBtn->setFixedSize(48, 46);
    m_surrenderBtn->setMonumentIcon(MonumentIcon::Close);
    m_surrenderBtn->setToolTip(QStringLiteral("认输并结束本局"));
    m_surrenderBtn->hide();

    dockLayout->addWidget(m_undoButton);
    dockLayout->addWidget(m_redoButton);
    dockLayout->addWidget(hairlineSep());
    dockLayout->addWidget(m_modeSwitch);
    dockLayout->addWidget(hairlineSep());
    dockLayout->addWidget(m_hintButton);
    dockLayout->addWidget(m_resetButton);
    dockLayout->addWidget(m_surrenderBtn);
    root->addWidget(m_dockCard, 0, Qt::AlignCenter);

    // Victory Monument Overlay ("图案成为纪念碑")
    m_victoryOverlay = new QWidget(this);
    m_victoryOverlay->setStyleSheet(QStringLiteral("background: rgba(250, 247, 243, 198);"));
    m_victoryOpacity = new QGraphicsOpacityEffect(m_victoryOverlay);
    m_victoryOpacity->setOpacity(0.0);
    m_victoryOverlay->setGraphicsEffect(m_victoryOpacity);

    auto *overlayLayout = new QVBoxLayout(m_victoryOverlay);
    overlayLayout->setContentsMargins(28, 28, 28, 28);

    m_victoryCard = new MonumentCard;
    m_victoryCard->setCornerRadius(26.0);
    m_victoryCard->setOpacityScale(1.12);
    m_victoryCard->setFixedWidth(346);
    auto *vcLayout = new QVBoxLayout(m_victoryCard);
    vcLayout->setContentsMargins(26, 24, 26, 24);
    vcLayout->setSpacing(10);

    m_victoryPreview = new IsometricPreview;
    m_victoryPreview->setFixedSize(236, 190);
    m_victoryPreview->setRevealed(true);
    m_victoryPreview->setIsometricMonument(true);

    m_victoryTitle = new QLabel;
    m_victoryTitle->setAlignment(Qt::AlignCenter);
    m_victoryTitle->setFont(MonumentTheme::uiFont(21, QFont::Medium));

    m_victoryTime = new QLabel;
    m_victoryTime->setAlignment(Qt::AlignCenter);
    m_victoryTime->setFont(MonumentTheme::tabularFont(14, QFont::DemiBold));

    m_nextButton = new MonumentButton(QStringLiteral("下一关"),
                                      MonumentButton::Variant::PrimaryMonument);
    m_nextButton->setMonumentIcon(MonumentIcon::Play);
    m_nextButton->setFixedSize(232, 46);

    auto *subRow = new QHBoxLayout;
    subRow->setSpacing(10);
    m_againButton = new MonumentButton(QStringLiteral("重玩"),
                                       MonumentButton::Variant::StoneVellum);
    m_againButton->setFixedSize(111, 40);

    m_chooseButton = new MonumentButton(QStringLiteral("返回"),
                                        MonumentButton::Variant::StoneVellum);
    m_chooseButton->setFixedSize(111, 40);

    subRow->addStretch();
    subRow->addWidget(m_againButton);
    subRow->addWidget(m_chooseButton);
    subRow->addStretch();

    vcLayout->addWidget(m_victoryPreview, 0, Qt::AlignCenter);
    vcLayout->addWidget(m_victoryTitle);
    vcLayout->addWidget(m_victoryTime);
    vcLayout->addSpacing(6);
    vcLayout->addWidget(m_nextButton, 0, Qt::AlignCenter);
    vcLayout->addLayout(subRow);

    overlayLayout->addStretch();
    overlayLayout->addWidget(m_victoryCard, 0, Qt::AlignCenter);
    overlayLayout->addStretch();
    m_victoryOverlay->hide();

    // Mid-race confirmation: leaving or surrendering both cost the game.
    m_confirmOverlay = new QWidget(this);
    m_confirmOverlay->setStyleSheet(QStringLiteral("background: rgba(250, 247, 243, 214);"));
    auto *confirmLayout = new QVBoxLayout(m_confirmOverlay);
    confirmLayout->setContentsMargins(28, 28, 28, 28);

    auto *confirmCard = new MonumentCard;
    confirmCard->setCornerRadius(24.0);
    confirmCard->setFixedWidth(336);
    auto *confirmCardLayout = new QVBoxLayout(confirmCard);
    confirmCardLayout->setContentsMargins(24, 22, 24, 22);
    confirmCardLayout->setSpacing(8);

    m_confirmTitle = new QLabel;
    m_confirmTitle->setAlignment(Qt::AlignCenter);
    m_confirmTitle->setFont(MonumentTheme::uiFont(18, QFont::Medium));

    m_confirmDetail = new QLabel;
    m_confirmDetail->setAlignment(Qt::AlignCenter);
    m_confirmDetail->setWordWrap(true);
    m_confirmDetail->setFont(MonumentTheme::uiFont(12));

    auto *confirmRow = new QHBoxLayout;
    confirmRow->setSpacing(10);
    m_confirmStayBtn = new MonumentButton(QStringLiteral("继续对战"),
                                          MonumentButton::Variant::StoneVellum);
    m_confirmStayBtn->setFixedSize(128, 38);
    m_confirmStayBtn->setFontSize(13);
    m_confirmLeaveBtn = new MonumentButton(QStringLiteral("确认离开"),
                                           MonumentButton::Variant::PrimaryMonument);
    m_confirmLeaveBtn->setFixedSize(128, 38);
    m_confirmLeaveBtn->setFontSize(13);
    confirmRow->addStretch();
    confirmRow->addWidget(m_confirmStayBtn);
    confirmRow->addWidget(m_confirmLeaveBtn);
    confirmRow->addStretch();

    confirmCardLayout->addWidget(m_confirmTitle);
    confirmCardLayout->addWidget(m_confirmDetail);
    confirmCardLayout->addSpacing(4);
    confirmCardLayout->addLayout(confirmRow);

    confirmLayout->addStretch();
    confirmLayout->addWidget(confirmCard, 0, Qt::AlignCenter);
    confirmLayout->addStretch();
    m_confirmOverlay->hide();

    // Victory choreography timers & animations (~3.2s unhurried ceremony with cube-by-cube 3D rise)
    m_victoryHoldTimer = new QTimer(this);
    m_victoryHoldTimer->setSingleShot(true);
    m_victoryHoldTimer->setInterval(360);

    m_clueFadeAnim = new QVariantAnimation(this);
    m_clueFadeAnim->setDuration(420);
    m_clueFadeAnim->setStartValue(1.0);
    m_clueFadeAnim->setEndValue(0.0);
    m_clueFadeAnim->setEasingCurve(QEasingCurve::OutCubic);
    connect(m_clueFadeAnim, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) {
        m_board->setClueOpacity(v.toDouble());
    });

    m_victoryCardFadeAnim = new QVariantAnimation(this);
    m_victoryCardFadeAnim->setDuration(480);
    m_victoryCardFadeAnim->setStartValue(0.0);
    m_victoryCardFadeAnim->setEndValue(1.0);
    m_victoryCardFadeAnim->setEasingCurve(QEasingCurve::OutCubic);
    connect(m_victoryCardFadeAnim, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) {
        const qreal t = v.toDouble();
        m_victoryOpacity->setOpacity(t);
        m_victoryCard->setContentsMargins(0, static_cast<int>((1.0 - t) * 14.0), 0, 0);
    });

    m_monumentRevealAnim = new QVariantAnimation(this);
    m_monumentRevealAnim->setDuration(3000);
    m_monumentRevealAnim->setStartValue(0.0);
    m_monumentRevealAnim->setEndValue(1.0);
    m_monumentRevealAnim->setEasingCurve(QEasingCurve::Linear);
    connect(m_monumentRevealAnim, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) {
        m_victoryPreview->setElevationProgress(v.toDouble());
    });

    connect(m_victoryHoldTimer, &QTimer::timeout, this, [this] {
        if (!m_session || !m_session->isSolved())
            return;
        m_clueFadeAnim->start();
    });
    connect(m_clueFadeAnim, &QVariantAnimation::finished, this, [this] {
        if (!m_session || !m_session->isSolved())
            return;
        showVictoryStage(false);
    });

    // Elapsed clock
    m_timer = new QTimer(this);
    m_timer->setInterval(1000);
    connect(m_timer, &QTimer::timeout, this, [this] {
        ++m_seconds;
        m_timeLabel->setText(MonumentTheme::formatDuration(m_seconds));
        if (m_seconds % 5 == 0)
            saveProgress();
    });

    // Wiring
    connect(m_backBtn, &MonumentButton::clicked, this, [this] { requestLeave(); });
    connect(m_confirmStayBtn, &MonumentButton::clicked, this, [this] { hideConfirm(); });
    connect(m_confirmLeaveBtn, &MonumentButton::clicked, this, [this] {
        const bool surrender = m_confirmSurrender;
        hideConfirm();
        if (surrender) {
            emit versusSurrendered();
            return;
        }
        stopVictoryChoreography();
        m_timer->stop();
        emit backRequested();
    });
    connect(m_surrenderBtn, &MonumentButton::clicked, this, [this] {
        if (!m_versus || m_session->isSolved())
            return;
        PianoAudioEngine::instance().playUiClick();
        showConfirm(true);
    });
    connect(m_chooseButton, &MonumentButton::clicked, this, [this] {
        saveProgress();
        stopVictoryChoreography();
        m_timer->stop();
        emit backRequested();
    });
    connect(m_rulesBtn, &MonumentButton::clicked, this, &GamePage::rulesRequested);
    connect(m_settingsBtn, &MonumentButton::clicked, this, &GamePage::settingsRequested);

    m_undoButton->setClickSoundEnabled(false);
    m_redoButton->setClickSoundEnabled(false);
    m_hintButton->setClickSoundEnabled(false);

    connect(m_undoButton, &MonumentButton::clicked, this, [this] {
        if (m_session->canUndo()) {
            m_session->undo();
            PianoAudioEngine::instance().playUndo();
        }
    });
    connect(m_redoButton, &MonumentButton::clicked, this, [this] {
        if (m_session->canRedo()) {
            m_session->redo();
            PianoAudioEngine::instance().playRedo();
        }
    });
    connect(m_hintButton, &MonumentButton::clicked, this, [this] {
        if (m_versus)
            return;
        const QPoint hinted = m_session->applyHint();
        if (hinted.x() >= 0 && hinted.y() >= 0) {
            m_hintButton->triggerWarmEcho();
            if (!m_session->isSolved())
                PianoAudioEngine::instance().playHintChime();
        }
    });
    connect(m_resetButton, &MonumentButton::clicked, this, &GamePage::resetCurrentPuzzle);
    connect(m_againButton, &MonumentButton::clicked, this, [this] {
        startPuzzle(m_session->puzzle());
    });
    connect(m_nextButton, &MonumentButton::clicked, this, &GamePage::startNextPuzzle);

    connect(m_modeSwitch, &ModeSwitchWidget::modeChanged, this, [this](bool crossMode) {
        m_board->setCrossMode(crossMode);
    });

    connect(m_session, &GameSession::boardChanged, this, &GamePage::updateHud);
    connect(m_session, &GameSession::historyChanged, this, &GamePage::updateHud);
    connect(m_session, &GameSession::historyChanged, this, &GamePage::saveProgress);
    connect(m_session, &GameSession::puzzleSolved, this, &GamePage::handleSolved);

    applySettings();
}

void GamePage::startPuzzle(const Puzzle &puzzle)
{
    m_versus = false;
    m_opponentName.clear();
    if (m_opponentLabel)
        m_opponentLabel->hide();
    if (m_chooseButton)
        m_chooseButton->setText(QStringLiteral("返回"));
    startPuzzleInternal(puzzle, true);
}

void GamePage::startVersusPuzzle(const Puzzle &puzzle, const QString &opponentName)
{
    m_versus = true;
    m_opponentName = opponentName;
    if (m_opponentLabel) {
        m_opponentLabel->setText(QStringLiteral("对阵 %1 · 对手解题中…").arg(opponentName));
        m_opponentLabel->show();
    }
    startPuzzleInternal(puzzle, false);
    m_versusClock.start();
}

void GamePage::setVersusOpponentProgress(int percent)
{
    if (!m_versus)
        return;
    m_opponentProgress = qBound(0, percent, 100);
    if (m_progressStrip)
        m_progressStrip->setPercent(m_opponentProgress, QStringLiteral("对手"));
}

void GamePage::setVersusOpponentFinished(qint64 elapsedMs)
{
    if (!m_versus || !m_opponentLabel)
        return;
    m_opponentLabel->setText(QStringLiteral("对阵 %1 · 对手已完成 %2")
                                 .arg(m_opponentName,
                                      MonumentTheme::formatDuration(
                                          static_cast<int>(qMax<qint64>(0, elapsedMs) / 1000))));
}

void GamePage::startPuzzleInternal(const Puzzle &puzzle, bool resumeProgress)
{
    if (resumeProgress)
        saveProgress();
    stopVictoryChoreography();
    m_timer->stop();
    m_board->setClueOpacity(1.0);

    const InProgressRecord saved = (resumeProgress && m_progressStore)
                                       ? m_progressStore->inProgressFor(puzzle)
                                       : InProgressRecord{};
    m_seconds = saved.valid ? saved.seconds : 0;
    m_timeLabel->setText(MonumentTheme::formatDuration(m_seconds));

    const ChapterPalette pal = MonumentTheme::paletteFor(puzzle.difficulty);

    m_titleLabel->setText(puzzle.title);
    m_titleLabel->setStyleSheet(QStringLiteral("color: %1; letter-spacing: 3px;")
                                    .arg(pal.inkPrimary.name()));
    m_timeLabel->setStyleSheet(QStringLiteral("color: %1;").arg(pal.inkMuted.name()));

    m_dockCard->setChapterPalette(pal);
    m_modeSwitch->setChapterPalette(pal);
    m_backBtn->setChapterPalette(pal);
    m_rulesBtn->setChapterPalette(pal);
    m_settingsBtn->setChapterPalette(pal);
    m_undoButton->setChapterPalette(pal);
    m_redoButton->setChapterPalette(pal);
    m_hintButton->setChapterPalette(pal);
    // A race is a fair contest: no lantern hints, and no H shortcut either.
    m_hintButton->setVisible(!m_versus);
    m_resetButton->setChapterPalette(pal);
    m_surrenderBtn->setChapterPalette(pal);
    m_surrenderBtn->setVisible(m_versus);
    m_progressStrip->setChapterPalette(pal);
    m_opponentProgress = 0;
    m_lastReportedProgress = -1;
    m_progressStrip->setProgress(0, qMax(1, m_session->filledTargetCount()));
    hideConfirm();
    m_confirmTitle->setStyleSheet(QStringLiteral("background: transparent; color: %1;")
                                      .arg(pal.inkPrimary.name()));
    m_confirmDetail->setStyleSheet(QStringLiteral("background: transparent; color: %1;")
                                       .arg(pal.inkMuted.name()));
    m_confirmStayBtn->setChapterPalette(pal);
    m_confirmLeaveBtn->setChapterPalette(pal);

    m_victoryCard->setChapterPalette(pal);
    m_victoryTitle->setStyleSheet(QStringLiteral("background: transparent; color: %1; letter-spacing: 3px;")
                                      .arg(pal.inkPrimary.name()));
    m_victoryTime->setStyleSheet(QStringLiteral("background: transparent; color: %1;")
                                     .arg(pal.warmGold.darker(112).name()));
    m_nextButton->setChapterPalette(pal);
    m_againButton->setChapterPalette(pal);
    m_chooseButton->setChapterPalette(pal);

    m_modeSwitch->setCrossMode(false, false);
    m_board->setCrossMode(false);

    m_nextButton->setVisible(true);
    m_againButton->setVisible(true);
    m_chooseButton->setVisible(true);
    if (m_opponentLabel) {
        m_opponentLabel->setStyleSheet(QStringLiteral("background: transparent; color: %1;")
                                           .arg(pal.accent.name()));
        m_opponentLabel->setVisible(m_versus);
    }

    m_session->loadPuzzle(puzzle);
    if (saved.valid)
        m_session->restoreSnapshot(saved.board, saved.hintsUsed);
    applySettings();
    if (!m_session->isSolved())
        m_timer->start();
    updateHud();
    setFocus();
}

void GamePage::saveProgress()
{
    if (m_versus)
        return;
    if (!m_progressStore || !m_session || !m_session->puzzle().valid)
        return;
    if (m_session->isSolved()) {
        m_progressStore->clearInProgress(m_session->puzzle().id);
        return;
    }
    m_progressStore->saveInProgress(m_session->puzzle(), m_seconds,
                                    m_session->hintsUsed(), m_session->snapshot());
}

void GamePage::resetCurrentPuzzle()
{
    stopVictoryChoreography();
    m_board->setClueOpacity(1.0);
    m_seconds = 0;
    if (m_versus)
        m_versusClock.restart();
    m_timeLabel->setText(MonumentTheme::formatDuration(m_seconds));
    m_session->reset();
    saveProgress();
    if (!m_timer->isActive())
        m_timer->start();
}

void GamePage::requestLeave()
{
    if (m_versus && !m_session->isSolved()) {
        showConfirm(false);
        return;
    }
    saveProgress();
    stopVictoryChoreography();
    m_timer->stop();
    emit backRequested();
}

void GamePage::showConfirm(bool surrender)
{
    if (!m_confirmOverlay)
        return;
    m_confirmSurrender = surrender;
    m_confirmTitle->setText(surrender ? QStringLiteral("确定投降？")
                                      : QStringLiteral("离开对战？"));
    m_confirmDetail->setText(surrender ? QStringLiteral("本局判负，对手直接获胜")
                                       : QStringLiteral("离开后本局判负，进度不会保存"));
    m_confirmLeaveBtn->setText(surrender ? QStringLiteral("确认投降")
                                         : QStringLiteral("确认离开"));
    m_confirmOverlay->setGeometry(rect());
    m_confirmOverlay->raise();
    m_confirmOverlay->show();
}

void GamePage::hideConfirm()
{
    if (m_confirmOverlay)
        m_confirmOverlay->hide();
    m_confirmSurrender = false;
}

void GamePage::applySettings()
{
    if (!m_progressStore || !m_session)
        return;
    const AppSettings s = m_progressStore->settings();
    m_animationsEnabled = s.animatedBackdrop;
    m_session->setAutoCross(s.autoCross);
    m_board->setCrosshairEnabled(s.crosshairHighlight);
    m_board->setAnimationsEnabled(m_animationsEnabled);
    m_modeSwitch->setAnimationsEnabled(m_animationsEnabled);
    m_backBtn->setAnimationsEnabled(m_animationsEnabled);
    m_rulesBtn->setAnimationsEnabled(m_animationsEnabled);
    m_settingsBtn->setAnimationsEnabled(m_animationsEnabled);
    m_undoButton->setAnimationsEnabled(m_animationsEnabled);
    m_redoButton->setAnimationsEnabled(m_animationsEnabled);
    m_hintButton->setAnimationsEnabled(m_animationsEnabled);
    m_resetButton->setAnimationsEnabled(m_animationsEnabled);
    m_surrenderBtn->setAnimationsEnabled(m_animationsEnabled);
    m_progressStrip->setAnimationsEnabled(m_animationsEnabled);
    m_confirmStayBtn->setAnimationsEnabled(m_animationsEnabled);
    m_confirmLeaveBtn->setAnimationsEnabled(m_animationsEnabled);
    m_nextButton->setAnimationsEnabled(m_animationsEnabled);
    m_againButton->setAnimationsEnabled(m_animationsEnabled);
    m_chooseButton->setAnimationsEnabled(m_animationsEnabled);
}

void GamePage::updateHud()
{
    if (!m_session)
        return;
    m_undoButton->setEnabled(m_session->canUndo());
    m_redoButton->setEnabled(m_session->canRedo());
    m_hintButton->setVisible(!m_versus);
    m_hintButton->setEnabled(!m_session->isSolved());
    m_surrenderBtn->setVisible(m_versus);
    m_surrenderBtn->setEnabled(m_versus && !m_session->isSolved());
    if (m_versus) {
        m_progressStrip->setPercent(m_opponentProgress, QStringLiteral("对手"));
        const int percent = m_session->fillProgressPercent();
        if (percent != m_lastReportedProgress) {
            m_lastReportedProgress = percent;
            emit versusProgressChanged(percent);
        }
    } else {
        m_progressStrip->setProgress(m_session->filledCorrectCount(),
                                     m_session->filledTargetCount());
    }

    if (m_versus && m_session->isSolved())
        hideConfirm();

    if (!m_session->isSolved()) {
        stopVictoryChoreography();
        m_board->setClueOpacity(1.0);
    }
}

void GamePage::stopVictoryChoreography()
{
    m_victoryHoldTimer->stop();
    m_clueFadeAnim->stop();
    m_victoryCardFadeAnim->stop();
    m_monumentRevealAnim->stop();
    m_victoryOverlay->hide();
}

void GamePage::showVictoryStage(bool immediate)
{
    m_victoryOverlay->setGeometry(rect());
    m_victoryOverlay->raise();
    m_victoryOverlay->show();
    if (immediate) {
        m_victoryOpacity->setOpacity(1.0);
        m_victoryPreview->setElevationProgress(1.0);
        m_victoryCard->setContentsMargins(0, 0, 0, 0);
    } else {
        m_victoryOpacity->setOpacity(0.0);
        m_victoryPreview->setElevationProgress(0.0);
        m_victoryCardFadeAnim->stop();
        m_monumentRevealAnim->stop();
        m_victoryCardFadeAnim->start();
        m_monumentRevealAnim->start();
    }
}

void GamePage::handleSolved()
{
    m_timer->stop();
    PianoAudioEngine::instance().playVictoryMelody();
    const Puzzle &puzzle = m_session->puzzle();

    if (m_versus) {
        const qint64 elapsed = m_versusClock.isValid()
                                   ? m_versusClock.elapsed()
                                   : static_cast<qint64>(m_seconds) * 1000;

        // Races on built-in levels feed the same best-time records as solo play;
        // generated random boards simply keep their own ids.
        if (m_progressStore && PuzzleLibrary::byId(puzzle.id).valid) {
            const int seconds = qMax(1, static_cast<int>(elapsed / 1000));
            m_progressStore->recordCompletion(puzzle.id, seconds, m_session->hintsUsed());
        }
        m_progressStrip->setProgress(m_session->filledTargetCount(),
                                     m_session->filledTargetCount());
        m_surrenderBtn->setVisible(false);

        m_victoryPreview->setPuzzle(puzzle);
        m_victoryPreview->setRevealed(true);
        m_victoryPreview->setIsometricMonument(true);
        m_victoryTitle->setText(QStringLiteral("已完成"));
        m_victoryTime->setText(MonumentTheme::formatDuration(m_seconds));
        if (m_opponentLabel) {
            m_opponentLabel->setText(QStringLiteral("对阵 %1 · 等待结算…").arg(m_opponentName));
        }
        m_nextButton->setVisible(false);
        m_againButton->setVisible(false);
        m_chooseButton->setVisible(true);
        m_chooseButton->setText(QStringLiteral("离开对战"));

        if (!m_animationsEnabled) {
            m_board->setClueOpacity(0.0);
            showVictoryStage(true);
        } else {
            m_victoryHoldTimer->start();
        }

        emit versusFinished(elapsed, m_session->hintsUsed());
        return;
    }

    bool isNewRecord = false;
    if (m_progressStore) {
        m_progressStore->clearInProgress(puzzle.id);
        isNewRecord = m_progressStore->recordCompletion(puzzle.id, m_seconds,
                                                        m_session->hintsUsed());
    }

    m_victoryPreview->setPuzzle(puzzle);
    m_victoryPreview->setRevealed(true);
    m_victoryPreview->setIsometricMonument(true);
    m_victoryTitle->setText(puzzle.title);
    m_victoryTime->setText(isNewRecord
                               ? QStringLiteral("✦  %1").arg(MonumentTheme::formatDuration(m_seconds))
                               : MonumentTheme::formatDuration(m_seconds));

    const Puzzle next = PuzzleLibrary::nextPuzzle(puzzle);
    m_nextButton->setVisible(next.valid);

    if (!m_animationsEnabled) {
        m_board->setClueOpacity(0.0);
        showVictoryStage(true);
    } else {
        // Phase 1: 240ms hold on solved pattern -> Phase 2: 280ms clue fade -> Phase 3: 440ms monument reveal (~960ms total)
        m_victoryHoldTimer->start();
    }
}

void GamePage::toggleDrawMode()
{
    const bool nextCross = !m_board->crossMode();
    m_board->setCrossMode(nextCross);
    m_modeSwitch->setCrossMode(nextCross, true);
}

void GamePage::startNextPuzzle()
{
    const Puzzle next = PuzzleLibrary::nextPuzzle(m_session->puzzle());
    if (next.valid)
        startPuzzle(next);
}

void GamePage::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    m_victoryOverlay->setGeometry(rect());
    if (m_confirmOverlay)
        m_confirmOverlay->setGeometry(rect());
}

void GamePage::keyPressEvent(QKeyEvent *event)
{
    if (event->matches(QKeySequence::Undo)) {
        if (m_session->canUndo()) {
            m_session->undo();
            PianoAudioEngine::instance().playUndo();
        }
        event->accept();
        return;
    }
    if (event->matches(QKeySequence::Redo)) {
        if (m_session->canRedo()) {
            m_session->redo();
            PianoAudioEngine::instance().playRedo();
        }
        event->accept();
        return;
    }
    if (event->key() == Qt::Key_Space || event->key() == Qt::Key_X) {
        PianoAudioEngine::instance().playUiClick();
        toggleDrawMode();
        event->accept();
        return;
    }
    if (event->key() == Qt::Key_H) {
        if (m_versus) {
            event->accept();
            return;
        }
        const QPoint hinted = m_session->applyHint();
        if (hinted.x() >= 0 && hinted.y() >= 0) {
            m_hintButton->triggerWarmEcho();
            if (!m_session->isSolved())
                PianoAudioEngine::instance().playHintChime();
        }
        event->accept();
        return;
    }
    if (event->key() == Qt::Key_R) {
        PianoAudioEngine::instance().playUiClick();
        resetCurrentPuzzle();
        event->accept();
        return;
    }
    QWidget::keyPressEvent(event);
}

}  // namespace nonetgrid
