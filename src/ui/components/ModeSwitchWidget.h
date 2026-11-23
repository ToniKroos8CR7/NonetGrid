#pragma once

#include "theme/MonumentTheme.h"

#include <QWidget>

class QVariantAnimation;

namespace nonetgrid {

class ModeSwitchWidget : public QWidget
{
    Q_OBJECT

public:
    explicit ModeSwitchWidget(QWidget *parent = nullptr);

    void setCrossMode(bool crossMode, bool animate = true);
    bool isCrossMode() const;
    void setChapterPalette(const ChapterPalette &palette);
    void setAnimationsEnabled(bool enabled);

    QSize sizeHint() const override;

signals:
    void modeChanged(bool crossMode);

protected:
    void paintEvent(QPaintEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;

private:
    ChapterPalette m_palette;
    bool m_crossMode = false;
    bool m_animationsEnabled = true;
    qreal m_slide = 0.0;
    QVariantAnimation *m_slideAnim = nullptr;
};

}  // namespace nonetgrid
