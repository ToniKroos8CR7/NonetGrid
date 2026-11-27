#pragma once

#include "core/model/Puzzle.h"
#include "theme/MonumentTheme.h"

#include <QPoint>
#include <QSet>
#include <QStringList>
#include <QVector>
#include <QWidget>

namespace nonetgrid {

/**
 * Paint-by-dragging authoring board: hold the left button and every cell the
 * cursor travels through flips between filled and empty (one flip per cell per
 * stroke, so a sweep never chatters). No clues, no rules — pure pattern input.
 */
class MapEditorWidget : public QWidget
{
    Q_OBJECT

public:
    explicit MapEditorWidget(QWidget *parent = nullptr);

    void setGridSize(int size);
    int gridSize() const;

    void setDifficulty(Difficulty difficulty);
    Difficulty difficulty() const;

    void setAnimationsEnabled(bool enabled);
    bool animationsEnabled() const;

    void clear();
    QStringList rows() const;
    void setRows(const QStringList &rows);
    int filledCount() const;

    QSize sizeHint() const override;

signals:
    void cellsChanged();

protected:
    void paintEvent(QPaintEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void leaveEvent(QEvent *event) override;

private:
    struct Geometry
    {
        double cell = 0.0;
        double gridX = 0.0;
        double gridY = 0.0;
    };

    Geometry computeGeometry() const;
    QPoint cellAt(const QPointF &position) const;
    void toggleAt(int row, int col);
    void paintFilledTile(QPainter &painter, const QRectF &cellRect) const;

    int m_size = 10;
    QVector<bool> m_cells;
    QSet<int> m_strokeVisited;
    bool m_painting = false;
    QPoint m_hover{-1, -1};
    Difficulty m_difficulty = Difficulty::Medium;
    ChapterPalette m_palette = MonumentTheme::coverPalette();
    bool m_animationsEnabled = true;
};

}  // namespace nonetgrid
