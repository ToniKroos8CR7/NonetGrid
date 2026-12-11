#include "ui/overlays/SettingsOverlay.h"

#include "audio/PianoAudioEngine.h"
#include "core/storage/ProgressStore.h"
#include "theme/MonumentCursor.h"
#include "theme/MonumentTheme.h"
#include "ui/components/MonumentButton.h"
#include "ui/components/MonumentCard.h"

#include <QAbstractButton>
#include <QHBoxLayout>
#include <QLabel>
#include <QPainter>
#include <QVBoxLayout>
#include <QVariantAnimation>

namespace nonetgrid {

class PillSwitch : public QAbstractButton
{
public:
    explicit PillSwitch(const ChapterPalette &pal, QWidget *parent = nullptr)
        : QAbstractButton(parent), m_pal(pal)
    {
        setCheckable(true);
        setCursor(MonumentCursor::pointer());
        setFixedSize(46, 26);

        m_anim = new QVariantAnimation(this);
        m_anim->setDuration(170);
        m_anim->setEasingCurve(QEasingCurve::OutCubic);
        connect(m_anim, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) {
            m_pos = v.toDouble();
            update();
        });
        connect(this, &QAbstractButton::toggled, this, [this](bool on) {
            m_anim->stop();
            m_anim->setStartValue(m_pos);
            m_anim->setEndValue(on ? 1.0 : 0.0);
            m_anim->start();
        });
    }

    void setCheckedInstant(bool on)
    {
        m_anim->stop();
        blockSignals(true);
        setChecked(on);
        blockSignals(false);
        m_pos = on ? 1.0 : 0.0;
        update();
    }

protected:
    void paintEvent(QPaintEvent *event) override
    {
        Q_UNUSED(event)
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);

        const QRectF track(1, 1, width() - 2, height() - 2);
        const qreal r = track.height() * 0.5;

        QColor offCol(176, 168, 190, 120);
        QColor onCol = m_pal.accent;
        QColor trackCol(
            static_cast<int>(offCol.red() * (1.0 - m_pos) + onCol.red() * m_pos),
            static_cast<int>(offCol.green() * (1.0 - m_pos) + onCol.green() * m_pos),
            static_cast<int>(offCol.blue() * (1.0 - m_pos) + onCol.blue() * m_pos),
            static_cast<int>(offCol.alpha() * (1.0 - m_pos) + 235 * m_pos));

        painter.setPen(Qt::NoPen);
        painter.setBrush(trackCol);
        painter.drawRoundedRect(track, r, r);

        const qreal knobR = r - 3.0;
        const qreal knobX = track.left() + r + (track.width() - track.height()) * m_pos;
        painter.setBrush(QColor(255, 253, 250));
        painter.drawEllipse(QPointF(knobX, track.center().y()), knobR, knobR);
    }

private:
    ChapterPalette m_pal;
    qreal m_pos = 0.0;
    QVariantAnimation *m_anim = nullptr;
};

