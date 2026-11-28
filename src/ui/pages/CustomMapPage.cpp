#include "ui/pages/CustomMapPage.h"

#include "audio/PianoAudioEngine.h"
#include "core/solver/NonogramSolver.h"
#include "ui/components/MapEditorWidget.h"
#include "ui/components/MonumentButton.h"
#include "ui/components/MonumentCard.h"

#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QStackedLayout>
#include <QVBoxLayout>

namespace nonetgrid {
namespace {

QLabel *makeLabel(const QString &text, const QFont &font, const QColor &color,
                  Qt::Alignment alignment = Qt::AlignCenter)
{
    auto *label = new QLabel(text);
    label->setFont(font);
    label->setAlignment(alignment);
    label->setStyleSheet(QStringLiteral("background: transparent; color: %1;").arg(color.name()));
    return label;
}

}  // namespace

CustomMapPage::CustomMapPage(CustomMapStore *store, QWidget *parent)
    : QWidget(parent), m_store(store)
{
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(18, 14, 18, 18);
    root->setSpacing(0);

    m_stages = new QStackedLayout;
    m_chooserStage = buildChooserStage();
    m_editorStage = buildEditorStage();
    m_stages->addWidget(m_chooserStage);
    m_stages->addWidget(m_editorStage);
    root->addLayout(m_stages, 1);

    m_stages->setCurrentWidget(m_chooserStage);
    applyEditorPalette(MonumentTheme::coverPalette());
}

QWidget *CustomMapPage::buildChooserStage()
{
    const ChapterPalette pal = MonumentTheme::coverPalette();

    auto *stage = new QWidget;
    auto *v = new QVBoxLayout(stage);
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(10);

    auto *top = new QHBoxLayout;
    top->setSpacing(6);

    m_chooserBackBtn = new MonumentButton(QString(), MonumentButton::Variant::CircleStone);
    m_chooserBackBtn->setFixedSize(40, 40);
    m_chooserBackBtn->setMonumentIcon(MonumentIcon::Back);
    m_chooserBackBtn->setChapterPalette(pal);
    m_chooserBackBtn->setToolTip(QStringLiteral("返回首页"));

    top->addWidget(m_chooserBackBtn);
    top->addSpacing(4);
    top->addWidget(makeLabel(QStringLiteral("自定义关卡"),
                             MonumentTheme::uiFont(17, QFont::Medium), pal.inkPrimary,
                             Qt::AlignLeft | Qt::AlignVCenter));
    top->addStretch();
    v->addLayout(top);

    v->addStretch(1);

    v->addWidget(makeLabel(QStringLiteral("选择地图尺寸"),
                           MonumentTheme::serifDisplayFont(24), pal.inkPrimary));
    v->addWidget(makeLabel(QStringLiteral("难度决定棋盘大小，随后在空白画布上作画"),
                           MonumentTheme::uiFont(13), pal.inkMuted));

    v->addSpacing(8);

    auto *cardsRow = new QHBoxLayout;
    cardsRow->setSpacing(10);
    cardsRow->addStretch();

    for (const DifficultyInfo &info : Puzzle::allDifficulties()) {
        const ChapterPalette cardPal = MonumentTheme::paletteFor(info.level);

        auto *card = new MonumentCard;
        card->setFixedSize(112, 150);
        card->setCornerRadius(18.0);
        card->setChapterPalette(cardPal);
        card->setInteractive(true);

        auto *cardLayout = new QVBoxLayout(card);
        cardLayout->setContentsMargins(8, 12, 8, 12);
        cardLayout->setSpacing(2);
        cardLayout->addStretch(1);
        cardLayout->addWidget(makeLabel(info.chapterRoman,
                                        MonumentTheme::serifDisplayFont(20),
                                        cardPal.warmGold.darker(112)));
        cardLayout->addWidget(makeLabel(info.name,
                                        MonumentTheme::uiFont(14, QFont::Medium),
                                        cardPal.inkPrimary));
        cardLayout->addWidget(makeLabel(QStringLiteral("%1 × %2").arg(info.gridSize).arg(info.gridSize),
                                        MonumentTheme::tabularFont(11, QFont::Normal),
                                        cardPal.inkMuted));
        cardLayout->addStretch(1);

        const Difficulty level = info.level;
        connect(card, &MonumentCard::clicked, this, [this, level] {
            PianoAudioEngine::instance().playUiClick();
            beginEditing(level);
        });

        m_difficultyCards.append(card);
        cardsRow->addWidget(card);
    }

    cardsRow->addStretch();
    v->addLayout(cardsRow);

    v->addSpacing(6);
    v->addWidget(makeLabel(QStringLiteral("按住鼠标左键拖动，经过的格子会切换方块"),
                           MonumentTheme::uiFont(12), pal.inkMuted));
    v->addStretch(1);

    connect(m_chooserBackBtn, &MonumentButton::clicked, this, &CustomMapPage::backRequested);
    return stage;
}

QWidget *CustomMapPage::buildEditorStage()
{
    auto *stage = new QWidget;
    auto *v = new QVBoxLayout(stage);
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(8);

    auto *top = new QHBoxLayout;
    top->setSpacing(8);

    m_editorBackBtn = new MonumentButton(QString(), MonumentButton::Variant::CircleStone);
    m_editorBackBtn->setFixedSize(40, 40);
    m_editorBackBtn->setMonumentIcon(MonumentIcon::Back);
    m_editorBackBtn->setToolTip(QStringLiteral("返回难度选择"));
    top->addWidget(m_editorBackBtn);

    m_titleEdit = new QLineEdit;
    m_titleEdit->setPlaceholderText(QStringLiteral("为关卡命名"));
    m_titleEdit->setMaxLength(24);
    m_titleEdit->setFont(MonumentTheme::uiFont(16, QFont::Medium));
    m_titleEdit->setFixedHeight(36);
    m_titleEdit->setFrame(false);
    top->addWidget(m_titleEdit, 1);

    m_sizeLabel = new QLabel;
    m_sizeLabel->setFont(MonumentTheme::tabularFont(11, QFont::Normal));
    m_sizeLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    top->addWidget(m_sizeLabel);
    v->addLayout(top);

    m_editor = new MapEditorWidget;
    v->addWidget(m_editor, 1);

    m_counterLabel = new QLabel;
    m_counterLabel->setFont(MonumentTheme::uiFont(12));
    m_counterLabel->setAlignment(Qt::AlignCenter);
    v->addWidget(m_counterLabel);

    m_statusLabel = new QLabel;
    m_statusLabel->setFont(MonumentTheme::uiFont(12));
    m_statusLabel->setAlignment(Qt::AlignCenter);
    m_statusLabel->setWordWrap(true);
    m_statusLabel->setMinimumHeight(18);
    v->addWidget(m_statusLabel);

    auto *tools = new QHBoxLayout;
    tools->setSpacing(8);
    tools->addStretch();

    m_clearBtn = new MonumentButton(QStringLiteral("清空"), MonumentButton::Variant::StoneVellum);
    m_clearBtn->setFixedSize(84, 40);
    m_clearBtn->setFontSize(13);

    m_saveBtn = new MonumentButton(QStringLiteral("保存"), MonumentButton::Variant::StoneVellum);
    m_saveBtn->setFixedSize(84, 40);
    m_saveBtn->setFontSize(13);

    m_exportBtn = new MonumentButton(QStringLiteral("导出"), MonumentButton::Variant::StoneVellum);
    m_exportBtn->setFixedSize(84, 40);
    m_exportBtn->setFontSize(13);

    m_playBtn = new MonumentButton(QStringLiteral("试玩"), MonumentButton::Variant::PrimaryMonument);
    m_playBtn->setFixedSize(108, 42);
    m_playBtn->setFontSize(14);
    m_playBtn->setMonumentIcon(MonumentIcon::Play);

    tools->addWidget(m_clearBtn);
    tools->addWidget(m_saveBtn);
    tools->addWidget(m_exportBtn);
    tools->addWidget(m_playBtn);
    tools->addStretch();
    v->addLayout(tools);

    connect(m_editorBackBtn, &MonumentButton::clicked, this, &CustomMapPage::resetToChooser);
    connect(m_editor, &MapEditorWidget::cellsChanged, this, &CustomMapPage::updateCounter);
    connect(m_clearBtn, &MonumentButton::clicked, this, [this] {
        m_editor->clear();
        setStatus(QStringLiteral("画布已清空"), false);
    });
    connect(m_saveBtn, &MonumentButton::clicked, this, &CustomMapPage::handleSave);
    connect(m_exportBtn, &MonumentButton::clicked, this, &CustomMapPage::handleExport);
    connect(m_playBtn, &MonumentButton::clicked, this, &CustomMapPage::handlePlay);

    return stage;
}

void CustomMapPage::beginEditing(Difficulty difficulty)
{
    const DifficultyInfo info = Puzzle::infoFor(difficulty);
    m_difficulty = difficulty;

    m_editor->setDifficulty(difficulty);
    m_editor->setGridSize(info.gridSize);
    m_titleEdit->clear();
    m_titleEdit->setPlaceholderText(QStringLiteral("%1 关卡").arg(info.name));
    m_sizeLabel->setText(QStringLiteral("%1 × %2").arg(info.gridSize).arg(info.gridSize));

    applyEditorPalette(MonumentTheme::paletteFor(difficulty));
    m_stages->setCurrentWidget(m_editorStage);
    setStatus(QString(), false);
    updateCounter();
    m_titleEdit->setFocus();
}

void CustomMapPage::resetToChooser()
{
    m_stages->setCurrentWidget(m_chooserStage);
    setStatus(QString(), false);
}

void CustomMapPage::applyEditorPalette(const ChapterPalette &palette)
{
    m_palette = palette;

    for (MonumentButton *button : {m_editorBackBtn, m_clearBtn, m_saveBtn, m_exportBtn, m_playBtn}) {
        if (button)
            button->setChapterPalette(palette);
    }

    if (m_titleEdit) {
        m_titleEdit->setStyleSheet(QStringLiteral(
            "QLineEdit { background: transparent; border: none; border-bottom: 1px solid %1;"
            " color: %2; padding: 2px 4px; }"
            "QLineEdit:focus { border-bottom: 1px solid %3; }")
                .arg(QColor(palette.hairline).darker(105).name(), palette.inkPrimary.name(),
                     palette.accent.name()));
    }
    if (m_sizeLabel) {
        m_sizeLabel->setStyleSheet(QStringLiteral("background: transparent; color: %1;")
                                       .arg(palette.inkMuted.name()));
    }
    if (m_counterLabel) {
        m_counterLabel->setStyleSheet(QStringLiteral("background: transparent; color: %1;")
                                          .arg(palette.inkMuted.name()));
    }
    if (m_statusLabel) {
        m_statusLabel->setStyleSheet(QStringLiteral("background: transparent; color: %1;")
                                         .arg(palette.inkMuted.name()));
    }
}

void CustomMapPage::updateCounter()
{
    if (!m_editor || !m_counterLabel)
        return;
    m_counterLabel->setText(QStringLiteral("已放置 %1 格").arg(m_editor->filledCount()));
}

void CustomMapPage::setStatus(const QString &text, bool isError)
{
    if (!m_statusLabel)
        return;
    const QColor color = isError ? QColor(176, 96, 84) : m_palette.inkMuted;
    m_statusLabel->setStyleSheet(QStringLiteral("background: transparent; color: %1;")
                                     .arg(color.name()));
    m_statusLabel->setText(text);
}

MapDocument CustomMapPage::documentFromEditor(QString *error) const
{
    MapDocument doc;
    doc.size = m_editor->gridSize();
    doc.rows = m_editor->rows();
    doc.difficulty = m_difficulty;
    doc.title = m_titleEdit->text().trimmed();
    if (doc.title.isEmpty())
        doc.title = QStringLiteral("自定义关卡");

    if (doc.filledCount() <= 0) {
        if (error)
            *error = QStringLiteral("请至少画上一个方块");
        doc.valid = false;
        return doc;
    }

    if (!NonogramSolver::hasUniqueSolution(doc.size, doc.rows)) {
        if (error)
            *error = QStringLiteral("该图案不是唯一解，不能做成关卡；请修改图案后再试");
        doc.valid = false;
        return doc;
    }

    doc.valid = true;
    if (error)
        error->clear();
    return doc;
}

void CustomMapPage::handleSave()
{
    QString error;
    const MapDocument doc = documentFromEditor(&error);
    if (!doc.valid) {
        setStatus(error, true);
        return;
    }
    if (!m_store) {
        setStatus(QStringLiteral("关卡库不可用"), true);
        return;
    }

    QString savedPath;
    if (!m_store->saveDocument(doc, &savedPath, &error)) {
        setStatus(error, true);
        return;
    }

    PianoAudioEngine::instance().playUiClick();
    setStatus(QStringLiteral("已保存到关卡库：%1（可在「导入关卡」中找到）")
                  .arg(QFileInfo(savedPath).fileName()),
              false);
    emit libraryChanged();
}

void CustomMapPage::handleExport()
{
    QString error;
    const MapDocument doc = documentFromEditor(&error);
    if (!doc.valid) {
        setStatus(error, true);
        return;
    }

    const QString suggested = QDir(QDir::homePath()).filePath(doc.title + QStringLiteral(".ngmap"));
    const QString chosen = QFileDialog::getSaveFileName(this, QStringLiteral("导出关卡"),
                                                        suggested, MapDocument::fileFilter());
    if (chosen.isEmpty())
        return;

    const QString target = MapDocument::ensureExtension(chosen);
    if (!doc.save(target, &error)) {
        setStatus(error, true);
        return;
    }

    PianoAudioEngine::instance().playUiClick();
    setStatus(QStringLiteral("已导出：%1").arg(target), false);
}

void CustomMapPage::handlePlay()
{
    QString error;
    const MapDocument doc = documentFromEditor(&error);
    if (!doc.valid) {
        setStatus(error, true);
        return;
    }

    const Puzzle puzzle = doc.toPuzzle();
    if (!puzzle.valid) {
        setStatus(QStringLiteral("该图案无法转换为关卡"), true);
        return;
    }

    PianoAudioEngine::instance().playPortalChord();
    emit playRequested(puzzle);
}

void CustomMapPage::setAnimationsEnabled(bool enabled)
{
    m_animationsEnabled = enabled;
    for (MonumentCard *card : m_difficultyCards) {
        if (card)
            card->setAnimationsEnabled(enabled);
    }
    for (MonumentButton *button : {m_chooserBackBtn, m_editorBackBtn, m_clearBtn, m_saveBtn,
                                   m_exportBtn, m_playBtn}) {
        if (button)
            button->setAnimationsEnabled(enabled);
    }
    if (m_editor)
        m_editor->setAnimationsEnabled(enabled);
}

}  // namespace nonetgrid
