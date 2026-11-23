#include "ui/overlays/OverlayBase.h"

#include "ui/components/MonumentCard.h"

#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QVBoxLayout>

namespace nonetgrid {

OverlayBase::OverlayBase(QWidget *parent)
    : QWidget(parent)
{
    setFocusPolicy(Qt::StrongFocus);
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(32, 32, 32, 32);

    m_card = new MonumentCard;
    m_card->setCornerRadius(26.0);
    m_card->setOpacityScale(1.32);
    m_card->setMaximumWidth(390);
    m_card->setMinimumWidth(330);

    root->addStretch();
    root->addWidget(m_card, 0, Qt::AlignCenter);
    root->addStretch();
}

MonumentCard *OverlayBase::card() const
{
    return m_card;
}

void OverlayBase::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event)
    QPainter painter(this);
    painter.fillRect(rect(), QColor(44, 40, 68, 126));
}

void OverlayBase::mousePressEvent(QMouseEvent *event)
{
    if (!m_card->geometry().contains(event->position().toPoint())) {
        emit closed();
        event->accept();
        return;
    }
    QWidget::mousePressEvent(event);
}

void OverlayBase::keyPressEvent(QKeyEvent *event)
{
    if (event->key() == Qt::Key_Escape) {
        emit closed();
        event->accept();
        return;
    }
    QWidget::keyPressEvent(event);
}

}  // namespace nonetgrid
