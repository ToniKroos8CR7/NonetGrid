#pragma once

#include "theme/MonumentTheme.h"

#include <QAbstractButton>

class QVariantAnimation;

namespace nonetgrid {

class MonumentButton : public QAbstractButton
{
    Q_OBJECT

public:
    enum class Variant {
        PrimaryMonument,
        StoneVellum,
        CircleStone,
        ToolbarItem
    };

    explicit MonumentButton(const QString &text = QString(),
                            Variant variant = Variant::StoneVellum,
                            QWidget *parent = nullptr);

    void setVariant(Variant variant);
    void setMonumentIcon(MonumentIcon icon);
    void clearMonumentIcon();
    void setChapterPalette(const ChapterPalette &palette);
    void setFontSize(int pixelSize);
    void setAnimationsEnabled(bool enabled);
    void setClickSoundEnabled(bool enabled);
    void triggerWarmEcho();

    QSize sizeHint() const override;

signals:
    void hoveredChanged(bool hovered);

protected:
    void paintEvent(QPaintEvent *event) override;
    void enterEvent(QEnterEvent *event) override;
    void leaveEvent(QEvent *event) override;

private:
    void animateHover(qreal target);

    Variant m_variant = Variant::StoneVellum;
    MonumentIcon m_icon = MonumentIcon::Play;
    bool m_hasIcon = false;
    ChapterPalette m_palette;
    int m_fontPixelSize = 15;
    qreal m_hover = 0.0;
    qreal m_warmEcho = 0.0;
    bool m_animationsEnabled = true;
    bool m_clickSoundEnabled = true;
    QVariantAnimation *m_hoverAnim = nullptr;
    QVariantAnimation *m_echoAnim = nullptr;
};

}  // namespace nonetgrid
