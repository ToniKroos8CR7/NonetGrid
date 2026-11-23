#pragma once

#include "theme/MonumentTheme.h"

#include <QElapsedTimer>
#include <QPointF>
#include <QVector>
#include <QWidget>

class QTimer;
class QVariantAnimation;

namespace nonetgrid {

class MonumentBackdrop : public QWidget
{
    Q_OBJECT

public:
    explicit MonumentBackdrop(QWidget *parent = nullptr);

    void setAnimated(bool animated);
    bool isAnimated() const;
    void setPalette(const ChapterPalette &palette, bool immediate = false);
    const ChapterPalette &currentPalette() const;

    // Gentle cursor-responsive peripheral geometry (whisper-pale & high transparency)
    void notifyPointerMove(const QPointF &pos);
    void notifyPointerLeave();
    void notifyPointerClick(const QPointF &pos);

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    struct WhisperMotif {
        qreal normX = 0.0;
        qreal normY = 0.0;
        qreal radius = 6.0;
        int shape = 0;  // 0 = diamond, 1 = celestial ring, 2 = mini iso prism, 3 = hairline cross
        qreal offsetX = 0.0;
        qreal offsetY = 0.0;
        qreal velX = 0.0;
        qreal velY = 0.0;
        qreal glow = 0.0;
        qreal tilt = 0.0;
    };

    void initMotifs();
    void ensureInteractiveTick();
    void tickInteractive();

    ChapterPalette m_fromPalette;
    ChapterPalette m_targetPalette;
    ChapterPalette m_currentPalette;

    QVariantAnimation *m_paletteAnim = nullptr;
    QTimer *m_interactTimer = nullptr;
    QElapsedTimer m_frameClock;

    QVector<WhisperMotif> m_motifs;
    QPointF m_pointerPos{-1000.0, -1000.0};
    QPointF m_smoothPointer{-1000.0, -1000.0};
    bool m_pointerInside = false;
    qreal m_pointerAlpha = 0.0;
    qreal m_spireGlowL = 0.0;
    qreal m_spireGlowR = 0.0;
    bool m_animated = true;
};

}  // namespace nonetgrid
