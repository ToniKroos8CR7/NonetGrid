#include "referencepage.h"

#include <QMouseEvent>
#include <QPainter>

ReferencePage::ReferencePage(Mode mode, const QString &imagePath, QWidget *parent)
    : QWidget(parent), m_mode(mode), m_image(imagePath)
{
    setMouseTracking(true);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
}

void ReferencePage::setAvailableLevels(const QVector<bool> &available)
{
    m_available = available;
}

QRectF ReferencePage::imageRect() const
{
    if (m_mode != Level || m_image.isNull())
        return QRectF(rect());
    const double scale = qMin(width() / static_cast<double>(m_image.width()),
                              height() / static_cast<double>(m_image.height()));
    const double w = m_image.width() * scale;
    const double h = m_image.height() * scale;
    return QRectF((width() - w) / 2, (height() - h) / 2, w, h);
}

QPointF ReferencePage::normalizedPosition(const QPointF &position) const
{
    const QRectF area = imageRect();
    if (!area.contains(position))
        return {-1, -1};
    return {(position.x() - area.x()) / area.width(),
            (position.y() - area.y()) / area.height()};
}

int ReferencePage::levelAt(const QPointF &position) const
{
    if (position.y() < 0.40 || position.y() > 0.64)
        return -1;
    if (position.x() >= 0.10 && position.x() <= 0.36)
        return 0;
    if (position.x() > 0.36 && position.x() <= 0.64)
        return 1;
    if (position.x() > 0.64 && position.x() <= 0.92)
        return 2;
    return -1;
}

bool ReferencePage::isInteractive(const QPointF &position) const
{
    if (position.x() < 0 || position.y() < 0)
        return false;
    if (m_mode == Cover)
        return position.x() >= 0.14 && position.x() <= 0.86 &&
               position.y() >= 0.72 && position.y() <= 0.85;
    if (m_mode == Difficulty) {
        if (position.x() <= 0.18 && position.y() <= 0.12)
            return true;
        return position.x() >= 0.08 && position.x() <= 0.92 &&
               position.y() >= 0.31 && position.y() <= 0.86;
    }
    if (position.x() <= 0.18 && position.y() <= 0.18)
        return true;
    const int level = levelAt(position);
    if (level >= 0)
        return m_available.value(level, false);
    return position.x() >= 0.20 && position.x() <= 0.80 &&
           position.y() >= 0.76 && position.y() <= 0.95 && m_available.value(0, false);
}

void ReferencePage::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event)
    QPainter painter(this);
    painter.setRenderHint(QPainter::SmoothPixmapTransform);
    if (m_mode == Level && !m_image.isNull()) {
        const QImage sample = m_image.toImage();
        painter.fillRect(rect(), sample.pixelColor(sample.width() / 2, sample.height() - 1));
    }
    if (!m_image.isNull())
        painter.drawPixmap(imageRect(), m_image, QRectF(m_image.rect()));
}

void ReferencePage::mousePressEvent(QMouseEvent *event)
{
    if (event->button() != Qt::LeftButton)
        return;
    const QPointF position = normalizedPosition(event->position());
    if (!isInteractive(position))
        return;
    if (m_mode == Cover) {
        emit startRequested();
    } else if (m_mode == Difficulty) {
        if (position.x() <= 0.18 && position.y() <= 0.12) {
            emit backRequested();
            return;
        }
        int difficulty = -1;
        if (position.y() >= 0.31 && position.y() < 0.46)
            difficulty = 0;
        else if (position.y() < 0.595)
            difficulty = 1;
        else if (position.y() < 0.725)
            difficulty = 2;
        else
            difficulty = 3;
        emit difficultySelected(difficulty);
    } else {
        if (position.x() <= 0.18 && position.y() <= 0.18) {
            emit backRequested();
            return;
        }
        const int level = levelAt(position);
        if (level >= 0 && m_available.value(level, false))
            emit levelSelected(level);
        else if (position.y() >= 0.76 && m_available.value(0, false))
            emit levelSelected(0);
    }
}

void ReferencePage::mouseMoveEvent(QMouseEvent *event)
{
    setCursor(isInteractive(normalizedPosition(event->position())) ? Qt::PointingHandCursor
                                                                   : Qt::ArrowCursor);
}
