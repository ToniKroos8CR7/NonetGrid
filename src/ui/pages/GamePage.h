#pragma once

#include "core/model/Puzzle.h"

#include <QElapsedTimer>
#include <QWidget>

class QGraphicsOpacityEffect;
class QLabel;
class QTimer;
class QVariantAnimation;

namespace nonetgrid {

class BoardWidget;
class GameSession;
class IsometricPreview;
class ModeSwitchWidget;
class MonumentButton;
class MonumentCard;
class ProgressStore;
class ProgressStrip;

class GamePage : public QWidget
{
    Q_OBJECT

public:
    explicit GamePage(GameSession *session, ProgressStore *progressStore,
                      QWidget *parent = nullptr);

    void startPuzzle(const Puzzle &puzzle);

    /// LAN race entry: never resumes a saved board, never records solo progress,
    /// and reports millisecond precision elapsed time on completion.
    void startVersusPuzzle(const Puzzle &puzzle, const QString &opponentName);
    void setVersusOpponentFinished(qint64 elapsedMs);
    /// Opponent's fill progress (0..100); shown instead of the local count so a
    /// player cannot read their own progress as a solving oracle.
    void setVersusOpponentProgress(int percent);

    void applySettings();
    void saveProgress();

signals:
    void backRequested();
    void rulesRequested();
    void settingsRequested();
    void versusFinished(qint64 elapsedMs, int hintsUsed);
    void versusSurrendered();
    void versusProgressChanged(int percent);

protected:
    void resizeEvent(QResizeEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;

private:
    void updateHud();
    void handleSolved();
    void stopVictoryChoreography();
    void showVictoryStage(bool immediate);
    void toggleDrawMode();
    void startNextPuzzle();
    void resetCurrentPuzzle();
    void startPuzzleInternal(const Puzzle &puzzle, bool resumeProgress);
    void requestLeave();
    void showConfirm(bool surrender);
    void hideConfirm();

    GameSession *m_session = nullptr;
    ProgressStore *m_progressStore = nullptr;
    BoardWidget *m_board = nullptr;

    MonumentCard *m_dockCard = nullptr;
    ModeSwitchWidget *m_modeSwitch = nullptr;
    QLabel *m_titleLabel = nullptr;
    QLabel *m_timeLabel = nullptr;
    QLabel *m_opponentLabel = nullptr;

    MonumentButton *m_backBtn = nullptr;
    MonumentButton *m_rulesBtn = nullptr;
    MonumentButton *m_settingsBtn = nullptr;
    MonumentButton *m_undoButton = nullptr;
    MonumentButton *m_redoButton = nullptr;
    MonumentButton *m_hintButton = nullptr;
    MonumentButton *m_resetButton = nullptr;
    MonumentButton *m_surrenderBtn = nullptr;
    ProgressStrip *m_progressStrip = nullptr;

    QWidget *m_confirmOverlay = nullptr;
    QLabel *m_confirmTitle = nullptr;
    QLabel *m_confirmDetail = nullptr;
    MonumentButton *m_confirmStayBtn = nullptr;
    MonumentButton *m_confirmLeaveBtn = nullptr;
    bool m_confirmSurrender = false;

    QWidget *m_victoryOverlay = nullptr;
    QGraphicsOpacityEffect *m_victoryOpacity = nullptr;
    MonumentCard *m_victoryCard = nullptr;
    IsometricPreview *m_victoryPreview = nullptr;
    QLabel *m_victoryTitle = nullptr;
    QLabel *m_victoryTime = nullptr;
    MonumentButton *m_nextButton = nullptr;
    MonumentButton *m_againButton = nullptr;
    MonumentButton *m_chooseButton = nullptr;

    QTimer *m_timer = nullptr;
    QTimer *m_victoryHoldTimer = nullptr;
    QVariantAnimation *m_clueFadeAnim = nullptr;
    QVariantAnimation *m_victoryCardFadeAnim = nullptr;
    QVariantAnimation *m_monumentRevealAnim = nullptr;
    int m_seconds = 0;
    bool m_animationsEnabled = true;

    bool m_versus = false;
    QString m_opponentName;
    int m_opponentProgress = 0;
    int m_lastReportedProgress = -1;
    QElapsedTimer m_versusClock;
};

}  // namespace nonetgrid
