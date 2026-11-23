#pragma once

#include "theme/MonumentTheme.h"

#include <QWidget>

class QVariantAnimation;

namespace nonetgrid {

class MonumentCard : public QWidget
{
    Q_OBJECT

public:
    explicit MonumentCard(QWidget *parent = nullptr);

    void setChapterPalette(const ChapterPalette &palette);
    void setCornerRadius(qreal radius);
    void setOpacityScale(qreal scale);
    void setAnimationsEnabled(bool enabled);
    void setInteractive(bool interactive);
    void setSelected(bool selected);
    bool isSelected() const;

signals:
    void clicked();
    void doubleClicked();

protected:
    void paintEvent(QPaintEvent *event) override;
    void enterEvent(QEnterEvent *event) override;
    void leaveEvent(QEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void mouseDoubleClickEvent(QMouseEvent *event) override;

private:
    void animateHoverTo(qreal target);

    ChapterPalette m_palette;
    qreal m_radius = 20.0;
    qreal m_opacityScale = 1.0;
    qreal m_hover = 0.0;
    bool m_interactive = false;
    bool m_selected = false;
    bool m_pressed = false;
    bool m_animationsEnabled = true;
    QVariantAnimation *m_hoverAnim = nullptr;
};

}  // namespace nonetgrid
