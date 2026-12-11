#pragma once

#include "core/model/Puzzle.h"
#include "net/LanPeer.h"

#include <QWidget>

class QLabel;
class QLineEdit;
class QStackedLayout;
class QTimer;
class QVBoxLayout;

namespace nonetgrid {

namespace lan {
class LanDiscovery;
}

class MonumentButton;
class MonumentCard;

/// LAN 1v1 lobby: create a room, discover / join one, count down together and
/// then hand the shared puzzle to the game page. The shorter finish time wins.
class LanPage : public QWidget
{
    Q_OBJECT

public:
    explicit LanPage(QWidget *parent = nullptr);
    ~LanPage() override;

    void resetToLobby();
    void setAnimationsEnabled(bool enabled);

    /// Called by MainWindow when the local player solves the race puzzle.
    void handleLocalFinished(qint64 elapsedMs, int hintsUsed);
    /// Called when the player leaves the board mid-race.
    void handleGameBackRequested();
    /// Called when the player confirms surrender in the board.
    void handleLocalSurrender();

signals:
    void backRequested();
    void playRequested(const Puzzle &puzzle, const QString &opponentName, int countdownMs);
    void opponentFinished(qint64 elapsedMs);
    void raceFinished();
    void paletteHint(Difficulty difficulty);

private:
    enum class Role { None, Host, Guest };
    enum class Outcome { None, Win, Lose, Draw };

    QWidget *buildLobbyStage();
    QWidget *buildHostSetupStage();
    QWidget *buildJoinStage();
    QWidget *buildRoomStage();
    QWidget *buildCountdownStage();
    QWidget *buildResultStage();

    void showStage(QWidget *stage);
    void startHosting(Difficulty difficulty);
    void enterJoinStage();
    void refreshRoomList();
    void joinAddress(const QString &address);
    void showRoomStage();
    void updateRoomUi();
    void beginCountdown(int countdownMs);
    void stopCountdown();
    void finishRace();
    void showResult(Outcome outcome, const QString &note);
    void leaveRoom();
    void setStatus(const QString &text, bool isError = false);

    QString localPlayerName() const;
    static QString formatSeconds(qint64 millis);

    lan::LanPeer *m_peer = nullptr;
    lan::LanDiscovery *m_scan = nullptr;

    QStackedLayout *m_stack = nullptr;
    QWidget *m_lobbyStage = nullptr;
    QWidget *m_hostStage = nullptr;
    QWidget *m_joinStage = nullptr;
    QWidget *m_roomStage = nullptr;
    QWidget *m_countdownStage = nullptr;
    QWidget *m_resultStage = nullptr;

    MonumentButton *m_backBtn = nullptr;

    // room stage
    QLabel *m_roleLabel = nullptr;
    QLabel *m_roomInfoLabel = nullptr;
    QLabel *m_addressLabel = nullptr;
    QLabel *m_opponentLabel = nullptr;
    QLabel *m_statusLabel = nullptr;
    MonumentButton *m_startBtn = nullptr;
    MonumentButton *m_leaveBtn = nullptr;

    // join stage
    QWidget *m_roomListContent = nullptr;
    QVBoxLayout *m_roomListLayout = nullptr;
    QLabel *m_joinHint = nullptr;
    QLineEdit *m_ipEdit = nullptr;
    MonumentButton *m_joinBtn = nullptr;
    MonumentButton *m_refreshBtn = nullptr;

    // countdown / result
    QLabel *m_countdownLabel = nullptr;
    QLabel *m_resultTitle = nullptr;
    QLabel *m_resultDetail = nullptr;
    QLabel *m_resultNote = nullptr;
    MonumentButton *m_rematchBtn = nullptr;
    MonumentButton *m_resultLobbyBtn = nullptr;

    QTimer *m_countdownTimer = nullptr;
    Puzzle m_pendingPuzzle;
    int m_countdownValue = 0;
    Difficulty m_difficulty = Difficulty::Medium;
    Role m_role = Role::None;

    bool m_localFinished = false;
    bool m_remoteFinished = false;
    qint64 m_localMs = -1;
    qint64 m_remoteMs = -1;
    bool m_opponentGone = false;
    bool m_resultShown = false;
    QString m_note;

    bool m_animationsEnabled = true;
};

}  // namespace nonetgrid
