#include "ui/components/MonumentBackdrop.h"

#include <QLinearGradient>
#include <QPainter>
#include <QRadialGradient>
#include <QTimer>
#include <QVariantAnimation>

#include <algorithm>
#include <cmath>

namespace nonetgrid {

MonumentBackdrop::MonumentBackdrop(QWidget *parent)
    : QWidget(parent)
{
    m_currentPalette = MonumentTheme::coverPalette();
    m_fromPalette = m_currentPalette;
    m_targetPalette = m_currentPalette;

    m_paletteAnim = new QVariantAnimation(this);
    m_paletteAnim->setDuration(320);
    m_paletteAnim->setEasingCurve(QEasingCurve::OutCubic);
    connect(m_paletteAnim, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) {
        m_currentPalette = MonumentTheme::lerpPalette(m_fromPalette, m_targetPalette, v.toDouble());
        update();
    });

    m_interactTimer = new QTimer(this);
    m_interactTimer->setInterval(16);
    connect(m_interactTimer, &QTimer::timeout, this, &MonumentBackdrop::tickInteractive);

    initMotifs();
}

void MonumentBackdrop::initMotifs()
{
    // 10 whisper-pale translucent architectural motifs framing the airy sky, margins & lower terrace
    m_motifs = {
        {0.165, 0.082, 7.5, 1, 0, 0, 0, 0, 0, 0},
        {0.310, 0.068, 5.4, 3, 0, 0, 0, 0, 0, 0},
        {0.695, 0.072, 6.0, 0, 0, 0, 0, 0, 0, 0},
        {0.825, 0.092, 7.2, 1, 0, 0, 0, 0, 0, 0},
        {0.032, 0.340, 5.8, 0, 0, 0, 0, 0, 0, 0},
        {0.968, 0.370, 7.4, 2, 0, 0, 0, 0, 0, 0},
        {0.034, 0.620, 7.0, 2, 0, 0, 0, 0, 0, 0},
        {0.966, 0.640, 5.8, 3, 0, 0, 0, 0, 0, 0},
        {0.195, 0.918, 6.2, 0, 0, 0, 0, 0, 0, 0},
        {0.805, 0.916, 7.2, 1, 0, 0, 0, 0, 0, 0},
    };
}

void MonumentBackdrop::setAnimated(bool animated)
{
    m_animated = animated;
    if (!m_animated) {
        if (m_paletteAnim->state() == QAbstractAnimation::Running) {
            m_paletteAnim->stop();
            m_currentPalette = m_targetPalette;
        }
        m_interactTimer->stop();
        m_pointerAlpha = 0.0;
        m_spireGlowL = 0.0;
        m_spireGlowR = 0.0;
        for (WhisperMotif &m : m_motifs) {
            m.offsetX = m.offsetY = m.velX = m.velY = m.glow = m.tilt = 0.0;
        }
        update();
    }
}

bool MonumentBackdrop::isAnimated() const
{
    return m_animated;
}

void MonumentBackdrop::setPalette(const ChapterPalette &palette, bool immediate)
{
    m_targetPalette = palette;
    if (immediate || !m_animated) {
        m_paletteAnim->stop();
        m_currentPalette = palette;
        update();
        return;
    }

    m_fromPalette = m_currentPalette;
    m_paletteAnim->stop();
    m_paletteAnim->setStartValue(0.0);
    m_paletteAnim->setEndValue(1.0);
    m_paletteAnim->start();
}

const ChapterPalette &MonumentBackdrop::currentPalette() const
{
    return m_currentPalette;
}

void MonumentBackdrop::notifyPointerMove(const QPointF &pos)
{
    if (!m_animated)
        return;
    if (!m_pointerInside)
        m_smoothPointer = pos;
    m_pointerPos = pos;
    m_pointerInside = true;
    ensureInteractiveTick();
}

void MonumentBackdrop::notifyPointerLeave()
{
    if (!m_pointerInside)
        return;
    m_pointerInside = false;
    if (m_animated)
        ensureInteractiveTick();
}

void MonumentBackdrop::notifyPointerClick(const QPointF &pos)
{
    if (!m_animated || width() <= 0 || height() <= 0)
        return;
    // Gently nudge any nearby translucent peripheral motif like brushing a wind-chime
    for (WhisperMotif &m : m_motifs) {
        const QPointF anchor(m.normX * width(), m.normY * height());
        const QPointF diff = anchor - pos;
        const qreal dist = std::hypot(diff.x(), diff.y());
        if (dist > 1.0 && dist < 210.0) {
            const qreal impulse = (1.0 - dist / 210.0) * 55.0;
            m.velX += (diff.x() / dist) * impulse;
            m.velY += (diff.y() / dist) * impulse;
            m.glow = std::min(1.0, m.glow + (1.0 - dist / 210.0) * 0.75);
        }
    }
    ensureInteractiveTick();
}

