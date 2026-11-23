#include "ui/components/MonumentCard.h"

#include "theme/MonumentCursor.h"

#include <QMouseEvent>
#include <QPainter>
#include <QVariantAnimation>

namespace nonetgrid {

MonumentCard::MonumentCard(QWidget *parent)
    : QWidget(parent), m_palette(MonumentTheme::coverPalette())
{
    m_hoverAnim = new QVariantAnimation(this);
    m_hoverAnim->setDuration(190);
    m_hoverAnim->setEasingCurve(QEasingCurve::OutCubic);
    connect(m_hoverAnim, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) {
        m_hover = v.toDouble();
        update();
    });
}

void MonumentCard::setChapterPalette(const ChapterPalette &palette)
{
    m_palette = palette;
    update();
}

void MonumentCard::setCornerRadius(qreal radius)
{
    m_radius = radius;
    update();
}

void MonumentCard::setOpacityScale(qreal scale)
{
    m_opacityScale = scale;
    update();
}

void MonumentCard::setAnimationsEnabled(bool enabled)
{
    m_animationsEnabled = enabled;
    if (!enabled && m_hoverAnim->state() == QAbstractAnimation::Running) {
        m_hoverAnim->stop();
        m_hover = underMouse() ? 1.0 : 0.0;
        update();
    }
}

void MonumentCard::setInteractive(bool interactive)
{
    m_interactive = interactive;
    setCursor(interactive ? MonumentCursor::pointer() : MonumentCursor::arrow());
}

void MonumentCard::setSelected(bool selected)
{
    if (m_selected == selected)
        return;
    m_selected = selected;
    update();
}

bool MonumentCard::isSelected() const
{
    return m_selected;
}

void MonumentCard::animateHoverTo(qreal target)
{
    if (!m_animationsEnabled) {
        m_hoverAnim->stop();
        m_hover = target;
        update();
        return;
    }
    m_hoverAnim->stop();
    m_hoverAnim->setStartValue(m_hover);
    m_hoverAnim->setEndValue(target);
    m_hoverAnim->start();
}

void MonumentCard::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event)
    QPainter painter(this);
    const QRectF cardRect(8.0, 6.0, width() - 16.0, height() - 16.0);
    MonumentTheme::drawAiryPanel(painter, cardRect, m_radius, m_palette, m_hover,
                                 m_selected, m_opacityScale);
}

void MonumentCard::enterEvent(QEnterEvent *event)
{
    QWidget::enterEvent(event);
    if (m_interactive)
        animateHoverTo(1.0);
}

void MonumentCard::leaveEvent(QEvent *event)
{
    QWidget::leaveEvent(event);
    m_pressed = false;
    if (m_interactive)
        animateHoverTo(0.0);
}

void MonumentCard::mousePressEvent(QMouseEvent *event)
{
    if (m_interactive && event->button() == Qt::LeftButton) {
        m_pressed = true;
        event->accept();
        return;
    }
    QWidget::mousePressEvent(event);
}

void MonumentCard::mouseReleaseEvent(QMouseEvent *event)
{
    if (m_interactive && m_pressed && event->button() == Qt::LeftButton) {
        m_pressed = false;
        if (rect().contains(event->position().toPoint()))
            emit clicked();
        event->accept();
        return;
    }
    m_pressed = false;
    QWidget::mouseReleaseEvent(event);
}

void MonumentCard::mouseDoubleClickEvent(QMouseEvent *event)
{
    if (m_interactive && event->button() == Qt::LeftButton) {
        emit doubleClicked();
        event->accept();
        return;
    }
    QWidget::mouseDoubleClickEvent(event);
}

}  // namespace nonetgrid
