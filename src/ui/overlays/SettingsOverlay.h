#pragma once

#include "ui/overlays/OverlayBase.h"

namespace nonetgrid {

class MonumentButton;
class ProgressStore;
class PillSwitch;

class SettingsOverlay : public OverlayBase
{
    Q_OBJECT

public:
    explicit SettingsOverlay(ProgressStore *progressStore, QWidget *parent = nullptr);
    void syncFromStore();
    /// Destructive "reset records" is disabled while a game/race is on screen.
    void setResetEnabled(bool enabled);

private:
    ProgressStore *m_progressStore = nullptr;
    PillSwitch *m_autoCrossSwitch = nullptr;
    PillSwitch *m_crosshairSwitch = nullptr;
    PillSwitch *m_backdropAnimSwitch = nullptr;
    PillSwitch *m_soundSwitch = nullptr;
    MonumentButton *m_resetProgBtn = nullptr;
    bool m_resetEnabled = true;
};

}  // namespace nonetgrid