void MonumentBackdrop::ensureInteractiveTick()
{
    if (!m_interactTimer->isActive()) {
        m_frameClock.restart();
        m_interactTimer->start();
    }
}

void MonumentBackdrop::tickInteractive()
{
    const qreal dtSec = std::clamp(static_cast<qreal>(m_frameClock.restart()) / 1000.0, 0.004, 0.045);
    bool anyActive = false;

    const qreal targetAlpha = m_pointerInside ? 1.0 : 0.0;
    m_pointerAlpha += (targetAlpha - m_pointerAlpha) * std::min(1.0, dtSec * 8.0);
    if (std::abs(targetAlpha - m_pointerAlpha) > 0.008)
        anyActive = true;
    else
        m_pointerAlpha = targetAlpha;

    if (m_pointerInside) {
        const QPointF delta = m_pointerPos - m_smoothPointer;
        m_smoothPointer += delta * std::min(1.0, dtSec * 12.0);
        if (std::hypot(delta.x(), delta.y()) > 0.25)
            anyActive = true;
    }

    const qreal w = std::max(1, width());
    const qreal h = std::max(1, height());

    // Distant horizon spire lantern glints respond gently when pointer nears lower corners
    qreal targetL = 0.0;
    qreal targetR = 0.0;
    if (m_pointerInside) {
        const qreal distL = std::hypot(m_smoothPointer.x() - w * 0.11, m_smoothPointer.y() - h * 0.77);
        const qreal distR = std::hypot(m_smoothPointer.x() - w * 0.85, m_smoothPointer.y() - h * 0.79);
        targetL = std::clamp(1.0 - distL / 220.0, 0.0, 1.0);
        targetR = std::clamp(1.0 - distR / 220.0, 0.0, 1.0);
    }
    m_spireGlowL += (targetL - m_spireGlowL) * std::min(1.0, dtSec * 6.5);
    m_spireGlowR += (targetR - m_spireGlowR) * std::min(1.0, dtSec * 6.5);
    if (std::abs(targetL - m_spireGlowL) > 0.006 || std::abs(targetR - m_spireGlowR) > 0.006)
        anyActive = true;

    // Gentle damped spring response for each translucent peripheral motif
    for (WhisperMotif &m : m_motifs) {
        const QPointF anchor(m.normX * w, m.normY * h);
        qreal targetOx = 0.0;
        qreal targetOy = 0.0;
        qreal targetGlow = 0.0;
        qreal targetTilt = 0.0;

        if (m_pointerInside) {
            const QPointF toCursor = m_smoothPointer - anchor;
            const qreal dist = std::hypot(toCursor.x(), toCursor.y());
            constexpr qreal kInfluence = 185.0;
            if (dist < kInfluence && dist > 0.5) {
                const qreal factor = 1.0 - dist / kInfluence;
                const qreal smooth = factor * factor;
                // Gentle magnetic sway & slight architectural rotation
                const qreal sway = (m.shape == 1 ? -11.0 : 10.0) * smooth;
                targetOx = (toCursor.x() / dist) * sway;
                targetOy = (toCursor.y() / dist) * sway;
                targetGlow = smooth;
                targetTilt = (toCursor.x() / kInfluence) * 24.0 * factor;
            }
        }

        // Critically damped spring integration
        constexpr qreal kStiffness = 52.0;
        constexpr qreal kDamping = 11.5;
        const qreal ax = (targetOx - m.offsetX) * kStiffness - m.velX * kDamping;
        const qreal ay = (targetOy - m.offsetY) * kStiffness - m.velY * kDamping;
        m.velX += ax * dtSec;
        m.velY += ay * dtSec;
        m.offsetX += m.velX * dtSec;
        m.offsetY += m.velY * dtSec;

        m.glow += (targetGlow - m.glow) * std::min(1.0, dtSec * 7.0);
        m.tilt += (targetTilt - m.tilt) * std::min(1.0, dtSec * 7.5);

        if (std::hypot(targetOx - m.offsetX, targetOy - m.offsetY) > 0.08 ||
            std::hypot(m.velX, m.velY) > 0.15 ||
            std::abs(targetGlow - m.glow) > 0.008 ||
            std::abs(targetTilt - m.tilt) > 0.08) {
            anyActive = true;
        } else {
            m.offsetX = targetOx;
            m.offsetY = targetOy;
            m.velX = 0.0;
            m.velY = 0.0;
            m.glow = targetGlow;
            m.tilt = targetTilt;
        }
    }

    if (!anyActive)
        m_interactTimer->stop();
    update();
}