SettingsOverlay::SettingsOverlay(ProgressStore *progressStore, QWidget *parent)
    : OverlayBase(parent), m_progressStore(progressStore)
{
    const ChapterPalette pal = MonumentTheme::coverPalette();
    card()->setChapterPalette(pal);

    auto *layout = new QVBoxLayout(card());
    layout->setContentsMargins(26, 22, 26, 24);
    layout->setSpacing(14);

    auto *header = new QHBoxLayout;
    auto *leftPad = new QWidget;
    leftPad->setFixedSize(36, 36);

    auto *title = new QLabel(QStringLiteral("设 置"));
    title->setFont(MonumentTheme::uiFont(18, QFont::Medium));
    title->setStyleSheet(QStringLiteral("color: %1; letter-spacing: 6px;")
                             .arg(pal.inkPrimary.name()));

    auto *closeBtn = new MonumentButton(QString(), MonumentButton::Variant::CircleStone);
    closeBtn->setFixedSize(36, 36);
    closeBtn->setMonumentIcon(MonumentIcon::Close);
    closeBtn->setChapterPalette(pal);

    header->addWidget(leftPad);
    header->addStretch();
    header->addWidget(title);
    header->addStretch();
    header->addWidget(closeBtn);
    layout->addLayout(header);

    auto addToggleRow = [&](const QString &name, PillSwitch *&outSwitch) {
        auto *row = new QHBoxLayout;
        row->setContentsMargins(4, 4, 4, 4);
        auto *lbl = new QLabel(name);
        lbl->setFont(MonumentTheme::uiFont(14, QFont::Medium));
        lbl->setStyleSheet(QStringLiteral("color: %1;").arg(pal.inkPrimary.name()));
        outSwitch = new PillSwitch(pal);
        row->addWidget(lbl);
        row->addStretch();
        row->addWidget(outSwitch);
        layout->addLayout(row);
    };

    addToggleRow(QStringLiteral("自动标 ×"), m_autoCrossSwitch);
    addToggleRow(QStringLiteral("行列高亮"), m_crosshairSwitch);
    addToggleRow(QStringLiteral("装饰动效"), m_backdropAnimSwitch);
    addToggleRow(QStringLiteral("钢琴音效"), m_soundSwitch);

    layout->addSpacing(4);
    m_resetProgBtn = new MonumentButton(QStringLiteral("重置纪录"),
                                        MonumentButton::Variant::StoneVellum);
    m_resetProgBtn->setChapterPalette(pal);
    m_resetProgBtn->setFontSize(14);
    m_resetProgBtn->setFixedSize(160, 40);
    layout->addWidget(m_resetProgBtn, 0, Qt::AlignCenter);

    syncFromStore();

    connect(closeBtn, &MonumentButton::clicked, this, &OverlayBase::closed);
    connect(m_autoCrossSwitch, &QAbstractButton::toggled, this, [this](bool on) {
        PianoAudioEngine::instance().playUiClick();
        if (m_progressStore)
            m_progressStore->setAutoCross(on);
    });
    connect(m_crosshairSwitch, &QAbstractButton::toggled, this, [this](bool on) {
        PianoAudioEngine::instance().playUiClick();
        if (m_progressStore)
            m_progressStore->setCrosshairHighlight(on);
    });
    connect(m_backdropAnimSwitch, &QAbstractButton::toggled, this, [this](bool on) {
        PianoAudioEngine::instance().playUiClick();
        if (m_progressStore)
            m_progressStore->setAnimatedBackdrop(on);
    });
    connect(m_soundSwitch, &QAbstractButton::toggled, this, [this](bool on) {
        PianoAudioEngine::instance().setEnabled(on);
        if (on)
            PianoAudioEngine::instance().playUiClick();
        if (m_progressStore)
            m_progressStore->setSoundEnabled(on);
    });
    connect(m_resetProgBtn, &MonumentButton::clicked, this, [this] {
        if (!m_resetEnabled)
            return;
        if (m_progressStore) {
            m_progressStore->resetAllProgress();
            m_resetProgBtn->setText(QStringLiteral("已重置"));
        }
    });
}

void SettingsOverlay::setResetEnabled(bool enabled)
{
    m_resetEnabled = enabled;
    if (!m_resetProgBtn)
        return;
    m_resetProgBtn->setEnabled(enabled);
    m_resetProgBtn->setText(enabled ? QStringLiteral("重置纪录")
                                    : QStringLiteral("对局中不可重置"));
    m_resetProgBtn->setToolTip(enabled ? QString()
                                       : QStringLiteral("对局进行中，结束后才能重置纪录"));
}

void SettingsOverlay::syncFromStore()
{
    m_resetProgBtn->setText(m_resetEnabled ? QStringLiteral("重置纪录")
                                           : QStringLiteral("对局中不可重置"));
    if (!m_progressStore)
        return;
    const AppSettings s = m_progressStore->settings();
    m_autoCrossSwitch->setCheckedInstant(s.autoCross);
    m_crosshairSwitch->setCheckedInstant(s.crosshairHighlight);
    m_backdropAnimSwitch->setCheckedInstant(s.animatedBackdrop);
    m_soundSwitch->setCheckedInstant(s.soundEnabled);
}

}  // namespace nonetgrid
