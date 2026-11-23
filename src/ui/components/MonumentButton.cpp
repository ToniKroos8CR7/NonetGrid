#include "ui/components/MonumentButton.h"

#include "audio/PianoAudioEngine.h"
#include "theme/MonumentCursor.h"

#include <QLinearGradient>
#include <QPainter>
#include <QRadialGradient>
#include <QVariantAnimation>

namespace nonetgrid {

MonumentButton::MonumentButton(const QString &text, Variant variant, QWidget *parent)
    : QAbstractButton(parent), m_variant(variant), m_palette(MonumentTheme::coverPalette())
{
    setText(text);
    setCursor(MonumentCursor::pointer());
    setAttribute(Qt::WA_Hover, true);

    connect(this, &QAbstractButton::clicked, this, [this] {
        if (m_clickSoundEnabled)
            PianoAudioEngine::instance().playUiClick();
    });

    m_hoverAnim = new QVariantAnimation(this);
    m_hoverAnim->setDuration(140);
    m_hoverAnim->setEasingCurve(QEasingCurve::OutCubic);
    connect(m_hoverAnim, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) {
        m_hover = v.toDouble();
        update();
    });

    m_echoAnim = new QVariantAnimation(this);
    m_echoAnim->setDuration(460);
    m_echoAnim->setStartValue(1.0);
    m_echoAnim->setEndValue(0.0);
    m_echoAnim->setEasingCurve(QEasingCurve::OutCubic);
    connect(m_echoAnim, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) {
        m_warmEcho = v.toDouble();
        update();
    });
}

void MonumentButton::setVariant(Variant variant)
{
    m_variant = variant;
    updateGeometry();
    update();
}

void MonumentButton::setMonumentIcon(MonumentIcon icon)
{
    m_icon = icon;
    m_hasIcon = true;
    updateGeometry();
    update();
}

void MonumentButton::clearMonumentIcon()
{
    m_hasIcon = false;
    updateGeometry();
    update();
}

void MonumentButton::setChapterPalette(const ChapterPalette &palette)
{
    m_palette = palette;
    update();
}

void MonumentButton::setFontSize(int pixelSize)
{
    m_fontPixelSize = pixelSize;
    updateGeometry();
    update();
}

void MonumentButton::setAnimationsEnabled(bool enabled)
{
    m_animationsEnabled = enabled;
    if (!enabled) {
        if (m_hoverAnim->state() == QAbstractAnimation::Running) {
            m_hoverAnim->stop();
            m_hover = underMouse() ? 1.0 : 0.0;
        }
        if (m_echoAnim->state() == QAbstractAnimation::Running) {
            m_echoAnim->stop();
            m_warmEcho = 0.0;
        }
        update();
    }
}

void MonumentButton::setClickSoundEnabled(bool enabled)
{
    m_clickSoundEnabled = enabled;
}

void MonumentButton::triggerWarmEcho()
{
    if (!m_animationsEnabled)
        return;
    m_echoAnim->stop();
    m_warmEcho = 1.0;
    m_echoAnim->start();
}

QSize MonumentButton::sizeHint() const
{
    if (m_variant == Variant::CircleStone)
        return {40, 40};
    if (m_variant == Variant::ToolbarItem)
        return {54, 48};

    const QFontMetrics fm(MonumentTheme::uiFont(m_fontPixelSize, QFont::DemiBold));
    const int textW = text().isEmpty() ? 0 : fm.horizontalAdvance(text());
    const int iconW = m_hasIcon ? 18 : 0;
    const int gap = (m_hasIcon && !text().isEmpty()) ? 8 : 0;
    return {qMax(84, textW + iconW + gap + 36), 44};
}

void MonumentButton::animateHover(qreal target)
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

void MonumentButton::enterEvent(QEnterEvent *event)
{
    QAbstractButton::enterEvent(event);
    if (isEnabled()) {
        animateHover(1.0);
        emit hoveredChanged(true);
    }
}

void MonumentButton::leaveEvent(QEvent *event)
{
    QAbstractButton::leaveEvent(event);
    animateHover(0.0);
    emit hoveredChanged(false);
}

