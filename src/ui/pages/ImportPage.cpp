#include "ui/pages/ImportPage.h"

#include "audio/PianoAudioEngine.h"
#include "core/storage/ProgressStore.h"
#include "ui/components/MonumentButton.h"
#include "ui/components/MonumentCard.h"

#include <QDir>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QLabel>
#include <QLayoutItem>
#include <QScrollArea>
#include <QVBoxLayout>

namespace nonetgrid {
namespace {

QLabel *makeLabel(const QString &text, const QFont &font, const QColor &color,
                  Qt::Alignment alignment = Qt::AlignLeft | Qt::AlignVCenter)
{
    auto *label = new QLabel(text);
    label->setFont(font);
    label->setAlignment(alignment);
    label->setStyleSheet(QStringLiteral("background: transparent; color: %1;").arg(color.name()));
    return label;
}

}  // namespace

ImportPage::ImportPage(CustomMapStore *store, ProgressStore *progressStore, QWidget *parent)
    : QWidget(parent), m_store(store), m_progressStore(progressStore)
{
    m_palette = MonumentTheme::coverPalette();

    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(18, 14, 18, 18);
    root->setSpacing(8);

    auto *top = new QHBoxLayout;
    top->setSpacing(8);

    m_backBtn = new MonumentButton(QString(), MonumentButton::Variant::CircleStone);
    m_backBtn->setFixedSize(40, 40);
    m_backBtn->setMonumentIcon(MonumentIcon::Back);
    m_backBtn->setChapterPalette(m_palette);
    m_backBtn->setToolTip(QStringLiteral("返回首页"));
    top->addWidget(m_backBtn);

    top->addWidget(makeLabel(QStringLiteral("导入关卡"),
                             MonumentTheme::uiFont(17, QFont::Medium), m_palette.inkPrimary));
    top->addStretch();

    m_importBtn = new MonumentButton(QStringLiteral("导入 .ngmap"),
                                     MonumentButton::Variant::PrimaryMonument);
    m_importBtn->setFixedSize(146, 40);
    m_importBtn->setFontSize(13);
    top->addWidget(m_importBtn);
    root->addLayout(top);

    m_hintLabel = makeLabel(QString(), MonumentTheme::uiFont(12), m_palette.inkMuted);
    root->addWidget(m_hintLabel);

    m_statusLabel = makeLabel(QString(), MonumentTheme::uiFont(12), m_palette.inkMuted,
                              Qt::AlignCenter);
    m_statusLabel->setWordWrap(true);
    m_statusLabel->setMinimumHeight(18);
    root->addWidget(m_statusLabel);

    m_scroll = new QScrollArea;
    m_scroll->setWidgetResizable(true);
    m_scroll->setFrameShape(QFrame::NoFrame);
    m_scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_scroll->viewport()->setAutoFillBackground(false);
    m_scroll->setStyleSheet(QStringLiteral(
        "QScrollArea { background: transparent; border: none; }"
        "QScrollBar:vertical { background: transparent; width: 8px; margin: 0; }"
        "QScrollBar::handle:vertical { background: rgba(130, 122, 168, 0.35);"
        " border-radius: 4px; min-height: 26px; }"
        "QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height: 0; }"
        "QScrollBar::add-page:vertical, QScrollBar::sub-page:vertical { background: transparent; }"));

    m_listContent = new QWidget;
    m_listContent->setAttribute(Qt::WA_TranslucentBackground, true);
    m_listLayout = new QVBoxLayout(m_listContent);
    m_listLayout->setContentsMargins(2, 2, 8, 2);
    m_listLayout->setSpacing(10);
    m_scroll->setWidget(m_listContent);

    root->addWidget(m_scroll, 1);

    connect(m_backBtn, &MonumentButton::clicked, this, &ImportPage::backRequested);
    connect(m_importBtn, &MonumentButton::clicked, this, &ImportPage::handleImport);
}

void ImportPage::refresh()
{
    if (m_store)
        m_store->ensureDirectory();
    setStatus(QString(), false);
    rebuildList();
}

void ImportPage::rebuildList()
{
    if (!m_listLayout)
        return;

    while (QLayoutItem *item = m_listLayout->takeAt(0)) {
        if (QWidget *widget = item->widget())
            widget->deleteLater();
        delete item;
    }

    const QList<MapDocument> documents = m_store ? m_store->documents() : QList<MapDocument>();

    if (documents.isEmpty()) {
        m_hintLabel->setText(QStringLiteral("尚未导入任何关卡 · 保存或导入后自动出现在这里"));
        auto *empty = makeLabel(QStringLiteral("还没有外部关卡。\n点右上角「导入 .ngmap」，或到「自定义关卡」画一张。"),
                                MonumentTheme::uiFont(13), m_palette.inkMuted, Qt::AlignCenter);
        empty->setWordWrap(true);
        empty->setMinimumHeight(160);
        m_listLayout->addWidget(empty);
        m_listLayout->addStretch(1);
        return;
    }

    m_hintLabel->setText(QStringLiteral("共 %1 个关卡 · 存放于 %2")
                             .arg(documents.size())
                             .arg(m_store->directory()));
    m_hintLabel->setToolTip(m_store->directory());

    for (const MapDocument &doc : documents) {
        const Puzzle puzzle = doc.toPuzzle();
        if (!puzzle.valid)
            continue;

        const ChapterPalette cardPal = MonumentTheme::paletteFor(doc.difficulty);
        const PuzzleRecord record = m_progressStore ? m_progressStore->recordFor(puzzle.id)
                                                    : PuzzleRecord();

        auto *card = new MonumentCard;
        card->setFixedHeight(80);
        card->setCornerRadius(18.0);
        card->setChapterPalette(cardPal);
        card->setInteractive(true);
        card->setAnimationsEnabled(m_animationsEnabled);

        auto *row = new QHBoxLayout(card);
        row->setContentsMargins(18, 10, 18, 10);
        row->setSpacing(10);

        auto *left = new QVBoxLayout;
        left->setSpacing(2);
        left->addWidget(makeLabel(doc.title, MonumentTheme::uiFont(15, QFont::Medium),
                                  cardPal.inkPrimary));
        left->addWidget(makeLabel(QStringLiteral("%1 · %2 × %3 · %4 格")
                                      .arg(Puzzle::infoFor(doc.difficulty).name)
                                      .arg(doc.size)
                                      .arg(doc.size)
                                      .arg(doc.filledCount()),
                                  MonumentTheme::tabularFont(11, QFont::Normal),
                                  cardPal.inkMuted));
        row->addLayout(left, 1);

        auto *right = new QVBoxLayout;
        right->setSpacing(2);
        right->addWidget(makeLabel(record.solved ? QStringLiteral("已通关")
                                                 : QStringLiteral("未通关"),
                                   MonumentTheme::uiFont(12),
                                   record.solved ? cardPal.warmGold.darker(112) : cardPal.inkMuted,
                                   Qt::AlignRight | Qt::AlignVCenter));
        right->addWidget(makeLabel(record.bestSeconds >= 0
                                       ? MonumentTheme::formatDuration(record.bestSeconds)
                                       : QStringLiteral("—"),
                                   MonumentTheme::tabularFont(13, QFont::DemiBold),
                                   cardPal.inkPrimary, Qt::AlignRight | Qt::AlignVCenter));
        row->addLayout(right);

        connect(card, &MonumentCard::clicked, this, [this, puzzle] {
            PianoAudioEngine::instance().playPortalChord();
            emit mapSelected(puzzle);
        });

        m_listLayout->addWidget(card);
    }

    m_listLayout->addStretch(1);
}

void ImportPage::handleImport()
{
    if (!m_store) {
        setStatus(QStringLiteral("关卡库不可用"), true);
        return;
    }

    const QString chosen = QFileDialog::getOpenFileName(this, QStringLiteral("导入关卡"),
                                                        QDir::homePath(),
                                                        MapDocument::fileFilter());
    if (chosen.isEmpty())
        return;

    QString error;
    const MapDocument imported = m_store->importFile(chosen, &error);
    if (!imported.valid) {
        setStatus(QStringLiteral("导入失败：%1").arg(error), true);
        return;
    }

    PianoAudioEngine::instance().playUiClick();
    refresh();
    setStatus(QStringLiteral("已导入：%1（%2）")
                  .arg(imported.title, Puzzle::infoFor(imported.difficulty).name),
              false);
}

void ImportPage::setStatus(const QString &text, bool isError)
{
    if (!m_statusLabel)
        return;
    const QColor color = isError ? QColor(176, 96, 84) : m_palette.inkMuted;
    m_statusLabel->setStyleSheet(QStringLiteral("background: transparent; color: %1;")
                                     .arg(color.name()));
    m_statusLabel->setText(text);
}

void ImportPage::setAnimationsEnabled(bool enabled)
{
    m_animationsEnabled = enabled;
    if (m_backBtn)
        m_backBtn->setAnimationsEnabled(enabled);
    if (m_importBtn)
        m_importBtn->setAnimationsEnabled(enabled);
    if (m_listLayout) {
        for (int i = 0; i < m_listLayout->count(); ++i) {
            if (QWidget *widget = m_listLayout->itemAt(i)->widget()) {
                if (auto *card = qobject_cast<MonumentCard *>(widget))
                    card->setAnimationsEnabled(enabled);
            }
        }
    }
}

}  // namespace nonetgrid
