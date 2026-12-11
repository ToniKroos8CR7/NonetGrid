#pragma once

#include "core/model/Puzzle.h"
#include "ui/components/MonumentButton.h"
#include "net/OnlineApi.h"
#include "net/OnlinePeer.h"
#include "net/ProfileStore.h"
#include "net/RaceFlow.h"

#include <QVector>
#include <QWidget>

class QLabel;
class QLineEdit;
class QStackedLayout;
class QTimer;
class QVBoxLayout;

namespace nonetgrid {

class MonumentButton;
class MonumentCard;

/// Online 1v1 lobby: anonymous identity, room codes, server-picked puzzle,
/// leaderboard. Shares the racing handshake with LanPage so GamePage only sees
/// startVersusPuzzle()/versusFinished().
class OnlinePage : public QWidget
{
    Q_OBJECT

public:
    explicit OnlinePage(QWidget *parent = nullptr);
    ~OnlinePage() override;

    void resetToLobby();
    void setAnimationsEnabled(bool enabled);

    /// Called by MainWindow when the local player solves the race puzzle.
    void handleLocalFinished(qint64 elapsedMs, int hintsUsed);
    /// Called when the player leaves the board mid-race.
    void handleGameBackRequested();
    /// Called when the player confirms surrender in the board.
    void handleLocalSurrender();
    /// Local fill percentage while racing (relayed to the opponent).
    void handleLocalProgress(int percent);

signals:
    void backRequested();
    void playRequested(const Puzzle &puzzle, const QString &opponentName, int countdownMs);
    void opponentFinished(qint64 elapsedMs);
    void opponentProgress(int percent);
    void raceFinished();

private:
    QWidget *buildLobbyStage();
    QWidget *buildCreateStage();
    QWidget *buildJoinStage();
    QWidget *buildRoomStage();
    QWidget *buildCountdownStage();
    QWidget *buildResultStage();
    QWidget *buildLeaderboardStage();

    MonumentButton *makeButton(const QString &text, MonumentButton::Variant variant,
                               int width, int height);

    void showStage(QWidget *stage);
    void startConnection();
    void refreshRooms();
    void joinCode(const QString &code);
    void rebuildRoomList(const QVector<OnlineRoomInfo> &rooms);
    void updateRoomUi();
    void beginCountdown(int countdownMs);
    void stopCountdown();
    void endIfSettled();
    void renderResult();
    void leaveRoom();
    void setStatus(const QString &text, bool isError = false);
    void showLeaderboard(const QString &difficulty);
    void renderLeaderboard(const QString &difficulty, const QVector<OnlineApi::Row> &rows);

    ProfileStore m_profile;
    OnlinePeer *m_peer = nullptr;
    OnlineApi *m_api = nullptr;

    QStackedLayout *m_stack = nullptr;
    QWidget *m_lobbyStage = nullptr;
    QWidget *m_createStage = nullptr;
    QWidget *m_joinStage = nullptr;
    QWidget *m_roomStage = nullptr;
    QWidget *m_countdownStage = nullptr;
    QWidget *m_resultStage = nullptr;
    QWidget *m_boardStage = nullptr;

    MonumentButton *m_backBtn = nullptr;
    QVector<MonumentButton *> m_buttons;

    // lobby
    QLineEdit *m_nameEdit = nullptr;
    QLabel *m_roomListLabel = nullptr;
    QWidget *m_roomListContent = nullptr;
    QVBoxLayout *m_roomListLayout = nullptr;

    // join
    QLineEdit *m_codeEdit = nullptr;

    // room
    QLabel *m_roomCodeLabel = nullptr;
    QLabel *m_roomOpponentLabel = nullptr;
    QLabel *m_roomHintLabel = nullptr;
    MonumentButton *m_readyBtn = nullptr;

    // countdown / result
    QLabel *m_countdownLabel = nullptr;
    QLabel *m_resultTitle = nullptr;
    QLabel *m_resultDetail = nullptr;
    QLabel *m_resultNote = nullptr;

    // leaderboard
    QLabel *m_boardTitle = nullptr;
    QLabel *m_boardRows = nullptr;
    QString m_boardDifficulty = QStringLiteral("easy");

    QLabel *m_statusLabel = nullptr;
    QTimer *m_countdownTimer = nullptr;

    Puzzle m_pendingPuzzle;
    Difficulty m_difficulty = Difficulty::Medium;
    int m_countdownValue = 0;
    RaceFlow m_flow;
    bool m_endEmitted = false;
};

}  // namespace nonetgrid
