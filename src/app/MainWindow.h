#pragma once

#include "core/model/Puzzle.h"
#include "core/storage/CustomMapStore.h"
#include "theme/MonumentTheme.h"

#include <QPointF>
#include <QWidget>

class QStackedWidget;

namespace nonetgrid {

class AmbientWhisperOverlay;
class CoverPage;
class CustomMapPage;
class DifficultyPage;
class GamePage;
class GameSession;
class ImportPage;
class LanPage;
class LevelSelectPage;
class OnlinePage;
class MonumentBackdrop;
class ProgressStore;
class RulesOverlay;
class SettingsOverlay;

class MainWindow : public QWidget
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void leaveEvent(QEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;

private:
    /// Where the running puzzle was launched from, so "back" returns there.
    enum class GameOrigin { Library, Custom, Import, Lan, Online, Random };

    void transitionTo(QWidget *page, const ChapterPalette &palette,
                      const QPointF &direction = QPointF(0.0, 0.0));
    void showRules();
    void showSettings();
    void applyAnimationSettings();

    ProgressStore *m_progressStore = nullptr;
    GameSession *m_session = nullptr;
    CustomMapStore m_customMaps;

    MonumentBackdrop *m_backdrop = nullptr;
    QStackedWidget *m_stack = nullptr;
    AmbientWhisperOverlay *m_whisperOverlay = nullptr;
    QWidget *m_transitionOverlay = nullptr;

    CoverPage *m_coverPage = nullptr;
    DifficultyPage *m_difficultyPage = nullptr;
    LevelSelectPage *m_levelSelectPage = nullptr;
    GamePage *m_gamePage = nullptr;
    CustomMapPage *m_customPage = nullptr;
    ImportPage *m_importPage = nullptr;
    LanPage *m_lanPage = nullptr;
    OnlinePage *m_onlinePage = nullptr;

    GameOrigin m_gameOrigin = GameOrigin::Library;

    RulesOverlay *m_rulesOverlay = nullptr;
    SettingsOverlay *m_settingsOverlay = nullptr;

    QPointF m_lastChapterBridgeDir{0.0, -1.0};
    bool m_animationsEnabled = true;
};

}  // namespace nonetgrid
