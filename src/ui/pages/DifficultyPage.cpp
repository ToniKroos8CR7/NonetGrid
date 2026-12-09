#include "ui/pages/DifficultyPage.h"

#include "audio/PianoAudioEngine.h"
#include "core/model/PuzzleLibrary.h"
#include "core/storage/ProgressStore.h"
#include "theme/MonumentCursor.h"
#include "theme/MonumentTheme.h"
#include "ui/components/MonumentButton.h"

#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QMouseEvent>
#include <QPainter>
#include <QVBoxLayout>
#include <QVariantAnimation>

#include <cmath>

namespace nonetgrid {

class FloatingIslandButton : public QWidget
{
    Q_OBJECT

public:
    FloatingIslandButton(const DifficultyInfo &info, const QPointF &bridgeDir,
                         ProgressStore *store, QWidget *parent = nullptr)
        : QWidget(parent), m_info(info), m_bridgeDir(bridgeDir), m_store(store)
    {
        setCursor(MonumentCursor::pointer());
        setMouseTracking(true);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
        setMinimumSize(210, 224);

        m_hoverAnim = new QVariantAnimation(this);
        m_hoverAnim->setDuration(155);
        m_hoverAnim->setEasingCurve(QEasingCurve::OutCubic);
        connect(m_hoverAnim, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) {
            m_hover = v.toDouble();
            update();
        });

        reloadProgress();
    }

    void reloadProgress()
    {
        m_windowLit.clear();
        for (const Puzzle &puzzle : PuzzleLibrary::puzzles(m_info.level))
            m_windowLit.append(m_store && m_store->recordFor(puzzle.id).solved);
        update();
    }

    void setAnimationsEnabled(bool enabled)
    {
        m_animationsEnabled = enabled;
        if (!enabled && m_hoverAnim->state() == QAbstractAnimation::Running) {
            m_hoverAnim->stop();
            m_hover = underMouse() ? 1.0 : 0.0;
            update();
        }
    }

signals:
    void islandClicked(Difficulty difficulty, const QPointF &bridgeDir);

protected:
    void enterEvent(QEnterEvent *event) override
    {
        QWidget::enterEvent(event);
        animateHover(1.0);
    }

    void leaveEvent(QEvent *event) override
    {
        QWidget::leaveEvent(event);
        m_pressed = false;
        animateHover(0.0);
    }

    void mousePressEvent(QMouseEvent *event) override
    {
        if (event->button() == Qt::LeftButton) {
            m_pressed = true;
            update();
            event->accept();
            return;
        }
        QWidget::mousePressEvent(event);
    }

    void mouseReleaseEvent(QMouseEvent *event) override
    {
        if (m_pressed && event->button() == Qt::LeftButton) {
            m_pressed = false;
            update();
            if (rect().contains(event->position().toPoint())) {
                PianoAudioEngine::instance().playPortalChord();
                emit islandClicked(m_info.level, m_bridgeDir);
            }
            event->accept();
            return;
        }
        m_pressed = false;
        QWidget::mouseReleaseEvent(event);
    }

    void paintEvent(QPaintEvent *event) override
    {
        Q_UNUSED(event)
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);

        const ChapterPalette pal = MonumentTheme::paletteFor(m_info.level);
        const qreal cx = width() * 0.5;
        const qreal cy = height() * 0.48;
        const qreal lift = m_hover * 3.5 - (m_pressed ? 1.0 : 0.0);

        // Subtle hover aura halo behind island (no bulky rectangle card!)
        if (m_hover > 0.01) {
            QColor halo = pal.accentSoft;
            halo.setAlpha(static_cast<int>(82 * m_hover));
            painter.setPen(Qt::NoPen);
            painter.setBrush(halo);
            painter.drawEllipse(QPointF(cx, cy - 6.0), 84.0, 56.0);
        }

