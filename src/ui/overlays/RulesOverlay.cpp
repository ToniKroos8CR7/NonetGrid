#include "ui/overlays/RulesOverlay.h"

#include "theme/MonumentTheme.h"
#include "ui/components/MonumentButton.h"
#include "ui/components/MonumentCard.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QPainter>
#include <QVBoxLayout>

namespace nonetgrid {
namespace {

// Self-evident visual Nonogram diagram instead of prose paragraphs
class VisualRulesDiagram : public QWidget
{
public:
    explicit VisualRulesDiagram(QWidget *parent = nullptr)
        : QWidget(parent)
    {
        setFixedSize(304, 160);
    }

protected:
    void paintEvent(QPaintEvent *event) override
    {
        Q_UNUSED(event)
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);

        const ChapterPalette pal = MonumentTheme::coverPalette();

        // Row 1: "2  1" -> [■][■][×][■][×]
        const qreal cell = 34.0;
        const qreal gap = 4.0;
        const qreal startX = 82.0;
        const qreal row1Y = 14.0;

        painter.setFont(MonumentTheme::tabularFont(15, QFont::Bold));
        painter.setPen(pal.inkPrimary);
        painter.drawText(QRectF(6, row1Y, 64, cell), Qt::AlignRight | Qt::AlignVCenter,
                         QStringLiteral("2  1"));

        static const int sample1[5] = {1, 1, 2, 1, 2};
        for (int i = 0; i < 5; ++i) {
            const QRectF r(startX + i * (cell + gap), row1Y, cell, cell);
            painter.setPen(QPen(QColor(150, 140, 168, 70), 1.0));
            painter.setBrush(QColor(250, 246, 241));
            painter.drawRoundedRect(r, 7, 7);

            if (sample1[i] == 1) {
                painter.setPen(Qt::NoPen);
                painter.setBrush(pal.accent);
                painter.drawRoundedRect(r.adjusted(3, 3, -3, -3), 5, 5);
            } else {
                const qreal m = 10.0;
                painter.setPen(QPen(pal.inkMuted, 1.5, Qt::SolidLine, Qt::RoundCap));
                painter.drawLine(r.topLeft() + QPointF(m, m), r.bottomRight() - QPointF(m, m));
                painter.drawLine(r.topRight() + QPointF(-m, m), r.bottomLeft() + QPointF(m, -m));
            }
        }

        // Row 2: "4" -> [×][■][■][■][■]
        const qreal row2Y = row1Y + cell + 12.0;
        painter.setPen(pal.inkMuted);
        painter.drawText(QRectF(6, row2Y, 64, cell), Qt::AlignRight | Qt::AlignVCenter,
                         QStringLiteral("4"));
        static const int sample2[5] = {2, 1, 1, 1, 1};
        for (int i = 0; i < 5; ++i) {
            const QRectF r(startX + i * (cell + gap), row2Y, cell, cell);
            painter.setPen(QPen(QColor(150, 140, 168, 70), 1.0));
            painter.setBrush(QColor(250, 246, 241));
            painter.drawRoundedRect(r, 7, 7);

            if (sample2[i] == 1) {
                painter.setPen(Qt::NoPen);
                painter.setBrush(MonumentTheme::paletteFor(Difficulty::Easy).accent);
                painter.drawRoundedRect(r.adjusted(3, 3, -3, -3), 5, 5);
            } else {
                const qreal m = 10.0;
                painter.setPen(QPen(pal.inkMuted, 1.5, Qt::SolidLine, Qt::RoundCap));
                painter.drawLine(r.topLeft() + QPointF(m, m), r.bottomRight() - QPointF(m, m));
                painter.drawLine(r.topRight() + QPointF(-m, m), r.bottomLeft() + QPointF(m, -m));
            }
        }

        // Visual control key legend (icons + compact keys, zero prose)
        const qreal keyY = 112.0;
        auto drawLegend = [&](qreal x, MonumentIcon icon, const QString &label) {
            MonumentTheme::drawIcon(painter, icon, QRectF(x, keyY, 20, 20), pal.accentDeep, 1.8);
            painter.setFont(MonumentTheme::uiFont(12, QFont::Medium));
            painter.setPen(pal.inkPrimary);
            painter.drawText(QRectF(x + 26, keyY - 1, 74, 22), Qt::AlignLeft | Qt::AlignVCenter, label);
        };
        drawLegend(18, MonumentIcon::FillTile, QStringLiteral("左键 / 拖拽"));
        drawLegend(126, MonumentIcon::CrossMark, QStringLiteral("右键 / 标×"));
        drawLegend(226, MonumentIcon::Lantern, QStringLiteral("H / Z"));
    }
};

}  // namespace

RulesOverlay::RulesOverlay(QWidget *parent)
    : OverlayBase(parent)
{
    const ChapterPalette pal = MonumentTheme::coverPalette();
    card()->setChapterPalette(pal);

    auto *layout = new QVBoxLayout(card());
    layout->setContentsMargins(24, 22, 24, 22);
    layout->setSpacing(14);

    auto *header = new QHBoxLayout;
    auto *title = new QLabel(QStringLiteral("玩 法"));
    title->setFont(MonumentTheme::uiFont(18, QFont::Medium));
    title->setStyleSheet(QStringLiteral("color: %1; letter-spacing: 6px;")
                             .arg(pal.inkPrimary.name()));

    auto *closeBtn = new MonumentButton(QString(), MonumentButton::Variant::CircleStone);
    closeBtn->setFixedSize(36, 36);
    closeBtn->setMonumentIcon(MonumentIcon::Close);
    closeBtn->setChapterPalette(pal);

    auto *leftPad = new QWidget;
    leftPad->setFixedSize(36, 36);

    header->addWidget(leftPad);
    header->addStretch();
    header->addWidget(title);
    header->addStretch();
    header->addWidget(closeBtn);
    layout->addLayout(header);

    layout->addWidget(new VisualRulesDiagram, 0, Qt::AlignCenter);

    connect(closeBtn, &MonumentButton::clicked, this, &OverlayBase::closed);
}

}  // namespace nonetgrid
