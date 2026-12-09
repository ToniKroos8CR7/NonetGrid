#include "ui/pages/CoverPage.h"

#include "audio/PianoAudioEngine.h"
#include "core/model/PuzzleLibrary.h"
#include "core/storage/ProgressStore.h"
#include "theme/MonumentTheme.h"
#include "ui/components/MonumentButton.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QMouseEvent>
#include <QPainter>
#include <QTimer>
#include <QVBoxLayout>
#include <QVariantAnimation>

#include <algorithm>
#include <cmath>

namespace nonetgrid {
namespace {

class CoverMonumentStage : public QWidget
{
public:
    explicit CoverMonumentStage(QWidget *parent = nullptr)
        : QWidget(parent)
    {
        setFixedSize(360, 320);
        setMouseTracking(true);

        m_alignAnim = new QVariantAnimation(this);
        m_alignAnim->setDuration(180);
        m_alignAnim->setEasingCurve(QEasingCurve::OutCubic);
        connect(m_alignAnim, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) {
            m_align = v.toDouble();
            update();
        });

        m_doorAnim = new QVariantAnimation(this);
        m_doorAnim->setDuration(230);
        m_doorAnim->setEasingCurve(QEasingCurve::OutCubic);
        connect(m_doorAnim, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) {
            m_doorOpen = v.toDouble();
            update();
        });

        m_parallaxTimer = new QTimer(this);
        m_parallaxTimer->setInterval(16);
        connect(m_parallaxTimer, &QTimer::timeout, this, [this] {
            const QPointF diff = m_targetParallax - m_parallax;
            if (std::hypot(diff.x(), diff.y()) < 0.04) {
                m_parallax = m_targetParallax;
                m_parallaxTimer->stop();
            } else {
                m_parallax += diff * 0.22;
            }
            update();
        });
    }

    void setAnimationsEnabled(bool enabled)
    {
        m_animationsEnabled = enabled;
        if (!enabled) {
            m_parallaxTimer->stop();
            m_parallax = {0.0, 0.0};
            m_targetParallax = {0.0, 0.0};
            if (m_alignAnim->state() == QAbstractAnimation::Running) {
                m_alignAnim->stop();
                m_align = m_alignTarget;
            }
            if (m_doorAnim->state() == QAbstractAnimation::Running) {
                m_doorAnim->stop();
                m_doorOpen = m_doorTarget;
            }
            update();
        }
    }

    void setTargetParallax(const QPointF &normPos)
    {
        if (!m_animationsEnabled)
            return;
        m_targetParallax = QPointF(std::clamp(normPos.x(), -1.0, 1.0) * 3.5,
                                   std::clamp(normPos.y(), -1.0, 1.0) * 2.5);
        if (!m_parallaxTimer->isActive())
            m_parallaxTimer->start();
    }

    void clearParallax()
    {
        if (!m_animationsEnabled)
            return;
        m_targetParallax = {0.0, 0.0};
        if (!m_parallaxTimer->isActive())
            m_parallaxTimer->start();
    }

    void setStairsAligned(bool aligned)
    {
        m_alignTarget = aligned ? 1.0 : 0.0;
        if (!m_animationsEnabled) {
            m_alignAnim->stop();
            m_align = m_alignTarget;
            update();
            return;
        }
        m_alignAnim->stop();
        m_alignAnim->setStartValue(m_align);
        m_alignAnim->setEndValue(m_alignTarget);
        m_alignAnim->start();
    }

    template <typename Callback>
    void playDoorOpen(Callback &&onFinished)
    {
        m_alignTarget = 1.0;
        m_doorTarget = 1.0;
        if (!m_animationsEnabled) {
            m_alignAnim->stop();
            m_doorAnim->stop();
            m_align = 1.0;
            m_doorOpen = 1.0;
            update();
            onFinished();
            return;
        }

        if (m_align < 0.98) {
            m_alignAnim->stop();
            m_alignAnim->setStartValue(m_align);
            m_alignAnim->setEndValue(1.0);
            m_alignAnim->start();
        }
        m_doorAnim->stop();
        m_doorAnim->disconnect(this);
        connect(m_doorAnim, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) {
            m_doorOpen = v.toDouble();
            update();
        });
        connect(m_doorAnim, &QVariantAnimation::finished, this, [cb = std::forward<Callback>(onFinished)]() mutable {
            cb();
        });
        m_doorAnim->setStartValue(m_doorOpen);
        m_doorAnim->setEndValue(1.0);
        m_doorAnim->start();
    }

    void resetImmediate()
    {
        m_alignAnim->stop();
        m_doorAnim->stop();
        m_align = 0.0;
        m_alignTarget = 0.0;
        m_doorOpen = 0.0;
        m_doorTarget = 0.0;
        update();
    }

