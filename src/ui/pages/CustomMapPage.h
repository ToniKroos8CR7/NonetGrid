#pragma once

#include "core/model/MapDocument.h"
#include "core/model/Puzzle.h"
#include "core/storage/CustomMapStore.h"
#include "theme/MonumentTheme.h"

#include <QVector>
#include <QWidget>

class QLabel;
class QLineEdit;
class QStackedLayout;

namespace nonetgrid {

class MapEditorWidget;
class MonumentButton;
class MonumentCard;

/**
 * Two stage authoring flow: pick a difficulty (which fixes the grid size), then
 * paint the pattern on an empty canvas and save it as a `.ngmap` document.
 * Only patterns whose row and column clues have a unique solution are accepted.
 */
class CustomMapPage : public QWidget
{
    Q_OBJECT

public:
    explicit CustomMapPage(CustomMapStore *store, QWidget *parent = nullptr);

    void resetToChooser();
    void setAnimationsEnabled(bool enabled);

signals:
    void backRequested();
    void playRequested(const Puzzle &puzzle);
    void libraryChanged();

private:
    QWidget *buildChooserStage();
    QWidget *buildEditorStage();

    void beginEditing(Difficulty difficulty);
    void applyEditorPalette(const ChapterPalette &palette);
    void updateCounter();
    void setStatus(const QString &text, bool isError);

    MapDocument documentFromEditor(QString *error) const;
    void handleSave();
    void handleExport();
    void handlePlay();

    CustomMapStore *m_store = nullptr;
    QStackedLayout *m_stages = nullptr;
    QWidget *m_chooserStage = nullptr;
    QWidget *m_editorStage = nullptr;

    MonumentButton *m_chooserBackBtn = nullptr;
    MonumentButton *m_editorBackBtn = nullptr;
    QVector<MonumentCard *> m_difficultyCards;

    MapEditorWidget *m_editor = nullptr;
    QLineEdit *m_titleEdit = nullptr;
    QLabel *m_sizeLabel = nullptr;
    QLabel *m_counterLabel = nullptr;
    QLabel *m_statusLabel = nullptr;

    MonumentButton *m_clearBtn = nullptr;
    MonumentButton *m_saveBtn = nullptr;
    MonumentButton *m_exportBtn = nullptr;
    MonumentButton *m_playBtn = nullptr;

    Difficulty m_difficulty = Difficulty::Medium;
    ChapterPalette m_palette = MonumentTheme::coverPalette();
    bool m_animationsEnabled = true;
};

}  // namespace nonetgrid
