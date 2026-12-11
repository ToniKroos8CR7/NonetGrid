#include "ui/components/ProgressStrip.h"

#include <QPainter>
#include <QVariantAnimation>

#include <algorithm>

namespace nonetgrid {

ProgressStrip::ProgressStrip(QWidget *parent)
    : QWidget(parent)
{
    setFixedHeight(22);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);

    m_anim = new QVariantAnimation(this);
    m_anim->setDuration(180);
    m_anim->setEasingCurve(QEasingCurve::OutCubic);
    connect(m_anim, &QVariantAnimation::valueChanged, this, [this](const QVariant &value) {
        m_ratio = value.toDouble();
        update();
    });
}

void ProgressStrip::setChapterPalette(const ChapterPalette &palette)
{
    m_palette = palette;
    update();
}

void ProgressStrip::setAnimationsEnabled(bool enabled)
{
    m_animationsEnabled = enabled;
    if (!enabled) {
        m_anim->stop();
        m_ratio = m_target;
        update();
    }
}

void ProgressStrip::setPercent(int percent, const QString &prefix)
{
    m_percentMode = true;
    m_prefix = prefix;
    m_percent = qBound(0, percent, 100);

    const qreal target = static_cast<qreal>(m_percent) / 100.0;
    m_target = target;
    if (!m_animationsEnabled || !isVisible()) {
        m_anim->stop();
        m_ratio = target;
        update();
        return;
    }
    animateTo(target);
}

void ProgressStrip::setProgress(int correct, int total)
{
    m_percentMode = false;
    m_correct = qMax(0, correct);
    m_total = qMax(0, total);
    const qreal target = m_total > 0 ? static_cast<qreal>(std::clamp(m_correct, 0, m_total))
                                           / static_cast<qreal>(m_total)
                                     : 0.0;
    m_target = target;
    if (!m_animationsEnabled || !isVisible()) {
        m_anim->stop();
        m_ratio = target;
        update();
        return;
    }
    animateTo(target);
}

void ProgressStrip::animateTo(qreal target)
{
    m_anim->stop();
    m_anim->setStartValue(m_ratio);
    m_anim->setEndValue(target);
    m_anim->start();
}

QSize ProgressStrip::sizeHint() const
{
    return QSize(320, 22);
}

void ProgressStrip::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event)
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);

    const int percent = m_total > 0 ? qRound(m_target * 100.0) : 0;
    const QString text = m_percentMode
                             ? QStringLiteral("%1 %2%").arg(m_prefix).arg(m_percent)
                             : QStringLiteral("%1/%2 · %3%")
                                   .arg(m_correct)
                                   .arg(m_total)
                                   .arg(percent);

    QFont font = MonumentTheme::tabularFont(11, QFont::Normal);
    painter.setFont(font);
    const QFontMetrics metrics(font);
    const int textWidth = metrics.horizontalAdvance(text) + 6;

    const QRectF textRect(0.0, 0.0, textWidth, height());
    painter.setPen(m_palette.inkMuted);
    painter.drawText(textRect, Qt::AlignLeft | Qt::AlignVCenter, text);

    const qreal barLeft = textWidth + 4.0;
    const qreal barWidth = std::max(0.0, width() - barLeft);
    if (barWidth < 8.0)
        return;

    const QRectF track(barLeft, (height() - 8.0) * 0.5, barWidth, 8.0);
    painter.setPen(Qt::NoPen);
    QColor trackCol = m_palette.hairline;
    trackCol.setAlpha(120);
    painter.setBrush(trackCol);
    painter.drawRoundedRect(track, 4.0, 4.0);

    const qreal fillWidth = track.width() * std::clamp(m_ratio, 0.0, 1.0);
    if (fillWidth <= 0.5)
        return;

    const QRectF fill(track.left(), track.top(), fillWidth, track.height());
    QLinearGradient gradient(fill.topLeft(), fill.topRight());
    gradient.setColorAt(0.0, m_palette.accent.lighter(112));
    gradient.setColorAt(1.0, m_palette.accentDeep.lighter(104));
    painter.setBrush(gradient);
    painter.drawRoundedRect(fill, 4.0, 4.0);
}

}  // namespace nonetgrid