protected:
    void paintEvent(QPaintEvent *event) override
    {
        Q_UNUSED(event)
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);

        const ChapterPalette pal = MonumentTheme::coverPalette();
        const qreal cx = width() * 0.5;
        const qreal cy = height() * 0.54;

        // Subtle layer offsets (back: ~0.4x, mid: ~1.0x, front: ~1.4x -> 2-4px gentle parallax)
        const QPointF backOff = m_parallax * 0.42;
        const QPointF midOff = m_parallax * 0.85;
        const QPointF frontOff = m_parallax * 1.25;

        // --- BACK LAYER: Distant cantilevered tower & mist arch ---
        painter.save();
        painter.translate(backOff);
        MonumentTheme::drawIsoPrism(painter, QPointF(cx - 78, cy - 86), 24, 12, 92,
                                    pal.blockTop, MonumentTheme::kMistViolet,
                                    QColor(178, 174, 210), QColor(63, 64, 87, 26));
        MonumentTheme::drawIsoPrism(painter, QPointF(cx + 82, cy - 68), 22, 11, 78,
                                    pal.blockTop, MonumentTheme::kCeladonTeal,
                                    QColor(156, 188, 184), QColor(63, 64, 87, 26));
        // Thin architectural plumb line with warm gold marker above citadel
        painter.setPen(QPen(QColor(130, 122, 168, 70), 0.85));
        painter.drawLine(QPointF(cx, 18), QPointF(cx, cy - 118));
        MonumentTheme::drawSacredDiamond(painter, QPointF(cx, 24), 5.5,
                                         pal.warmGold.lighter(115), pal.warmGold);
        painter.restore();

        // --- MID LAYER: Main Citadel Sanctuary with Portal + Upper Stair Flight ---
        painter.save();
        painter.translate(midOff);

        // Soft ambient base shadow beneath floating island foundation
        QPolygonF baseShadow;
        baseShadow << QPointF(cx, cy + 72)
                   << QPointF(cx + 92, cy + 114)
                   << QPointF(cx, cy + 148)
                   << QPointF(cx - 92, cy + 114);
        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor(63, 64, 87, 16));
        painter.drawPolygon(baseShadow);

        // Main lower plinth & cantilevered celadon terrace
        MonumentTheme::drawIsoPrism(painter, QPointF(cx + 12, cy + 8), 72, 36, 44,
                                    pal.blockTop, pal.blockLeft, pal.blockRight, pal.blockOutline);

        // Upper sanctuary tower hosting the interactive arched doorway
        MonumentTheme::drawIsoPrism(painter, QPointF(cx + 18, cy - 84), 48, 24, 96,
                                    pal.blockTop, MonumentTheme::kSoftPeach,
                                    QColor(186, 178, 212), pal.blockOutline);

        // Roof finial step
        MonumentTheme::drawIsoPrism(painter, QPointF(cx + 18, cy - 102), 26, 13, 20,
                                    pal.blockTop, MonumentTheme::kMistViolet,
                                    QColor(168, 162, 202), pal.blockOutline);

        // Interactive Arched Doorway (cracks slightly with warm golden slit on hover, opens fully on click!)
        const QRectF portalRect(cx - 8.0, cy - 42.0, 26.0, 44.0);
        const qreal doorDisplayOpen = qMax(m_doorOpen, m_align * 0.16);
        MonumentTheme::drawInteractivePortal(painter, portalRect,
                                             QColor(63, 64, 87, 92),
                                             QColor(148, 140, 182),
                                             m_align, doorDisplayOpen);

        // Upper staircase flight descending from the portal landing toward the middle
        MonumentTheme::drawIsoStairFlight(painter, QPointF(cx - 28, cy + 10), 4,
                                          11.0, 5.5, 5.5, true,
                                          pal.blockTop, MonumentTheme::kCeladonTeal,
                                          QColor(142, 178, 172), pal.blockOutline);

        painter.restore();

        // --- FRONT LAYER: Lower misaligned stair flight + landing + Ida figure ---
        painter.save();
        painter.translate(frontOff);

        // Misaligned at rest (clear isometric disjunction: -22px left, +13px down); aligns seamlessly as m_align -> 1.0!
        const qreal missX = (1.0 - m_align) * -22.0;
        const qreal missY = (1.0 - m_align) * 13.0;

        // Subtle golden alignment hairline cue appearing when stairs snap into alignment
        if (m_align > 0.35) {
            QColor alignCol = pal.warmGold;
            alignCol.setAlpha(static_cast<int>(155 * (m_align - 0.35) / 0.65));
            painter.setPen(QPen(alignCol, 1.2, Qt::SolidLine, Qt::RoundCap));
            painter.drawLine(QPointF(cx - 32, cy + 22), QPointF(cx - 18, cy + 14));
        }

        // Cantilevered lower platform moving together with lower stair flight
        MonumentTheme::drawIsoPrism(painter, QPointF(cx - 66 + missX, cy + 52 + missY), 32, 16, 22,
                                    pal.blockTop, MonumentTheme::kMistViolet,
                                    QColor(168, 164, 202), pal.blockOutline);

        // Lower stair flight that glides up-right to connect cleanly with upper flight!
        MonumentTheme::drawIsoStairFlight(painter, QPointF(cx - 56 + missX, cy + 36 + missY), 4,
                                          11.0, 5.5, 5.5, true,
                                          pal.blockTop, MonumentTheme::kSoftPeach,
                                          QColor(186, 178, 212), pal.blockOutline);

        // Tiny Ida silhouette waiting at the base landing, subtly stepping forward as path aligns
        const QPointF idaFeet(cx - 66 + missX + m_align * 6.0,
                              cy + 65 + missY - m_align * 3.0);
        MonumentTheme::drawIdaSilhouette(painter, idaFeet, 28.0,
                                         MonumentTheme::kWarmWhite, pal.accent);

        // Delicate connecting stepping stone leading downward toward "开始游戏" button
        MonumentTheme::drawIsoPrism(painter, QPointF(cx, cy + 88), 22, 11, 14,
                                    pal.blockTop, MonumentTheme::kCeladonTeal,
                                    QColor(148, 182, 176), pal.blockOutline);

        painter.restore();
    }