        // Anchored ground shadow directly beneath the floating island
        QPolygonF shadow;
        const qreal shW = 58.0 - m_hover * 3.0;
        const qreal shH = 22.0 - m_hover * 1.5;
        const qreal shY = cy + 44.0;
        shadow << QPointF(cx, shY - shH)
               << QPointF(cx + shW, shY)
               << QPointF(cx, shY + shH)
               << QPointF(cx - shW, shY);
        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor(63, 64, 87, static_cast<int>(20 - 5 * m_hover)));
        painter.drawPolygon(shadow);

        // Extending short architectural bridge along m_bridgeDir when hovered
        if (m_hover > 0.01) {
            const qreal dirLen = std::hypot(m_bridgeDir.x(), m_bridgeDir.y());
            const QPointF u = (dirLen > 0.01) ? (m_bridgeDir / dirLen) : QPointF(1.0, 0.5);
            const QPointF bOrigin(cx + u.x() * 44.0, cy + 4.0 - lift + u.y() * 19.0);
            const QPointF bSeg1 = bOrigin + QPointF(u.x() * (14.0 * m_hover), u.y() * (14.0 * m_hover));
            const QPointF bSeg2 = bOrigin + QPointF(u.x() * (34.0 * m_hover), u.y() * (34.0 * m_hover));

            QColor guide = pal.warmGold;
            guide.setAlpha(static_cast<int>(135 * m_hover));
            painter.setPen(QPen(guide, 1.0, Qt::DashLine));
            painter.drawLine(bOrigin, bSeg2 + QPointF(u.x() * 16.0, u.y() * 16.0));

            const qreal bw1 = 15.0 * (0.55 + 0.45 * m_hover);
            const qreal bw2 = 13.0 * (0.45 + 0.55 * m_hover);
            MonumentTheme::drawIsoPrism(painter, QPointF(bSeg1.x(), bSeg1.y() - 4.0),
                                        bw1, bw1 * 0.50, 7.0,
                                        pal.blockTop, pal.accentSoft, pal.blockRight,
                                        pal.blockOutline);
            if (m_hover > 0.25) {
                MonumentTheme::drawIsoPrism(painter, QPointF(bSeg2.x(), bSeg2.y() - 4.0),
                                            bw2, bw2 * 0.50, 6.5,
                                            pal.blockTop, pal.accentSoft, pal.blockRight,
                                            pal.blockOutline);
            }
        }

        // --- FLOATING ISLAND BODY (lifts ~3.5px on hover!) ---
        painter.save();
        painter.translate(0.0, -lift);

        // Tapered floating rock underside beneath isometric island deck
        const QPointF deckTop(cx, cy - 12.0);
        const qreal deckW = 58.0;
        const qreal deckH = 28.0;
        const qreal deckThick = 14.0;
        const QPointF pLeft(cx - deckW, deckTop.y() + deckH + deckThick);
        const QPointF pBot(cx, deckTop.y() + deckH * 2.0 + deckThick);
        const QPointF pRight(cx + deckW, deckTop.y() + deckH + deckThick);
        const QPointF tip(cx, pBot.y() + 18.0);

        painter.setPen(Qt::NoPen);
        QPolygonF underL;
        underL << pLeft << pBot << tip;
        painter.setBrush(pal.blockLeft.darker(104));
        painter.drawPolygon(underL);

        QPolygonF underR;
        underR << pBot << pRight << tip;
        painter.setBrush(pal.blockRight.darker(106));
        painter.drawPolygon(underR);

        // Main island isometric terrace
        MonumentTheme::drawIsoPrism(painter, deckTop, deckW, deckH, deckThick,
                                    pal.blockTop, pal.blockLeft, pal.blockRight, pal.blockOutline);

        // Chapter-distinct architectural temple atop the island + 3 real progress windows + warm doorway
        const qreal tBaseY = cy - 42.0;
        if (m_info.level == Difficulty::Easy) {
            // I · 翠微水亭: serene wide water pavilion with roof ridge
            MonumentTheme::drawIsoPrism(painter, QPointF(cx, tBaseY - 12.0), 34, 17, 46,
                                        pal.blockTop, pal.blockLeft, pal.blockRight, pal.blockOutline);
            MonumentTheme::drawIsoPrism(painter, QPointF(cx, tBaseY - 24.0), 22, 11, 14,
                                        pal.blockTop, MonumentTheme::kWarmWhite, pal.blockLeft, pal.blockOutline);
        } else if (m_info.level == Difficulty::Medium) {
            // II · 澄空回廊: twin-level cloister with side buttress
            MonumentTheme::drawIsoPrism(painter, QPointF(cx - 12.0, tBaseY - 8.0), 26, 13, 44,
                                        pal.blockTop, pal.blockLeft, pal.blockRight, pal.blockOutline);
            MonumentTheme::drawIsoPrism(painter, QPointF(cx + 14.0, tBaseY - 22.0), 22, 11, 56,
                                        pal.blockTop, pal.blockLeft, pal.blockRight, pal.blockOutline);
        } else if (m_info.level == Difficulty::Hard) {
            // III · 紫晶星台: tiered observatory spire
            MonumentTheme::drawIsoPrism(painter, QPointF(cx, tBaseY - 6.0), 36, 18, 40,
                                        pal.blockTop, pal.blockLeft, pal.blockRight, pal.blockOutline);
            MonumentTheme::drawIsoPrism(painter, QPointF(cx, tBaseY - 30.0), 20, 10, 28,
                                        pal.blockTop, pal.blockLeft, pal.blockRight, pal.blockOutline);
            MonumentTheme::drawSacredDiamond(painter, QPointF(cx, tBaseY - 39.0), 5.0,
                                             pal.warmGold.lighter(118), pal.warmGold);
        } else {
            // IV · 金沙神殿: grand twin-wing sunlit citadel
            MonumentTheme::drawIsoPrism(painter, QPointF(cx - 18.0, tBaseY - 6.0), 20, 10, 42,
                                        pal.blockTop, pal.blockLeft, pal.blockRight, pal.blockOutline);
            MonumentTheme::drawIsoPrism(painter, QPointF(cx + 18.0, tBaseY - 6.0), 20, 10, 42,
                                        pal.blockTop, pal.blockLeft, pal.blockRight, pal.blockOutline);
            MonumentTheme::drawIsoPrism(painter, QPointF(cx, tBaseY - 26.0), 22, 11, 56,
                                        pal.blockTop, pal.blockLeft, pal.blockRight, pal.blockOutline);
            MonumentTheme::drawSacredDiamond(painter, QPointF(cx, tBaseY - 38.0), 5.5,
                                             pal.warmGold.lighter(120), pal.warmGold);
        }

        // Restrained warm golden glow inside the island's entrance archway on hover
        const QRectF doorRect(cx - 7.0, cy - 12.0, 14.0, 21.0);
        MonumentTheme::drawInteractivePortal(painter, doorRect,
                                             QColor(63, 64, 87, 85),
                                             pal.accent.darker(110),
                                             m_hover * 0.92, m_hover * 0.22);

        // 3 miniature progress windows representing this chapter's 3 real puzzles!
        const qreal winW = 7.5;
        const qreal winH = 11.5;
        const qreal winY = cy - 29.0;
        const qreal winXs[3] = {cx - 21.0, cx - 3.75, cx + 13.5};
        for (int i = 0; i < 3; ++i) {
            const bool lit = m_windowLit.value(i, false);
            MonumentTheme::drawWindowSlot(painter, QRectF(winXs[i], winY, winW, winH),
                                          lit, QColor(63, 64, 87, 72));
        }

        painter.restore();

        // Crisp, clean chapter typography beneath the floating island
        const qreal labelTop = cy + 68.0;
        painter.setFont(MonumentTheme::uiFont(15, QFont::DemiBold));
        painter.setPen(m_hover > 0.35 ? pal.accentDeep : pal.inkPrimary);
        painter.drawText(QRectF(4, labelTop, width() - 8, 22), Qt::AlignCenter,
                         QStringLiteral("%1 · %2").arg(m_info.chapterRoman, m_info.monumentTitle));

        painter.setFont(MonumentTheme::tabularFont(12, QFont::Normal));
        painter.setPen(pal.inkMuted);
        painter.drawText(QRectF(4, labelTop + 21, width() - 8, 18), Qt::AlignCenter,
                         QStringLiteral("%1 · %2×%2").arg(m_info.name).arg(m_info.gridSize));
    }

