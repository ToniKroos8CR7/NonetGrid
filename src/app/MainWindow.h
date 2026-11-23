#pragma once

#include "core/model/Puzzle.h"
#include "theme/MonumentTheme.h"

#include <QPointF>
#include <QWidget>

class QStackedWidget;

namespace nonetgrid {

class AmbientWhisperOverlay;
class CoverPage;
class DifficultyPage;
class GamePage;
class GameSession;
class LevelSelectPage;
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
    void transitionTo(QWidget *page, const ChapterPalette &palette,
                      const QPointF &direction = QPointF(0.0, 0.0));
    void showRules();
    void showSettings();
    void applyAnimationSettings();

    ProgressStore *m_progressStore = nullptr;
    GameSession *m_session = nullptr;

    MonumentBackdrop *m_backdrop = nullptr;
    QStackedWidget *m_stack = nullptr;
    AmbientWhisperOverlay *m_whisperOverlay = nullptr;
    QWidget *m_transitionOverlay = nullptr;

    CoverPage *m_coverPage = nullptr;
    DifficultyPage *m_difficultyPage = nullptr;
    LevelSelectPage *m_levelSelectPage = nullptr;
    GamePage *m_gamePage = nullptr;

    RulesOverlay *m_rulesOverlay = nullptr;
    SettingsOverlay *m_settingsOverlay = nullptr;

    QPointF m_lastChapterBridgeDir{0.0, -1.0};
    bool m_animationsEnabled = true;
};

}  // namespace nonetgrid