private:
    QVariantAnimation *m_alignAnim = nullptr;
    QVariantAnimation *m_doorAnim = nullptr;
    QTimer *m_parallaxTimer = nullptr;
    QPointF m_parallax{0.0, 0.0};
    QPointF m_targetParallax{0.0, 0.0};
    qreal m_align = 0.0;
    qreal m_alignTarget = 0.0;
    qreal m_doorOpen = 0.0;
    qreal m_doorTarget = 0.0;
    bool m_animationsEnabled = true;
};

class DiamondDivider : public QWidget
{
public:
    explicit DiamondDivider(const QColor &color, QWidget *parent = nullptr)
        : QWidget(parent), m_color(color)
    {
        setFixedSize(148, 12);
    }

protected:
    void paintEvent(QPaintEvent *event) override
    {
        Q_UNUSED(event)
        QPainter painter(this);
        MonumentTheme::drawArchitecturalDivider(painter, rect(), m_color);
    }

private:
    QColor m_color;
};

class CoverProgressDots : public QWidget
{
public:
    explicit CoverProgressDots(ProgressStore *store, QWidget *parent = nullptr)
        : QWidget(parent), m_store(store)
    {
        setFixedSize(212, 18);
        reload();
    }

    void reload()
    {
        m_solved.clear();
        for (const DifficultyInfo &info : Puzzle::allDifficulties()) {
            for (const Puzzle &puzzle : PuzzleLibrary::puzzles(info.level))
                m_solved.append(m_store && m_store->recordFor(puzzle.id).solved);
        }
        update();
    }

protected:
    void paintEvent(QPaintEvent *event) override
    {
        Q_UNUSED(event)
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);

        const qreal totalWidth = 4 * (3 * 11.0) + 3 * 16.0;
        qreal x = (width() - totalWidth) * 0.5 + 5.5;
        const qreal cy = height() * 0.5;

        int idx = 0;
        for (int t = 0; t < 4; ++t) {
            for (int i = 0; i < 3; ++i, ++idx) {
                const bool solved = m_solved.value(idx, false);
                const qreal r = solved ? 3.8 : 2.9;
                QPolygonF d;
                d << QPointF(x, cy - r) << QPointF(x + r, cy)
                  << QPointF(x, cy + r) << QPointF(x - r, cy);
                if (solved) {
                    painter.setPen(Qt::NoPen);
                    painter.setBrush(MonumentTheme::kWarmGold);
                    painter.drawPolygon(d);
                } else {
                    painter.setPen(QPen(QColor(130, 122, 168, 110), 0.95));
                    painter.setBrush(Qt::NoBrush);
                    painter.drawPolygon(d);
                }
                x += 11.0;
            }
            x += 16.0;
        }
    }

private:
    ProgressStore *m_store = nullptr;
    QVector<bool> m_solved;
};

}  // namespace

