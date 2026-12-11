#include "app/MainWindow.h"

#include "audio/PianoAudioEngine.h"
#include "core/generator/RandomPuzzleGenerator.h"
#include "core/session/GameSession.h"
#include "core/storage/ProgressStore.h"
#include "theme/MonumentCursor.h"
#include "ui/components/AmbientWhisperOverlay.h"
#include "ui/components/MonumentBackdrop.h"
#include "ui/overlays/RulesOverlay.h"
#include "ui/overlays/SettingsOverlay.h"
#include "ui/pages/CoverPage.h"
#include "ui/pages/CustomMapPage.h"
#include "ui/pages/DifficultyPage.h"
#include "ui/pages/GamePage.h"
#include "ui/pages/ImportPage.h"
#include "ui/pages/LanPage.h"
#include "ui/pages/LevelSelectPage.h"
#include "ui/pages/OnlinePage.h"

#include <QApplication>
#include <QGuiApplication>
#include <QHoverEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QPixmap>
#include <QStackedWidget>
#include <QVBoxLayout>
#include <QVariantAnimation>

#include <cmath>

namespace nonetgrid {
namespace {

// Transient directional cross-fade + subtle architectural slide overlay (280ms)
// Removes itself automatically after completion so steady-state painting has zero overhead.
class PageTransitionOverlay : public QWidget
{
public:
    explicit PageTransitionOverlay(QWidget *parent = nullptr)
        : QWidget(parent)
    {
        setAttribute(Qt::WA_TransparentForMouseEvents);
        setAttribute(Qt::WA_NoSystemBackground);
        hide();

        m_anim = new QVariantAnimation(this);
        m_anim->setDuration(290);
        m_anim->setStartValue(0.0);
        m_anim->setEndValue(1.0);
        m_anim->setEasingCurve(QEasingCurve::OutCubic);
        connect(m_anim, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) {
            m_t = v.toDouble();
            update();
        });
        connect(m_anim, &QVariantAnimation::finished, this, [this] {
            hide();
            m_fromPix = QPixmap();
            m_toPix = QPixmap();
        });
    }

    void start(const QPixmap &fromPix, const QPixmap &toPix, const QPointF &dir)
    {
        m_fromPix = fromPix;
        m_toPix = toPix;
        const qreal len = std::hypot(dir.x(), dir.y());
        m_dir = (len > 0.01) ? (dir / len) : QPointF(0.0, 0.0);
        m_t = 0.0;
        raise();
        show();
        m_anim->stop();
        m_anim->start();
    }

    void stopImmediate()
    {
        m_anim->stop();
        hide();
        m_fromPix = QPixmap();
        m_toPix = QPixmap();
    }

protected:
    void paintEvent(QPaintEvent *event) override
    {
        Q_UNUSED(event)
        QPainter painter(this);
        painter.setRenderHint(QPainter::SmoothPixmapTransform);

        const qreal travel = 20.0;
        if (!m_fromPix.isNull()) {
            painter.save();
            painter.setOpacity(1.0 - m_t);
            painter.drawPixmap(QPointF(-m_dir.x() * travel * m_t, -m_dir.y() * travel * m_t),
                               m_fromPix);
            painter.restore();
        }
        if (!m_toPix.isNull()) {
            painter.save();
            painter.setOpacity(m_t);
            painter.drawPixmap(QPointF(m_dir.x() * travel * (1.0 - m_t),
                                       m_dir.y() * travel * (1.0 - m_t)),
                               m_toPix);
            painter.restore();
        }
    }

private:
    QVariantAnimation *m_anim = nullptr;
    QPixmap m_fromPix;
    QPixmap m_toPix;
    QPointF m_dir{0.0, 0.0};
    qreal m_t = 0.0;
};

}  // namespace