void MonumentBackdrop::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event)
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);

    const qreal w = width();
    const qreal h = height();

    // 1. Quiet warm-ivory to soft pastel vertical wash (#FAF7F3 base)
    QLinearGradient canvas(0, 0, 0, h);
    canvas.setColorAt(0.0, m_currentPalette.bgTop);
    canvas.setColorAt(0.56, m_currentPalette.bgMid);
    canvas.setColorAt(1.0, m_currentPalette.bgBottom);
    painter.fillRect(rect(), canvas);

    // 2. Subtle painterly ambient pastel washes (quiet breathing space, zero visual noise)
    auto drawWash = [&](qreal cx, qreal cy, qreal radius, const QColor &col, int alpha) {
        QRadialGradient grad(QPointF(cx, cy), radius);
        QColor c0 = col;
        c0.setAlpha(alpha);
        QColor c1 = col;
        c1.setAlpha(0);
        grad.setColorAt(0.0, c0);
        grad.setColorAt(1.0, c1);
        painter.setPen(Qt::NoPen);
        painter.setBrush(grad);
        painter.drawEllipse(QPointF(cx, cy), radius, radius);
    };

    drawWash(w * 0.16, h * 0.18, w * 0.50, MonumentTheme::kSoftPeach, 68);
    drawWash(w * 0.86, h * 0.24, w * 0.48, MonumentTheme::kMistViolet, 62);
    drawWash(w * 0.50, h * 0.88, w * 0.62, MonumentTheme::kCeladonTeal, 52);

    // 2b. Whisper-pale cathedral skylight wash softly following cursor (very high transparency)
    if (m_animated && m_pointerAlpha > 0.01) {
        drawWash(m_smoothPointer.x(), m_smoothPointer.y(), 145.0,
                 m_currentPalette.warmGlow, static_cast<int>(20 * m_pointerAlpha));
        drawWash(m_smoothPointer.x(), m_smoothPointer.y(), 82.0,
                 m_currentPalette.accentSoft, static_cast<int>(16 * m_pointerAlpha));
    }

    // 3. Whisper-thin architectural compass circle & horizon line
    const qreal pShiftX = (m_animated && m_pointerAlpha > 0.01 && w > 1.0)
                              ? ((m_smoothPointer.x() / w - 0.5) * 4.0 * m_pointerAlpha)
                              : 0.0;
    const qreal pShiftY = (m_animated && m_pointerAlpha > 0.01 && h > 1.0)
                              ? ((m_smoothPointer.y() / h - 0.5) * 3.0 * m_pointerAlpha)
                              : 0.0;

    painter.setPen(QPen(QColor(130, 122, 168, 28), 0.9));
    painter.setBrush(Qt::NoBrush);
    painter.drawEllipse(QPointF(w * 0.5 + pShiftX * 0.4, h * 0.34 + pShiftY * 0.4),
                        w * 0.36, w * 0.36);

    const qreal horizonY = h * 0.885;
    painter.setPen(QPen(QColor(130, 122, 168, 36), 0.85));
    painter.drawLine(QPointF(w * 0.08, horizonY), QPointF(w * 0.92, horizonY));

    // 4. Delicate far-horizon architectural silhouettes (calm, low-contrast + gentle mouse parallax & pale window glints)
    QColor farSilhouette = m_currentPalette.blockRight;
    farSilhouette.setAlpha(36);
    painter.setPen(Qt::NoPen);
    painter.setBrush(farSilhouette);

    // Left distant slender tower
    const qreal lx = pShiftX * 0.55;
    QPolygonF leftSpire;
    leftSpire << QPointF(w * 0.09 + lx, horizonY)
              << QPointF(w * 0.09 + lx, h * 0.72)
              << QPointF(w * 0.11 + lx, h * 0.66)
              << QPointF(w * 0.13 + lx, h * 0.72)
              << QPointF(w * 0.13 + lx, horizonY);
    painter.drawPolygon(leftSpire);

    if (m_spireGlowL > 0.02) {
        QColor winCol = MonumentTheme::kWarmGold.lighter(120);
        winCol.setAlpha(static_cast<int>(54 * m_spireGlowL));
        const QRectF winRect(w * 0.104 + lx, h * 0.745, w * 0.012, h * 0.026);
        MonumentTheme::drawArchOpening(painter, winRect, winCol);
    }

    // Right distant stepped terrace
    const qreal rx = pShiftX * 0.75;
    QPolygonF rightTerrace;
    rightTerrace << QPointF(w * 0.81 + rx, horizonY)
                 << QPointF(w * 0.81 + rx, h * 0.77)
                 << QPointF(w * 0.85 + rx, h * 0.77)
                 << QPointF(w * 0.85 + rx, h * 0.71)
                 << QPointF(w * 0.90 + rx, h * 0.71)
                 << QPointF(w * 0.90 + rx, horizonY);
    painter.drawPolygon(rightTerrace);

    if (m_spireGlowR > 0.02) {
        QColor winCol = MonumentTheme::kWarmGold.lighter(120);
        winCol.setAlpha(static_cast<int>(54 * m_spireGlowR));
        const QRectF win1(w * 0.866 + rx, h * 0.742, w * 0.011, h * 0.022);
        const QRectF win2(w * 0.824 + rx, h * 0.798, w * 0.011, h * 0.022);
        MonumentTheme::drawArchOpening(painter, win1, winCol);
        MonumentTheme::drawArchOpening(painter, win2, winCol);
    }

    // 5. Whisper-pale mouse-interactive peripheral geometry (ultra-transparent astronomical relics)
    for (const WhisperMotif &m : m_motifs) {
        const QPointF pos(m.normX * w + m.offsetX, m.normY * h + m.offsetY);
        const qreal g = m.glow;
        const int lineAlpha = static_cast<int>(30 + 48 * g);
        const int fillAlpha = static_cast<int>(16 + 34 * g);

        // Faint astronomical sightline bridging nearby motif to cursor aura
        if (m_animated && g > 0.08 && m_pointerAlpha > 0.05) {
            QColor thread = MonumentTheme::kWarmGold;
            thread.setAlpha(static_cast<int>(42 * g * m_pointerAlpha));
            painter.setPen(QPen(thread, 0.85, Qt::SolidLine, Qt::RoundCap));
            painter.drawLine(pos, m_smoothPointer);
        }

        painter.save();
        painter.translate(pos);
        if (std::abs(m.tilt) > 0.05)
            painter.rotate(m.tilt);

        QColor stroke = (g > 0.25) ? MonumentTheme::kWarmGold : m_currentPalette.accent;
        stroke.setAlpha(lineAlpha);
        QColor fill = (g > 0.25) ? m_currentPalette.warmGlow : m_currentPalette.accentSoft;
        fill.setAlpha(fillAlpha);

        if (m.shape == 0) {
            // Translucent floating sacred diamond
            const qreal r = m.radius * (1.0 + 0.14 * g);
            QPolygonF dia;
            dia << QPointF(0, -r) << QPointF(r * 0.72, 0)
                << QPointF(0, r) << QPointF(-r * 0.72, 0);
            painter.setPen(QPen(stroke, 0.85));
            painter.setBrush(fill);
            painter.drawPolygon(dia);
        } else if (m.shape == 1) {
            // Hollow celestial orbit ring with tiny inner jewel
            const qreal r = m.radius * (1.0 + 0.16 * g);
            painter.setPen(QPen(stroke, 0.8));
            painter.setBrush(Qt::NoBrush);
            painter.drawEllipse(QPointF(0, 0), r, r);
            if (g > 0.05) {
                QColor dot = MonumentTheme::kWarmGold;
                dot.setAlpha(static_cast<int>(46 * g));
                painter.setPen(Qt::NoPen);
                painter.setBrush(dot);
                painter.drawEllipse(QPointF(0, 0), 1.8, 1.8);
            }
        } else if (m.shape == 2) {
            // Miniature ghost isometric stone cube
            const qreal hw = m.radius * 0.92;
            const qreal hh = hw * 0.52;
            const qreal ch = hw * 0.95;
            QColor cTop = m_currentPalette.blockTop;
            QColor cL = m_currentPalette.blockLeft;
            QColor cR = m_currentPalette.blockRight;
            QColor cOut = stroke;
            cTop.setAlpha(static_cast<int>(26 + 26 * g));
            cL.setAlpha(static_cast<int>(22 + 24 * g));
            cR.setAlpha(static_cast<int>(26 + 28 * g));
            cOut.setAlpha(static_cast<int>(18 + 26 * g));
            MonumentTheme::drawIsoPrism(painter, QPointF(0, -hh - ch * 0.45),
                                        hw, hh, ch, cTop, cL, cR, cOut);
        } else {
            // Hairline astronomical 4-point star
            const qreal r = m.radius * (1.0 + 0.22 * g);
            painter.setPen(QPen(stroke, 0.8, Qt::SolidLine, Qt::RoundCap));
            painter.drawLine(QPointF(-r, 0), QPointF(r, 0));
            painter.drawLine(QPointF(0, -r), QPointF(0, r));
            painter.setPen(Qt::NoPen);
            painter.setBrush(fill);
            painter.drawEllipse(QPointF(0, 0), 2.0, 2.0);
        }

        painter.restore();
    }

    // Tiny golden diamond resting on horizon center
    MonumentTheme::drawSacredDiamond(painter, QPointF(w * 0.5, horizonY), 3.2,
                                     MonumentTheme::kWarmGold.lighter(115),
                                     MonumentTheme::kWarmGold);
}

}  // namespace nonetgrid
