#include "ui/components/AmbientWhisperOverlay.h"

#include <QPainter>
#include <QPolygonF>
#include <QTimer>

#include <algorithm>
#include <cmath>

namespace nonetgrid {
namespace {

qreal easeOutCubic(qreal t)
{
    const qreal u = 1.0 - std::clamp(t, 0.0, 1.0);
    return 1.0 - u * u * u;
}

}  // namespace

AmbientWhisperOverlay::AmbientWhisperOverlay(QWidget *parent)
    : QWidget(parent), m_palette(MonumentTheme::coverPalette())
{
    setAttribute(Qt::WA_TransparentForMouseEvents);
    setAttribute(Qt::WA_NoSystemBackground);
    setAttribute(Qt::WA_TranslucentBackground);

    m_tickTimer = new QTimer(this);
    m_tickTimer->setInterval(16);
    connect(m_tickTimer, &QTimer::timeout, this, &AmbientWhisperOverlay::tick);
}

void AmbientWhisperOverlay::setChapterPalette(const ChapterPalette &palette)
{
    m_palette = palette;
}

void AmbientWhisperOverlay::setAnimationsEnabled(bool enabled)
{
    m_animationsEnabled = enabled;
    if (!m_animationsEnabled) {
        m_tickTimer->stop();
        m_ripples.clear();
        m_motes.clear();
        update();
    }
}

void AmbientWhisperOverlay::addMoveMote(const QPointF &pos)
{
    if (!m_animationsEnabled)
        return;

    const qreal dist = std::hypot(pos.x() - m_lastMotePos.x(), pos.y() - m_lastMotePos.y());
    if (dist < 26.0)
        return;
    m_lastMotePos = pos;

    // Gentle weightless temple dust mote drifting subtly upward
    ++m_moteCounter;
    TrailMote mote;
    const qreal driftX = ((m_moteCounter % 3) - 1) * 5.5;
    mote.pos = pos + QPointF(driftX * 0.4, 2.0);
    mote.vel = QPointF(driftX, -11.0 - (m_moteCounter % 2) * 5.0);
    mote.elapsedMs = 0.0;
    mote.durationMs = 380.0;
    mote.size = (m_moteCounter % 2 == 0) ? 2.6 : 1.9;
    mote.hollow = (m_moteCounter % 3 == 0);

    if (m_motes.size() >= 10)
        m_motes.removeFirst();
    m_motes.append(mote);
    ensureTicking();
}

void AmbientWhisperOverlay::addClickRipple(const QPointF &pos, bool warmGoldAccent)
{
    if (!m_animationsEnabled)
        return;

    Ripple r;
    r.pos = pos;
    r.elapsedMs = 0.0;
    r.durationMs = 640.0;
    r.maxRadius = 40.0;
    r.warmGold = warmGoldAccent;

    if (m_ripples.size() >= 8)
        m_ripples.removeFirst();
    m_ripples.append(r);
    ensureTicking();
}

void AmbientWhisperOverlay::ensureTicking()
{
    if (!m_tickTimer->isActive()) {
        m_frameClock.restart();
        m_tickTimer->start();
    }
}

void AmbientWhisperOverlay::tick()
{
    const qreal dtMs = std::clamp(static_cast<qreal>(m_frameClock.restart()), 1.0, 48.0);
    const qreal dtSec = dtMs / 1000.0;

    for (int i = m_ripples.size() - 1; i >= 0; --i) {
        m_ripples[i].elapsedMs += dtMs;
        if (m_ripples[i].elapsedMs >= m_ripples[i].durationMs)
            m_ripples.removeAt(i);
    }

    for (int i = m_motes.size() - 1; i >= 0; --i) {
        m_motes[i].elapsedMs += dtMs;
        m_motes[i].pos += m_motes[i].vel * dtSec;
        if (m_motes[i].elapsedMs >= m_motes[i].durationMs)
            m_motes.removeAt(i);
    }

    if (m_ripples.isEmpty() && m_motes.isEmpty())
        m_tickTimer->stop();
    update();
}

void AmbientWhisperOverlay::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event)
    if (!m_animationsEnabled || (m_ripples.isEmpty() && m_motes.isEmpty()))
        return;

    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);

    // 1. Ultra-pale translucent drifting pointer trail motes (never obscure text/clues)
    for (const TrailMote &m : m_motes) {
        const qreal t = std::clamp(m.elapsedMs / m.durationMs, 0.0, 1.0);
        const qreal fade = (1.0 - t) * (1.0 - t);
        const qreal r = m.size * (0.85 + 0.35 * t);

        QColor col = m.hollow ? m_palette.accent : MonumentTheme::kWarmGold;
        col.setAlpha(static_cast<int>(46 * fade));

        QPolygonF dia;
        dia << QPointF(m.pos.x(), m.pos.y() - r)
            << QPointF(m.pos.x() + r * 0.78, m.pos.y())
            << QPointF(m.pos.x(), m.pos.y() + r)
            << QPointF(m.pos.x() - r * 0.78, m.pos.y());

        if (m.hollow) {
            painter.setPen(QPen(col, 0.85));
            painter.setBrush(Qt::NoBrush);
        } else {
            painter.setPen(Qt::NoPen);
            painter.setBrush(col);
        }
        painter.drawPolygon(dia);
    }

    // 2. Whisper-pale geometric water/stone click ripples (expanding diamond + fine ring)
    for (const Ripple &rp : m_ripples) {
        const qreal linear = std::clamp(rp.elapsedMs / rp.durationMs, 0.0, 1.0);
        const qreal eased = easeOutCubic(linear);
        const qreal fade = (1.0 - linear) * (1.0 - linear);

        // Outer fine circle ripple
        const qreal ringR = 5.0 + rp.maxRadius * eased;
        QColor ringCol = rp.warmGold ? MonumentTheme::kWarmGold : m_palette.accent;
        ringCol.setAlpha(static_cast<int>(62 * fade));
        painter.setPen(QPen(ringCol, 0.95));
        painter.setBrush(Qt::NoBrush);
        painter.drawEllipse(rp.pos, ringR, ringR);

        // Inner sacred diamond ripple (echoes isometric architectural geometry)
        const qreal diaR = 3.5 + rp.maxRadius * 0.76 * eased;
        QColor diaCol = MonumentTheme::kWarmGold;
        diaCol.setAlpha(static_cast<int>(54 * fade));
        QPolygonF dia;
        dia << QPointF(rp.pos.x(), rp.pos.y() - diaR)
            << QPointF(rp.pos.x() + diaR * 0.88, rp.pos.y())
            << QPointF(rp.pos.x(), rp.pos.y() + diaR)
            << QPointF(rp.pos.x() - diaR * 0.88, rp.pos.y());
        painter.setPen(QPen(diaCol, 0.85));
        painter.drawPolygon(dia);
    }
}

}  // namespace nonetgrid