MainWindow::MainWindow(QWidget *parent)
    : QWidget(parent)
{
    setWindowTitle(QStringLiteral("NonetGrid · 数独填空"));
    resize(640, 880);
    setMinimumSize(520, 740);
    setCursor(MonumentCursor::arrow());
    setAttribute(Qt::WA_Hover, true);
    setMouseTracking(true);

    m_progressStore = new ProgressStore(this);
    m_session = new GameSession(this);

    m_backdrop = new MonumentBackdrop(this);
    m_backdrop->setGeometry(rect());

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);

    m_stack = new QStackedWidget;
    m_stack->setAttribute(Qt::WA_TranslucentBackground);

    m_coverPage = new CoverPage(m_progressStore);
    m_difficultyPage = new DifficultyPage(m_progressStore);
    m_levelSelectPage = new LevelSelectPage(m_progressStore);
    m_gamePage = new GamePage(m_session, m_progressStore);
    m_customPage = new CustomMapPage(&m_customMaps);
    m_importPage = new ImportPage(&m_customMaps, m_progressStore);
    m_lanPage = new LanPage;
    m_onlinePage = new OnlinePage;

    m_stack->addWidget(m_coverPage);
    m_stack->addWidget(m_difficultyPage);
    m_stack->addWidget(m_levelSelectPage);
    m_stack->addWidget(m_gamePage);
    m_stack->addWidget(m_customPage);
    m_stack->addWidget(m_importPage);
    m_stack->addWidget(m_lanPage);
    m_stack->addWidget(m_onlinePage);
    layout->addWidget(m_stack);

    m_whisperOverlay = new AmbientWhisperOverlay(this);
    m_whisperOverlay->setGeometry(rect());
    m_transitionOverlay = new PageTransitionOverlay(this);
    m_rulesOverlay = new RulesOverlay(this);
    m_rulesOverlay->hide();
    m_settingsOverlay = new SettingsOverlay(m_progressStore, this);
    m_settingsOverlay->hide();

    if (qApp)
        qApp->installEventFilter(this);

    // Cover -> Chapters (after staircase alignment & door open)
    connect(m_coverPage, &CoverPage::startRequested, this, [this] {
        m_difficultyPage->setRandomMode(false);
        m_difficultyPage->refreshProgress();
        transitionTo(m_difficultyPage, MonumentTheme::coverPalette(), QPointF(0.0, -1.0));
    });
    connect(m_coverPage, &CoverPage::randomMapRequested, this, [this] {
        m_difficultyPage->setRandomMode(true);
        transitionTo(m_difficultyPage, MonumentTheme::coverPalette(), QPointF(0.0, -1.0));
    });
    connect(m_coverPage, &CoverPage::rulesRequested, this, &MainWindow::showRules);
    connect(m_coverPage, &CoverPage::settingsRequested, this, &MainWindow::showSettings);

    // Cover -> Custom editor / Import shelf
    connect(m_coverPage, &CoverPage::customMapRequested, this, [this] {
        m_customPage->resetToChooser();
        transitionTo(m_customPage, MonumentTheme::coverPalette(), QPointF(0.0, -1.0));
    });
    connect(m_coverPage, &CoverPage::importRequested, this, [this] {
        m_importPage->refresh();
        transitionTo(m_importPage, MonumentTheme::coverPalette(), QPointF(0.0, -1.0));
    });
    connect(m_customPage, &CustomMapPage::backRequested, this, [this] {
        m_coverPage->resetDoorState();
        m_coverPage->refreshProgress();
        transitionTo(m_coverPage, MonumentTheme::coverPalette(), QPointF(0.0, 1.0));
    });
    connect(m_importPage, &ImportPage::backRequested, this, [this] {
        m_coverPage->resetDoorState();
        m_coverPage->refreshProgress();
        transitionTo(m_coverPage, MonumentTheme::coverPalette(), QPointF(0.0, 1.0));
    });

    // Cover -> LAN lobby, and the LAN race <-> game page handshake
    connect(m_coverPage, &CoverPage::lanRequested, this, [this] {
        m_lanPage->resetToLobby();
        transitionTo(m_lanPage, MonumentTheme::coverPalette(), QPointF(0.0, -1.0));
    });
    connect(m_lanPage, &LanPage::backRequested, this, [this] {
        m_coverPage->resetDoorState();
        m_coverPage->refreshProgress();
        transitionTo(m_coverPage, MonumentTheme::coverPalette(), QPointF(0.0, 1.0));
    });
    connect(m_lanPage, &LanPage::playRequested, this,
            [this](const Puzzle &puzzle, const QString &opponentName, int) {
                m_gameOrigin = GameOrigin::Lan;
                m_gamePage->startVersusPuzzle(puzzle, opponentName);
                transitionTo(m_gamePage, MonumentTheme::paletteFor(puzzle.difficulty),
                             QPointF(0.0, -1.0));
            });
    connect(m_lanPage, &LanPage::opponentFinished, this, [this](qint64 elapsedMs) {
        m_gamePage->setVersusOpponentFinished(elapsedMs);
    });
    connect(m_gamePage, &GamePage::versusFinished, this, [this](qint64 elapsedMs, int hints) {
        if (m_gameOrigin == GameOrigin::Online)
            m_onlinePage->handleLocalFinished(elapsedMs, hints);
        else
            m_lanPage->handleLocalFinished(elapsedMs, hints);
    });
    connect(m_gamePage, &GamePage::versusSurrendered, this, [this] {
        if (m_gameOrigin == GameOrigin::Online)
            m_onlinePage->handleLocalSurrender();
        else if (m_gameOrigin == GameOrigin::Lan)
            m_lanPage->handleLocalSurrender();
    });
    connect(m_gamePage, &GamePage::versusProgressChanged, this, [this](int percent) {
        if (m_gameOrigin == GameOrigin::Online)
            m_onlinePage->handleLocalProgress(percent);
        else if (m_gameOrigin == GameOrigin::Lan)
            m_lanPage->handleLocalProgress(percent);
    });
    connect(m_onlinePage, &OnlinePage::opponentProgress, this, [this](int percent) {
        m_gamePage->setVersusOpponentProgress(percent);
    });
    connect(m_lanPage, &LanPage::opponentProgress, this, [this](int percent) {
        m_gamePage->setVersusOpponentProgress(percent);
    });
    connect(m_lanPage, &LanPage::raceFinished, this, [this] {
        const Puzzle &puzzle = m_session->puzzle();
        transitionTo(m_lanPage, MonumentTheme::paletteFor(puzzle.difficulty), QPointF(0.0, 1.0));
    });
    // Cover -> Online lobby, and the online race <-> game page handshake
    connect(m_coverPage, &CoverPage::onlineRequested, this, [this] {
        m_onlinePage->resetToLobby();
        transitionTo(m_onlinePage, MonumentTheme::coverPalette(), QPointF(0.0, -1.0));
    });
    connect(m_onlinePage, &OnlinePage::backRequested, this, [this] {
        m_coverPage->resetDoorState();
        m_coverPage->refreshProgress();
        transitionTo(m_coverPage, MonumentTheme::coverPalette(), QPointF(0.0, 1.0));
    });
    connect(m_onlinePage, &OnlinePage::playRequested, this,
            [this](const Puzzle &puzzle, const QString &opponentName, int) {
                m_gameOrigin = GameOrigin::Online;
                m_gamePage->startVersusPuzzle(puzzle, opponentName);
                transitionTo(m_gamePage, MonumentTheme::paletteFor(puzzle.difficulty),
                             QPointF(0.0, -1.0));
            });
    connect(m_onlinePage, &OnlinePage::opponentFinished, this, [this](qint64 elapsedMs) {
        m_gamePage->setVersusOpponentFinished(elapsedMs);
    });
    connect(m_onlinePage, &OnlinePage::raceFinished, this, [this] {
        const Puzzle &puzzle = m_session->puzzle();
        transitionTo(m_onlinePage, MonumentTheme::paletteFor(puzzle.difficulty),
                     QPointF(0.0, 1.0));
    });

    connect(m_customPage, &CustomMapPage::libraryChanged, this, [this] {
        m_importPage->refresh();
    });
    connect(m_customPage, &CustomMapPage::playRequested, this, [this](const Puzzle &puzzle) {
        m_gameOrigin = GameOrigin::Custom;
        m_gamePage->startPuzzle(puzzle);
        transitionTo(m_gamePage, MonumentTheme::paletteFor(puzzle.difficulty), QPointF(0.0, -1.0));
    });
    connect(m_importPage, &ImportPage::mapSelected, this, [this](const Puzzle &puzzle) {
        m_gameOrigin = GameOrigin::Import;
        m_gamePage->startPuzzle(puzzle);
        transitionTo(m_gamePage, MonumentTheme::paletteFor(puzzle.difficulty), QPointF(0.0, -1.0));
    });

    // Chapters -> Cover / Chapter Levels (aligned with the island's bridge vector!)
    connect(m_difficultyPage, &DifficultyPage::backRequested, this, [this] {
        m_coverPage->resetDoorState();
        m_coverPage->refreshProgress();
        transitionTo(m_coverPage, MonumentTheme::coverPalette(), QPointF(0.0, 1.0));
    });
    connect(m_difficultyPage, &DifficultyPage::difficultySelected, this,
            [this](Difficulty diff, const QPointF &bridgeDir) {
                m_lastChapterBridgeDir = bridgeDir;
                if (m_difficultyPage->randomMode()) {
                    QGuiApplication::setOverrideCursor(Qt::WaitCursor);
                    const Puzzle puzzle = RandomPuzzleGenerator::generate(diff);
                    QGuiApplication::restoreOverrideCursor();
                    m_gameOrigin = GameOrigin::Random;
                    m_gamePage->startPuzzle(puzzle);
                    transitionTo(m_gamePage, MonumentTheme::paletteFor(diff), bridgeDir);
                    return;
                }
                m_levelSelectPage->setDifficulty(diff);
                transitionTo(m_levelSelectPage, MonumentTheme::paletteFor(diff), bridgeDir);
            });

    // LevelSelect -> Chapters / Game
    connect(m_levelSelectPage, &LevelSelectPage::backRequested, this, [this] {
        m_difficultyPage->refreshProgress();
        transitionTo(m_difficultyPage, MonumentTheme::coverPalette(), -m_lastChapterBridgeDir);
    });
    connect(m_levelSelectPage, &LevelSelectPage::puzzleSelected, this,
            [this](const Puzzle &puzzle) {
                m_gameOrigin = GameOrigin::Library;
                m_gamePage->startPuzzle(puzzle);
                transitionTo(m_gamePage, MonumentTheme::paletteFor(puzzle.difficulty),
                             QPointF(0.0, -1.0));
            });

    // Game -> back to wherever the puzzle was launched from
    connect(m_gamePage, &GamePage::backRequested, this, [this] {
        switch (m_gameOrigin) {
        case GameOrigin::Custom:
            transitionTo(m_customPage, MonumentTheme::coverPalette(), QPointF(0.0, 1.0));
            break;
        case GameOrigin::Import:
            m_importPage->refresh();
            transitionTo(m_importPage, MonumentTheme::coverPalette(), QPointF(0.0, 1.0));
            break;
        case GameOrigin::Online:
            m_onlinePage->handleGameBackRequested();
            transitionTo(m_onlinePage, MonumentTheme::coverPalette(), QPointF(0.0, 1.0));
            break;
        case GameOrigin::Lan:
            m_lanPage->handleGameBackRequested();
            transitionTo(m_lanPage, MonumentTheme::coverPalette(), QPointF(0.0, 1.0));
            break;
        case GameOrigin::Random:
            transitionTo(m_difficultyPage, MonumentTheme::paletteFor(m_session->puzzle().difficulty),
                         QPointF(0.0, 1.0));
            break;
        case GameOrigin::Library:
        default:
            m_levelSelectPage->refresh();
            transitionTo(m_levelSelectPage,
                         MonumentTheme::paletteFor(m_session->puzzle().difficulty),
                         QPointF(0.0, 1.0));
            break;
        }
    });
    connect(m_gamePage, &GamePage::rulesRequested, this, &MainWindow::showRules);
    connect(m_gamePage, &GamePage::settingsRequested, this, &MainWindow::showSettings);

    connect(m_rulesOverlay, &OverlayBase::closed, m_rulesOverlay, &QWidget::hide);
    connect(m_settingsOverlay, &OverlayBase::closed, m_settingsOverlay, &QWidget::hide);
    connect(m_progressStore, &ProgressStore::settingsChanged, this, [this] {
        applyAnimationSettings();
        m_gamePage->applySettings();
    });

    applyAnimationSettings();
    m_stack->setCurrentWidget(m_coverPage);
}

