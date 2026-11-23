#pragma once

#include "core/model/Puzzle.h"
#include "theme/MonumentTheme.h"

#include <QVector>
#include <QWidget>

namespace nonetgrid {

class IsometricPreview : public QWidget
{
    Q_OBJECT

public:
    explicit IsometricPreview(QWidget *parent = nullptr);

    void setPuzzle(const Puzzle &puzzle);
    void setRevealed(bool revealed);
    void setIsometricMonument(bool isometric);
    void setElevationProgress(qreal progress);

    QSize sizeHint() const override;

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    void rebuildCubeSchedule();
    void paintFlatPreview(QPainter &painter, const QRectF &bounds, const ChapterPalette &pal) const;
    void paintIsometricSculpture(QPainter &painter, const QRectF &bounds, const ChapterPalette &pal) const;

    Puzzle m_puzzle;
    QVector<qreal> m_cubeStartTimes;
    bool m_revealed = false;
    bool m_isometric = false;
    qreal m_elevation = 1.0;
};

}  // namespace nonetgrid