CoverPage::CoverPage(ProgressStore *progressStore, QWidget *parent)
    : QWidget(parent), m_progressStore(progressStore)
{
    setMouseTracking(true);
    const ChapterPalette pal = MonumentTheme::coverPalette();

    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(26, 20, 26, 40);
    root->setSpacing(8);

    // Top-right minimalist icons
    auto *topBar = new QHBoxLayout;
    topBar->addStretch();

    m_rulesBtn = new MonumentButton(QString(), MonumentButton::Variant::CircleStone);
    m_rulesBtn->setFixedSize(40, 40);
    m_rulesBtn->setMonumentIcon(MonumentIcon::Book);
    m_rulesBtn->setChapterPalette(pal);
    m_rulesBtn->setToolTip(QStringLiteral("玩法"));

    m_settingsBtn = new MonumentButton(QString(), MonumentButton::Variant::CircleStone);
    m_settingsBtn->setFixedSize(40, 40);
    m_settingsBtn->setMonumentIcon(MonumentIcon::Gear);
    m_settingsBtn->setChapterPalette(pal);
    m_settingsBtn->setToolTip(QStringLiteral("设置"));

    topBar->addWidget(m_rulesBtn);
    topBar->addSpacing(4);
    topBar->addWidget(m_settingsBtn);
    root->addLayout(topBar);

    root->addStretch(1);

    // Interactive isometric miniature architecture with stair alignment & portal
    auto *stage = new CoverMonumentStage;
    m_stage = stage;
    root->addWidget(stage, 0, Qt::AlignCenter);

    // Crisp quiet brand typography
    auto *titleLabel = new QLabel(QStringLiteral("NONETGRID"));
    titleLabel->setAlignment(Qt::AlignCenter);
    titleLabel->setFont(MonumentTheme::serifDisplayFont(34, QFont::Normal));
    titleLabel->setStyleSheet(QStringLiteral("color: %1; letter-spacing: 8px;")
                                  .arg(pal.inkPrimary.name()));

    auto *cnTitle = new QLabel(QStringLiteral("数 独 填 空"));
    cnTitle->setAlignment(Qt::AlignCenter);
    cnTitle->setFont(MonumentTheme::uiFont(15, QFont::Medium));
    cnTitle->setStyleSheet(QStringLiteral("color: %1; letter-spacing: 10px;")
                               .arg(pal.inkMuted.name()));

    root->addWidget(titleLabel);
    root->addWidget(new DiamondDivider(pal.warmGold), 0, Qt::AlignCenter);
    root->addWidget(cnTitle);
    root->addSpacing(6);

    auto *dots = new CoverProgressDots(m_progressStore);
    m_progressDots = dots;
    root->addWidget(dots, 0, Qt::AlignCenter);

    root->addStretch(1);

    // "开始游戏" button coupled to staircase alignment & portal opening
    m_startBtn = new MonumentButton(QStringLiteral("开始游戏"),
                                    MonumentButton::Variant::PrimaryMonument);
    m_startBtn->setMonumentIcon(MonumentIcon::Play);
    m_startBtn->setChapterPalette(pal);
    m_startBtn->setFontSize(16);
    m_startBtn->setFixedSize(224, 50);
    m_startBtn->setClickSoundEnabled(false);
    root->addWidget(m_startBtn, 0, Qt::AlignCenter);

    // Secondary entries: random play, custom maps, external files and races
    auto *minorRow = new QHBoxLayout;
    minorRow->setSpacing(10);
    minorRow->addStretch();

    m_randomBtn = new MonumentButton(QStringLiteral("随机关卡"),
                                     MonumentButton::Variant::StoneVellum);
    m_randomBtn->setMonumentIcon(MonumentIcon::Diamond);
    m_randomBtn->setChapterPalette(pal);
    m_randomBtn->setFontSize(12);
    m_randomBtn->setFixedSize(104, 38);
    m_randomBtn->setToolTip(QStringLiteral("随机生成一个具有唯一解的新关卡"));

    m_customBtn = new MonumentButton(QStringLiteral("自定义关卡"),
                                     MonumentButton::Variant::StoneVellum);
    m_customBtn->setChapterPalette(pal);
    m_customBtn->setFontSize(12);
    m_customBtn->setFixedSize(104, 38);
    m_customBtn->setToolTip(QStringLiteral("在空白画布上绘制并导出关卡"));

    m_importBtn = new MonumentButton(QStringLiteral("导入关卡"),
                                     MonumentButton::Variant::StoneVellum);
    m_importBtn->setChapterPalette(pal);
    m_importBtn->setFontSize(12);
    m_importBtn->setFixedSize(104, 38);
    m_importBtn->setToolTip(QStringLiteral("浏览与导入外部 .ngmap 关卡"));

    m_lanBtn = new MonumentButton(QStringLiteral("局域网对战"),
                                  MonumentButton::Variant::StoneVellum);
    m_lanBtn->setChapterPalette(pal);
    m_lanBtn->setFontSize(12);
    m_lanBtn->setFixedSize(104, 38);
    m_lanBtn->setToolTip(QStringLiteral("和同一局域网的朋友比谁先解完"));

    m_onlineBtn = new MonumentButton(QStringLiteral("在线对战"),
                                     MonumentButton::Variant::StoneVellum);
    m_onlineBtn->setChapterPalette(pal);
    m_onlineBtn->setFontSize(12);
    m_onlineBtn->setFixedSize(104, 38);
    m_onlineBtn->setToolTip(QStringLiteral("和线上好友填房号比谁先解完"));

    minorRow->addWidget(m_randomBtn);
    minorRow->addWidget(m_customBtn);
    minorRow->addWidget(m_importBtn);
    minorRow->addWidget(m_lanBtn);
    minorRow->addWidget(m_onlineBtn);
    minorRow->addStretch();

    root->addSpacing(2);
    root->addLayout(minorRow);

    connect(m_startBtn, &MonumentButton::hoveredChanged, this, [this](bool hovered) {
        if (m_entering)
            return;
        static_cast<CoverMonumentStage *>(m_stage)->setStairsAligned(hovered);
    });
    connect(m_startBtn, &MonumentButton::clicked, this, &CoverPage::handleStartClicked);
    connect(m_rulesBtn, &MonumentButton::clicked, this, &CoverPage::rulesRequested);
    connect(m_settingsBtn, &MonumentButton::clicked, this, &CoverPage::settingsRequested);
    connect(m_randomBtn, &MonumentButton::clicked, this, &CoverPage::randomMapRequested);
    connect(m_customBtn, &MonumentButton::clicked, this, &CoverPage::customMapRequested);
    connect(m_importBtn, &MonumentButton::clicked, this, &CoverPage::importRequested);
    connect(m_lanBtn, &MonumentButton::clicked, this, &CoverPage::lanRequested);
    connect(m_onlineBtn, &MonumentButton::clicked, this, &CoverPage::onlineRequested);

    if (m_progressStore) {
        connect(m_progressStore, &ProgressStore::progressChanged,
                this, &CoverPage::refreshProgress);
    }
}

