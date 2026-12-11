#pragma once

#include "theme/MonumentTheme.h"

#include <QWidget>

class QVariantAnimation;

namespace nonetgrid {

/// Slim cell-accuracy bar: "correctly filled / target cells · percent".
class ProgressStrip : public QWidget
{
    Q_OBJECT

public:
    explicit ProgressStrip(QWidget *parent = nullptr);

    void setChapterPalette(const ChapterPalette &palette);
    void setAnimationsEnabled(bool enabled);
    void setProgress(int correct, int total);

    QSize sizeHint() const override;

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    void animateTo(qreal target);

    ChapterPalette m_palette = MonumentTheme::coverPalette();
    QVariantAnimation *m_anim = nullptr;
    qreal m_ratio = 0.0;
    qreal m_target = 0.0;
    int m_correct = 0;
    int m_total = 0;
    bool m_animationsEnabled = true;
};

}  // namespace nonetgrid
