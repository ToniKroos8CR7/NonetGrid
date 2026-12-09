#pragma once

#include <QWidget>

namespace nonetgrid {

class MonumentButton;
class ProgressStore;

class CoverPage : public QWidget
{
    Q_OBJECT

public:
    explicit CoverPage(ProgressStore *progressStore, QWidget *parent = nullptr);

    void refreshProgress();
    void resetDoorState();
    void setAnimationsEnabled(bool enabled);

signals:
    void startRequested();
    void randomMapRequested();
    void customMapRequested();
    void importRequested();
    void lanRequested();
    void onlineRequested();
    void rulesRequested();
    void settingsRequested();

protected:
    void mouseMoveEvent(QMouseEvent *event) override;
    void leaveEvent(QEvent *event) override;

private:
    void handleStartClicked();

    ProgressStore *m_progressStore = nullptr;
    QWidget *m_stage = nullptr;
    QWidget *m_progressDots = nullptr;
    MonumentButton *m_startBtn = nullptr;
    MonumentButton *m_randomBtn = nullptr;
    MonumentButton *m_customBtn = nullptr;
    MonumentButton *m_importBtn = nullptr;
    MonumentButton *m_lanBtn = nullptr;
    MonumentButton *m_onlineBtn = nullptr;
    MonumentButton *m_rulesBtn = nullptr;
    MonumentButton *m_settingsBtn = nullptr;
    bool m_entering = false;
    bool m_animationsEnabled = true;
};

}  // namespace nonetgrid
