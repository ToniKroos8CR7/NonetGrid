#pragma once

#include "core/model/MapDocument.h"
#include "core/model/Puzzle.h"
#include "core/storage/CustomMapStore.h"
#include "theme/MonumentTheme.h"

#include <QWidget>

class QLabel;
class QScrollArea;
class QVBoxLayout;

namespace nonetgrid {

class MonumentButton;
class ProgressStore;

/**
 * Shelf of external levels: every `.ngmap` in the store directory, with its
 * difficulty and best time, plus a button to import new files.
 */
class ImportPage : public QWidget
{
    Q_OBJECT

public:
    ImportPage(CustomMapStore *store, ProgressStore *progressStore, QWidget *parent = nullptr);

    void refresh();
    void setAnimationsEnabled(bool enabled);

signals:
    void backRequested();
    void mapSelected(const Puzzle &puzzle);

private:
    void handleImport();
    void rebuildList();
    void setStatus(const QString &text, bool isError);

    CustomMapStore *m_store = nullptr;
    ProgressStore *m_progressStore = nullptr;

    MonumentButton *m_backBtn = nullptr;
    MonumentButton *m_importBtn = nullptr;
    QLabel *m_hintLabel = nullptr;
    QLabel *m_statusLabel = nullptr;
    QScrollArea *m_scroll = nullptr;
    QWidget *m_listContent = nullptr;
    QVBoxLayout *m_listLayout = nullptr;

    ChapterPalette m_palette = MonumentTheme::coverPalette();
    bool m_animationsEnabled = true;
};

}  // namespace nonetgrid
