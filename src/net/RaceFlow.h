#pragma once

#include <QString>

namespace nonetgrid {

/// Single source of truth for one 1v1 race, shared by the online and the LAN
/// pages. Every network callback funnels into one of the events below; the
/// phase, the outcome and the end reason are only ever produced here, so pages
/// never infer state from ad-hoc booleans again.
class RaceFlow
{
public:
    enum class Phase { Idle, WaitingOpponent, Ready, Countdown, Racing, Settled };
    enum class Role { None, Host, Guest };
    enum class Outcome { None, Win, Lose, Draw, Abandoned };
    enum class EndReason {
        None,
        Finished,            ///< both clocks stopped, shorter time won
        OpponentFirst,       ///< opponent stopped the clock while we were still playing
        Surrendered,         ///< we gave up
        OpponentSurrendered, ///< the opponent gave up
        OpponentLeft,        ///< the opponent disconnected / closed the room
        LeftByMe,            ///< we walked away (kept for server-aligned results)
        Expired              ///< the room timed out
    };

    void reset();

    // --- room lifecycle -----------------------------------------------------
    void beginRoom(Role role);
    void opponentJoined();
    void opponentLeft();
    void countdownStarted();
    void raceStarted();

    // --- race events --------------------------------------------------------
    void localFinished(qint64 elapsedMs);
    void remoteFinished(qint64 elapsedMs);
    void localSurrender();
    void remoteSurrender();

    /// Server-authoritative final result. Ignored once this side already
    /// settled locally, so a late frame can never rewrite the result screen.
    void settleFromServer(Outcome outcome, EndReason reason,
                          qint64 localMs = -1, qint64 remoteMs = -1);

    // --- queries ------------------------------------------------------------
    Phase phase() const { return m_phase; }
    Role role() const { return m_role; }
    Outcome outcome() const { return m_outcome; }
    EndReason reason() const { return m_reason; }
    bool isSettled() const { return m_phase == Phase::Settled; }
    bool isRacing() const { return m_phase == Phase::Racing; }
    bool localFinished() const { return m_localFinished; }
    bool remoteFinished() const { return m_remoteFinished; }
    bool opponentPresent() const { return m_opponentPresent; }
    qint64 localMs() const { return m_localMs; }
    qint64 remoteMs() const { return m_remoteMs; }

    // --- presentation tables (one place for every result string) ------------
    static QString titleText(Outcome outcome);
    static QString noteText(Outcome outcome, EndReason reason);

private:
    void settle(Outcome outcome, EndReason reason);
    void compareTimes();

    Phase m_phase = Phase::Idle;
    Role m_role = Role::None;
    Outcome m_outcome = Outcome::None;
    EndReason m_reason = EndReason::None;
    bool m_localFinished = false;
    bool m_remoteFinished = false;
    bool m_opponentPresent = false;
    qint64 m_localMs = -1;
    qint64 m_remoteMs = -1;
};

}  // namespace nonetgrid
