#pragma once

#include <QObject>

#include <atomic>
#include <cstdint>
#include <memory>
#include <vector>

namespace nonetgrid {

class PianoAudioEngine
{
public:
    static PianoAudioEngine &instance();

    void setEnabled(bool enabled);
    bool isEnabled() const;

    // Musical triggers — every interaction weaves into a serene Db-major9 piano piece
    void playUiClick();
    void playHoverSoft();
    void playPortalChord();
    void playTileFill(int row = -1, int col = -1);
    void playTileCross();
    void playTileErase();
    void playLineComplete();
    void playUndo();
    void playRedo();
    void playHintChime();
    void playVictoryMelody();

    void shutdown();

private:
    PianoAudioEngine();
    ~PianoAudioEngine();

    PianoAudioEngine(const PianoAudioEngine &) = delete;
    PianoAudioEngine &operator=(const PianoAudioEngine &) = delete;

    void ensureStarted();
    void enqueueNote(int midiNote, float velocity, float durationSec,
                     float delaySec = 0.0f, float brightness = 1.0f);

    struct Impl;
    std::unique_ptr<Impl> m_impl;
};

}  // namespace nonetgrid
