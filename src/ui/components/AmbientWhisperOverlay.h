#pragma once

#include "theme/MonumentTheme.h"

#include <QElapsedTimer>
#include <QPointF>
#include <QVector>
#include <QWidget>

class QTimer;

namespace nonetgrid {

// Feather-light, click-through overlay rendering ultra-pale, high-transparency
// cursor ripples and dissolving geometric dust specks during play.
// Stops its tick timer completely when idle (0% idle CPU).
class AmbientWhisperOverlay : public QWidget
{
    Q_OBJECT

public:
    explicit AmbientWhisperOverlay(QWidget *parent = nullptr);

    void setChapterPalette(const ChapterPalette &palette);
    void setAnimationsEnabled(bool enabled);

    void addMoveMote(const QPointF &pos);
    void addClickRipple(const QPointF &pos, bool warmGoldAccent = false);

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    struct Ripple {
        QPointF pos;
        qreal elapsedMs = 0.0;
        qreal durationMs = 560.0;
        qreal maxRadius = 32.0;
        bool warmGold = false;
    };

    struct TrailMote {
        QPointF pos;
        QPointF vel;
        qreal elapsedMs = 0.0;
        qreal durationMs = 380.0;
        qreal size = 2.4;
        bool hollow = false;
    };

    void ensureTicking();
    void tick();

    ChapterPalette m_palette;
    bool m_animationsEnabled = true;

    QVector<Ripple> m_ripples;
    QVector<TrailMote> m_motes;
    QPointF m_lastMotePos{-1000.0, -1000.0};
    int m_moteCounter = 0;

    QTimer *m_tickTimer = nullptr;
    QElapsedTimer m_frameClock;
};

}  // namespace nonetgrid
