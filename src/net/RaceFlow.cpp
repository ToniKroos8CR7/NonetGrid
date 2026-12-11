#include "net/RaceFlow.h"

namespace nonetgrid {

void RaceFlow::reset()
{
    m_phase = Phase::Idle;
    m_role = Role::None;
    m_outcome = Outcome::None;
    m_reason = EndReason::None;
    m_localFinished = false;
    m_remoteFinished = false;
    m_opponentPresent = false;
    m_localMs = -1;
    m_remoteMs = -1;
}

void RaceFlow::beginRoom(Role role)
{
    reset();
    m_role = role;
    // A guest enters an existing room, so an opponent is already present.
    m_phase = (role == Role::Host) ? Phase::WaitingOpponent : Phase::Ready;
    m_opponentPresent = (role == Role::Guest);
}

void RaceFlow::opponentJoined()
{
    if (m_phase == Phase::Settled)
        return;
    m_opponentPresent = true;
    if (m_phase == Phase::WaitingOpponent)
        m_phase = Phase::Ready;
}

void RaceFlow::opponentLeft()
{
    if (m_phase == Phase::Settled)
        return;

    m_opponentPresent = false;
    if (m_phase == Phase::Racing) {
        // A finished opponent who leaves has already decided the race;
        // otherwise leaving mid-race is a forfeit.
        if (m_remoteFinished)
            settle(Outcome::Lose, EndReason::OpponentLeft);
        else
            settle(Outcome::Win, EndReason::OpponentLeft);
        return;
    }
    m_phase = Phase::WaitingOpponent;
}

void RaceFlow::countdownStarted()
{
    if (m_phase == Phase::Settled)
        return;
    if (m_phase == Phase::Idle)
        return;
    m_phase = Phase::Countdown;
}

void RaceFlow::raceStarted()
{
    if (m_phase != Phase::Countdown)
        return;
    m_phase = Phase::Racing;
}

void RaceFlow::localFinished(qint64 elapsedMs)
{
    if (m_phase == Phase::Settled)
        return;
    if (m_phase != Phase::Racing)
        return;
    if (m_localFinished)
        return;

    m_localFinished = true;
    m_localMs = elapsedMs;
    if (m_remoteFinished)
        compareTimes();
}

void RaceFlow::remoteFinished(qint64 elapsedMs)
{
    if (m_phase == Phase::Settled)
        return;
    if (m_phase != Phase::Racing)
        return;
    if (m_remoteFinished)
        return;

    m_remoteFinished = true;
    m_remoteMs = elapsedMs;
    if (m_localFinished)
        compareTimes();
    // The opponent's clock is final: any later local work cannot win the race,
    // so this side loses immediately instead of playing on.
    else
        settle(Outcome::Lose, EndReason::OpponentFirst);
}

void RaceFlow::localSurrender()
{
    if (m_phase == Phase::Settled)
        return;
    settle(Outcome::Lose, EndReason::Surrendered);
}

void RaceFlow::remoteSurrender()
{
    if (m_phase == Phase::Settled)
        return;
    settle(Outcome::Win, EndReason::OpponentSurrendered);
}

void RaceFlow::settleFromServer(Outcome outcome, EndReason reason, qint64 localMs, qint64 remoteMs)
{
    if (m_phase == Phase::Settled)
        return;
    if (localMs >= 0 && !m_localFinished) {
        m_localFinished = true;
        m_localMs = localMs;
    }
    if (remoteMs >= 0 && !m_remoteFinished) {
        m_remoteFinished = true;
        m_remoteMs = remoteMs;
    }
    settle(outcome, reason);
}

void RaceFlow::settle(Outcome outcome, EndReason reason)
{
    m_outcome = outcome;
    m_reason = reason;
    m_phase = Phase::Settled;
}

void RaceFlow::compareTimes()
{
    if (m_localMs < 0 || m_remoteMs < 0)
        return;
    if (m_localMs < m_remoteMs)
        settle(Outcome::Win, EndReason::Finished);
    else if (m_localMs > m_remoteMs)
        settle(Outcome::Lose, EndReason::Finished);
    else
        settle(Outcome::Draw, EndReason::Finished);
}

QString RaceFlow::titleText(Outcome outcome)
{
    switch (outcome) {
    case Outcome::Win:
        return QStringLiteral("胜利");
    case Outcome::Lose:
        return QStringLiteral("惜败");
    case Outcome::Draw:
        return QStringLiteral("平局");
    case Outcome::Abandoned:
        return QStringLiteral("未完成");
    case Outcome::None:
        break;
    }
    return QStringLiteral("对局结束");
}

QString RaceFlow::noteText(Outcome outcome, EndReason reason)
{
    switch (reason) {
    case EndReason::Finished:
        return outcome == Outcome::Draw ? QStringLiteral("双方用时相同")
                                        : QStringLiteral("按完成用时判定");
    case EndReason::OpponentFirst:
        return QStringLiteral("对手先完成，本局结束");
    case EndReason::Surrendered:
        return QStringLiteral("你已投降，本局判负");
    case EndReason::OpponentSurrendered:
        return QStringLiteral("对手投降");
    case EndReason::OpponentLeft:
        return QStringLiteral("对手已离开房间");
    case EndReason::LeftByMe:
        return QStringLiteral("你离开了对局");
    case EndReason::Expired:
        return QStringLiteral("对局超时");
    case EndReason::None:
        break;
    }
    return QString();
}

}  // namespace nonetgrid
