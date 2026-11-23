#pragma once

#include "core/session/GameSession.h"
#include "theme/MonumentTheme.h"

#include <QElapsedTimer>
#include <QPoint>
#include <QPointF>
#include <QString>
#include <QVector>
#include <QWidget>

class QTimer;

namespace nonetgrid {

class BoardWidget : public QWidget
{
    Q_OBJECT

public:
    explicit BoardWidget(GameSession *session, QWidget *parent = nullptr);

    void setCrossMode(bool crossMode);
    bool crossMode() const;
    void setCrosshairEnabled(bool enabled);
    bool crosshairEnabled() const;
    void setAnimationsEnabled(bool enabled);
    bool animationsEnabled() const;
    void setClueOpacity(qreal opacity);
    qreal clueOpacity() const;
    void flashHintCell(int row, int col);

    QSize sizeHint() const override;

protected:
    void paintEvent(QPaintEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void leaveEvent(QEvent *event) override;

private:
    struct BoardGeometry {
        double cell = 0.0;
        double leftHeader = 0.0;
        double topHeader = 0.0;
        double gridX = 0.0;
        double gridY = 0.0;
        int clueFontPx = 12;
    };

    struct CellAnim {
        CellState from = CellState::Unknown;
        CellState to = CellState::Unknown;
        qreal elapsedMs = 0.0;
        qreal durationMs = 140.0;
        bool active = false;
    };

    BoardGeometry computeGeometry() const;
    QPoint cellAt(const QPointF &position) const;
    void syncFromSession();
    void updateBoardCursor();
    void tickAnimations();
    void ensureTicking();
    void paintStoneTile(QPainter &painter, const QRectF &cellRect, qreal cellSize,
                        const ChapterPalette &pal, qreal scale, qreal alpha, bool solved) const;
    void paintCrossStrokes(QPainter &painter, const QRectF &cellRect, qreal cellSize,
                           const ChapterPalette &pal, qreal progress, qreal alpha) const;

    GameSession *m_session = nullptr;
    QString m_loadedPuzzleId;
    int m_loadedSize = 0;

    QVector<CellState> m_knownCells;
    QVector<CellAnim> m_cellAnims;
    QVector<qreal> m_rowSatAnim;
    QVector<qreal> m_colSatAnim;
    QVector<bool> m_rowSatTarget;
    QVector<bool> m_colSatTarget;

    bool m_crossMode = false;
    bool m_crosshairEnabled = true;
    bool m_animationsEnabled = true;
    bool m_dragging = false;
    CellState m_dragState = CellState::Filled;
    QPoint m_lastCell{-1, -1};
    QPoint m_hoverCell{-1, -1};

    QPoint m_hintCell{-1, -1};
    qreal m_hintElapsedMs = 0.0;
    qreal m_hintDurationMs = 520.0;
    bool m_hintActive = false;

    qreal m_clueOpacity = 1.0;

    QTimer *m_tickTimer = nullptr;
    QElapsedTimer m_frameClock;
};

}  // namespace nonetgrid