MainWindow::~MainWindow()
{
    m_gamePage->saveProgress();
    if (qApp)
        qApp->removeEventFilter(this);
}

void MainWindow::transitionTo(QWidget *page, const ChapterPalette &palette, const QPointF &direction)
{
    if (!page || m_stack->currentWidget() == page)
        return;

    m_whisperOverlay->setChapterPalette(palette);
    if (m_settingsOverlay)
        m_settingsOverlay->setResetEnabled(page != m_gamePage);

    auto *overlay = static_cast<PageTransitionOverlay *>(m_transitionOverlay);
    if (!m_animationsEnabled || !isVisible()) {
        overlay->stopImmediate();
        m_backdrop->setPalette(palette, true);
        m_stack->setCurrentWidget(page);
        return;
    }

    const QPixmap fromPix = grab();
    m_backdrop->setPalette(palette, true);
    m_stack->setCurrentWidget(page);
    const QPixmap toPix = grab();

    overlay->setGeometry(rect());
    overlay->start(fromPix, toPix, direction);
}

void MainWindow::showRules()
{
    m_rulesOverlay->setGeometry(rect());
    m_rulesOverlay->raise();
    m_rulesOverlay->show();
    m_rulesOverlay->setFocus();
}

void MainWindow::showSettings()
{
    m_settingsOverlay->syncFromStore();
    m_settingsOverlay->setGeometry(rect());
    m_settingsOverlay->raise();
    m_settingsOverlay->show();
    m_settingsOverlay->setFocus();
}