private:
    void animateHover(qreal target)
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

    DifficultyInfo m_info;
    QPointF m_bridgeDir;
    ProgressStore *m_store = nullptr;
    QVector<bool> m_windowLit;
    qreal m_hover = 0.0;
    bool m_pressed = false;
    bool m_animationsEnabled = true;
    QVariantAnimation *m_hoverAnim = nullptr;
};

DifficultyPage::DifficultyPage(ProgressStore *progressStore, QWidget *parent)
    : QWidget(parent), m_progressStore(progressStore)
{
    const ChapterPalette headerPal = MonumentTheme::coverPalette();

    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(24, 20, 24, 28);
    root->setSpacing(10);

    // Sparse floating header
    auto *header = new QHBoxLayout;
    m_backBtn = new MonumentButton(QString(), MonumentButton::Variant::CircleStone);
    m_backBtn->setFixedSize(40, 40);
    m_backBtn->setMonumentIcon(MonumentIcon::Back);
    m_backBtn->setChapterPalette(headerPal);

    m_titleLabel = new QLabel(QStringLiteral("章 节"));
    m_titleLabel->setAlignment(Qt::AlignCenter);
    m_titleLabel->setFont(MonumentTheme::uiFont(19, QFont::Medium));
    m_titleLabel->setStyleSheet(QStringLiteral("color: %1; letter-spacing: 8px;")
                                    .arg(headerPal.inkPrimary.name()));

    auto *spacer = new QWidget;
    spacer->setFixedSize(40, 40);

    header->addWidget(m_backBtn);
    header->addStretch();
    header->addWidget(m_titleLabel);
    header->addStretch();
    header->addWidget(spacer);
    root->addLayout(header);

    root->addStretch(1);

    // 2x2 Floating Island Constellation with bridges oriented toward center hub
    auto *grid = new QGridLayout;
    grid->setHorizontalSpacing(14);
    grid->setVerticalSpacing(16);

    const auto tiers = Puzzle::allDifficulties();
    const QPointF bridgeDirs[4] = {
        {1.0, 0.55},   // Top-left -> bridge extends down-right
        {-1.0, 0.55},  // Top-right -> bridge extends down-left
        {1.0, -0.55},  // Bottom-left -> bridge extends up-right
        {-1.0, -0.55}  // Bottom-right -> bridge extends up-left
    };

    for (int i = 0; i < tiers.size() && i < 4; ++i) {
        auto *island = new FloatingIslandButton(tiers.at(i), bridgeDirs[i], m_progressStore);
        m_islands.append(island);
        grid->addWidget(island, i / 2, i % 2);
        connect(island, &FloatingIslandButton::islandClicked,
                this, &DifficultyPage::difficultySelected);
    }

    root->addLayout(grid, 6);
    root->addStretch(1);

    connect(m_backBtn, &MonumentButton::clicked, this, &DifficultyPage::backRequested);
    if (m_progressStore) {
        connect(m_progressStore, &ProgressStore::progressChanged,
                this, &DifficultyPage::refreshProgress);
    }
}

void DifficultyPage::refreshProgress()
{
    for (QWidget *w : m_islands)
        static_cast<FloatingIslandButton *>(w)->reloadProgress();
}

void DifficultyPage::setRandomMode(bool enabled)
{
    m_randomMode = enabled;
    m_titleLabel->setText(enabled ? QStringLiteral("请选择游戏难度") : QStringLiteral("章 节"));
}

bool DifficultyPage::randomMode() const
{
    return m_randomMode;
}

void DifficultyPage::setAnimationsEnabled(bool enabled)
{
    m_backBtn->setAnimationsEnabled(enabled);
    for (QWidget *w : m_islands)
        static_cast<FloatingIslandButton *>(w)->setAnimationsEnabled(enabled);
}

}  // namespace nonetgrid

#include "DifficultyPage.moc"