void MonumentButton::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event)
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);

    const bool enabled = isEnabled();
    const qreal hover = enabled ? m_hover : 0.0;
    const qreal scale = (enabled && isDown()) ? 0.96 : 1.0;

    painter.translate(width() / 2.0, height() / 2.0);
    painter.scale(scale, scale);
    painter.translate(-width() / 2.0, -height() / 2.0);

    if (!enabled)
        painter.setOpacity(0.35);

    if (m_variant == Variant::ToolbarItem) {
        const QRectF body(2.0, 2.0, width() - 4.0, height() - 4.0);
        if (hover > 0.01) {
            QColor wash = m_palette.accent;
            wash.setAlpha(static_cast<int>(22 * hover));
            painter.setPen(Qt::NoPen);
            painter.setBrush(wash);
            painter.drawRoundedRect(body, 12.0, 12.0);
        }

        // Warm golden lantern echo bloom
        if (m_warmEcho > 0.01) {
            QRadialGradient echo(QPointF(body.center().x(), body.top() + 16.0), 22.0);
            echo.setColorAt(0.0, QColor(248, 218, 152, static_cast<int>(165 * m_warmEcho)));
            echo.setColorAt(0.55, QColor(197, 163, 107, static_cast<int>(68 * m_warmEcho)));
            echo.setColorAt(1.0, QColor(197, 163, 107, 0));
            painter.setPen(Qt::NoPen);
            painter.setBrush(echo);
            painter.drawEllipse(QPointF(body.center().x(), body.top() + 16.0), 22.0, 22.0);
        }

        const QColor fg = (m_warmEcho > 0.15) ? m_palette.warmGold.darker(115) : m_palette.inkPrimary;
        if (m_hasIcon) {
            const QRectF iconRect(body.center().x() - 9.0, body.top() + 6.0, 18.0, 18.0);
            MonumentTheme::drawIcon(painter, m_icon, iconRect, fg, 1.6);
        }
        if (!text().isEmpty()) {
            painter.setFont(MonumentTheme::uiFont(11, QFont::Medium));
            painter.setPen(hover > 0.2 ? m_palette.inkPrimary : m_palette.inkMuted);
            painter.drawText(QRectF(body.left(), body.bottom() - 16.0, body.width(), 15.0),
                             Qt::AlignCenter, text());
        }
        return;
    }

    const qreal pad = 4.0;
    const QRectF body(pad, pad, width() - pad * 2.0, height() - pad * 2.0);
    const qreal radius = body.height() / 2.0;

    if (m_variant == Variant::PrimaryMonument) {
        if (enabled) {
            MonumentTheme::drawSoftShadow(painter, body, radius, m_palette.accentDeep,
                                          10.0 + 4.0 * hover, 3.0);
        }
        QLinearGradient grad(body.topLeft(), body.bottomRight());
        grad.setColorAt(0.0, m_palette.accent.lighter(104 + static_cast<int>(8 * hover)));
        grad.setColorAt(1.0, m_palette.accentDeep.lighter(104 + static_cast<int>(8 * hover)));
        painter.setPen(QPen(QColor(255, 252, 248, 120), 0.9));
        painter.setBrush(grad);
        painter.drawRoundedRect(body, radius, radius);
    } else {
        if (enabled) {
            MonumentTheme::drawSoftShadow(painter, body, radius, MonumentTheme::kInkDark,
                                          6.0 + 3.0 * hover, 2.5);
        }
        QColor fill = m_palette.surface;
        fill.setAlpha(static_cast<int>(188 + 46 * hover));
        painter.setBrush(fill);
        QColor stroke = m_palette.hairline;
        stroke.setAlpha(static_cast<int>(70 + 80 * hover));
        painter.setPen(QPen(stroke, 1.0));
        painter.drawRoundedRect(body, radius, radius);
    }

    const QColor fgColor = (m_variant == Variant::PrimaryMonument)
                               ? MonumentTheme::kWarmWhite
                               : m_palette.inkPrimary;
    const QFont font = MonumentTheme::uiFont(m_fontPixelSize, QFont::DemiBold);
    painter.setFont(font);
    const QFontMetrics fm(font);

    const qreal iconSize = (m_variant == Variant::CircleStone || text().isEmpty())
                               ? qMin(body.width(), body.height()) * 0.44
                               : 15.5;

    if (m_hasIcon && text().isEmpty()) {
        const QRectF iconRect(body.center().x() - iconSize / 2.0,
                              body.center().y() - iconSize / 2.0,
                              iconSize, iconSize);
        MonumentTheme::drawIcon(painter, m_icon, iconRect, fgColor, 1.65);
    } else if (m_hasIcon) {
        const int textW = fm.horizontalAdvance(text());
        const qreal gap = 8.0;
        const qreal totalW = iconSize + gap + textW;
        const qreal startX = body.center().x() - totalW / 2.0;

        const QRectF iconRect(startX, body.center().y() - iconSize / 2.0, iconSize, iconSize);
        MonumentTheme::drawIcon(painter, m_icon, iconRect, fgColor, 1.65);

        painter.setPen(fgColor);
        const QRectF textRect(startX + iconSize + gap, body.top(), textW + 4, body.height());
        painter.drawText(textRect, Qt::AlignLeft | Qt::AlignVCenter, text());
    } else {
        painter.setPen(fgColor);
        painter.drawText(body, Qt::AlignCenter, text());
    }
}

}  // namespace nonetgrid
