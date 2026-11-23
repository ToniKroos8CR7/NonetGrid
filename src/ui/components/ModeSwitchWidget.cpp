#include "ui/components/ModeSwitchWidget.h"

#include "audio/PianoAudioEngine.h"
#include "theme/MonumentCursor.h"

#include <QMouseEvent>
#include <QPainter>
#include <QVariantAnimation>

namespace nonetgrid {

ModeSwitchWidget::ModeSwitchWidget(QWidget *parent)
    : QWidget(parent), m_palette(MonumentTheme::coverPalette())
{
    setCursor(MonumentCursor::pointer());
    setFixedSize(156, 42);
    setToolTip(QStringLiteral("填色：标记应填满的格子；排除：用叉号标记空格（也可在棋盘上右键快速反向标记）"));

    m_slideAnim = new QVariantAnimation(this);
    m_slideAnim->setDuration(150);
    m_slideAnim->setEasingCurve(QEasingCurve::OutCubic);
    connect(m_slideAnim, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) {
        m_slide = v.toDouble();
        update();
    });
}

void ModeSwitchWidget::setCrossMode(bool crossMode, bool animate)
{
    if (m_crossMode == crossMode)
        return;
    m_crossMode = crossMode;
    const qreal target = m_crossMode ? 1.0 : 0.0;

    if (animate && m_animationsEnabled) {
        m_slideAnim->stop();
        m_slideAnim->setStartValue(m_slide);
        m_slideAnim->setEndValue(target);
        m_slideAnim->start();
    } else {
        m_slideAnim->stop();
        m_slide = target;
        update();
    }
}

bool ModeSwitchWidget::isCrossMode() const
{
    return m_crossMode;
}

void ModeSwitchWidget::setChapterPalette(const ChapterPalette &palette)
{
    m_palette = palette;
    update();
}

void ModeSwitchWidget::setAnimationsEnabled(bool enabled)
{
    m_animationsEnabled = enabled;
    if (!enabled && m_slideAnim->state() == QAbstractAnimation::Running) {
        m_slideAnim->stop();
        m_slide = m_crossMode ? 1.0 : 0.0;
        update();
    }
}

QSize ModeSwitchWidget::sizeHint() const
{
    return {156, 42};
}

void ModeSwitchWidget::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event)
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);

    const QRectF track(1.0, 2.0, width() - 2.0, height() - 4.0);
    const qreal r = track.height() * 0.5;

    // Subtle recessed track
    QColor trackBg = m_palette.accentSoft;
    trackBg.setAlpha(95);
    painter.setPen(QPen(m_palette.hairline, 0.9));
    painter.setBrush(trackBg);
    painter.drawRoundedRect(track, r, r);

    // Smooth sliding pill thumb
    const qreal inset = 3.0;
    const qreal segW = (track.width() - inset * 2.0) * 0.5;
    const qreal thumbX = track.left() + inset + segW * m_slide;
    const QRectF thumb(thumbX, track.top() + inset, segW, track.height() - inset * 2.0);
    const qreal tr = thumb.height() * 0.5;

    painter.setPen(Qt::NoPen);
    painter.setBrush(m_palette.accent);
    painter.drawRoundedRect(thumb, tr, tr);

    // Left segment (填色) and Right segment (排除)
    auto drawSegment = [&](const QRectF &seg, MonumentIcon icon, const QString &label, qreal activeWeight) {
        const QColor fg = (activeWeight > 0.5) ? MonumentTheme::kWarmWhite : m_palette.inkPrimary;
        const QFont font = MonumentTheme::uiFont(12, QFont::DemiBold);
        painter.setFont(font);
        const QFontMetrics fm(font);
        const int tw = fm.horizontalAdvance(label);
        const qreal iconSz = 14.0;
        const qreal gap = 5.0;
        const qreal startX = seg.center().x() - (iconSz + gap + tw) * 0.5;

        MonumentTheme::drawIcon(painter, icon,
                                QRectF(startX, seg.center().y() - iconSz * 0.5, iconSz, iconSz),
                                fg, 1.55);
        painter.setPen(fg);
        painter.drawText(QRectF(startX + iconSz + gap, seg.top(), tw + 4, seg.height()),
                         Qt::AlignLeft | Qt::AlignVCenter, label);
    };

    const QRectF leftSeg(track.left() + inset, track.top(), segW, track.height());
    const QRectF rightSeg(track.left() + inset + segW, track.top(), segW, track.height());
    drawSegment(leftSeg, MonumentIcon::FillTile, QStringLiteral("填色"), 1.0 - m_slide);
    drawSegment(rightSeg, MonumentIcon::CrossMark, QStringLiteral("排除"), m_slide);
}

void ModeSwitchWidget::mousePressEvent(QMouseEvent *event)
{
    if (event->button() != Qt::LeftButton)
        return;
    const bool clickedCross = (event->position().x() >= width() * 0.5);
    if (clickedCross != m_crossMode) {
        PianoAudioEngine::instance().playUiClick();
        setCrossMode(clickedCross, true);
        emit modeChanged(m_crossMode);
    }
    event->accept();
}

}  // namespace nonetgrid