void MainWindow::applyAnimationSettings()
{
    const AppSettings s = m_progressStore->settings();
    m_animationsEnabled = s.animatedBackdrop;
    PianoAudioEngine::instance().setEnabled(s.soundEnabled);

    m_backdrop->setAnimated(m_animationsEnabled);
    m_whisperOverlay->setAnimationsEnabled(m_animationsEnabled);
    m_coverPage->setAnimationsEnabled(m_animationsEnabled);
    m_difficultyPage->setAnimationsEnabled(m_animationsEnabled);
    m_levelSelectPage->setAnimationsEnabled(m_animationsEnabled);
    m_customPage->setAnimationsEnabled(m_animationsEnabled);
    m_importPage->setAnimationsEnabled(m_animationsEnabled);
    m_lanPage->setAnimationsEnabled(m_animationsEnabled);
    m_onlinePage->setAnimationsEnabled(m_animationsEnabled);
    if (!m_animationsEnabled)
        static_cast<PageTransitionOverlay *>(m_transitionOverlay)->stopImmediate();
}

bool MainWindow::eventFilter(QObject *watched, QEvent *event)
{
    if (!m_animationsEnabled)
        return QWidget::eventFilter(watched, event);

    auto *w = qobject_cast<QWidget *>(watched);
    if (!w || w->window() != this)
        return QWidget::eventFilter(watched, event);

    switch (event->type()) {
    case QEvent::HoverMove: {
        if (w == this) {
            const auto *he = static_cast<QHoverEvent *>(event);
            m_backdrop->notifyPointerMove(he->position());
            m_whisperOverlay->addMoveMote(he->position());
        }
        break;
    }
    case QEvent::MouseMove: {
        const auto *me = static_cast<QMouseEvent *>(event);
        const QPointF localPos = w->mapTo(this, me->position().toPoint());
        m_backdrop->notifyPointerMove(localPos);
        m_whisperOverlay->addMoveMote(localPos);
        break;
    }
    case QEvent::MouseButtonPress: {
        const auto *me = static_cast<QMouseEvent *>(event);
        if (me->button() == Qt::LeftButton || me->button() == Qt::RightButton) {
            const QPointF localPos = w->mapTo(this, me->position().toPoint());
            m_backdrop->notifyPointerClick(localPos);
            m_whisperOverlay->addClickRipple(localPos, me->button() == Qt::LeftButton);
        }
        break;
    }
    default:
        break;
    }

    return QWidget::eventFilter(watched, event);
}

void MainWindow::mousePressEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton) {
        // Playful quiet sky/margin tap: whisper-soft high piano harmonic echo
        PianoAudioEngine::instance().playHoverSoft();
    }
    QWidget::mousePressEvent(event);
}

void MainWindow::leaveEvent(QEvent *event)
{
    QWidget::leaveEvent(event);
    m_backdrop->notifyPointerLeave();
}

void MainWindow::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    m_backdrop->setGeometry(rect());
    m_whisperOverlay->setGeometry(rect());
    m_transitionOverlay->setGeometry(rect());
    m_rulesOverlay->setGeometry(rect());
    m_settingsOverlay->setGeometry(rect());
}

}  // namespace nonetgrid