void CoverPage::refreshProgress()
{
    if (auto *dots = static_cast<CoverProgressDots *>(m_progressDots))
        dots->reload();
}

void CoverPage::resetDoorState()
{
    m_entering = false;
    if (auto *stage = static_cast<CoverMonumentStage *>(m_stage))
        stage->resetImmediate();
}

void CoverPage::setAnimationsEnabled(bool enabled)
{
    m_animationsEnabled = enabled;
    if (auto *stage = static_cast<CoverMonumentStage *>(m_stage))
        stage->setAnimationsEnabled(enabled);
    m_startBtn->setAnimationsEnabled(enabled);
    m_randomBtn->setAnimationsEnabled(enabled);
    m_customBtn->setAnimationsEnabled(enabled);
    m_importBtn->setAnimationsEnabled(enabled);
    m_lanBtn->setAnimationsEnabled(enabled);
    m_onlineBtn->setAnimationsEnabled(enabled);
    m_rulesBtn->setAnimationsEnabled(enabled);
    m_settingsBtn->setAnimationsEnabled(enabled);
}

void CoverPage::handleStartClicked()
{
    if (m_entering)
        return;
    m_entering = true;
    PianoAudioEngine::instance().playPortalChord();
    static_cast<CoverMonumentStage *>(m_stage)->playDoorOpen([this] {
        emit startRequested();
    });
}

void CoverPage::mouseMoveEvent(QMouseEvent *event)
{
    QWidget::mouseMoveEvent(event);
    if (!m_stage || width() <= 0 || height() <= 0)
        return;
    const QPointF center = m_stage->geometry().center();
    const qreal nx = (event->position().x() - center.x()) / (width() * 0.45);
    const qreal ny = (event->position().y() - center.y()) / (height() * 0.45);
    static_cast<CoverMonumentStage *>(m_stage)->setTargetParallax({nx, ny});
}

void CoverPage::leaveEvent(QEvent *event)
{
    QWidget::leaveEvent(event);
    if (auto *stage = static_cast<CoverMonumentStage *>(m_stage))
        stage->clearParallax();
}

}  // namespace nonetgrid
