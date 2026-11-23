#include "audio/PianoAudioEngine.h"

#include <QElapsedTimer>
#include <QtGlobal>

#include <algorithm>
#include <array>
#include <cmath>
#include <mutex>
#include <thread>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <mmsystem.h>
#endif

namespace nonetgrid {
namespace {

constexpr int kSampleRate = 44100;
constexpr int kChannels = 2;
constexpr int kFramesPerBuffer = 512;
constexpr int kNumBuffers = 4;
constexpr int kMaxVoices = 28;
constexpr float kTwoPi = 6.28318530717958647692f;

// 48-note serene solo piano piece in Db major 9 ("Monument Reverie")
// Designed so every individual tap, drag sequence, or pause stays warmly lyrical and consonant.
constexpr std::array<int, 48> kMelodyNotes = {
    // Phrase I — quiet dawn rising (Db maj9)
    65, 68, 73, 72, 70, 68,   65, 63, 65, 68, 70, 68,
    // Phrase II — luminous upper terrace (Bbm9 / Gb maj7)
    70, 73, 77, 75, 73, 72,   70, 68, 70, 73, 72, 68,
    // Phrase III — stone courtyard reflection (Ebm9 / Ab13)
    66, 70, 75, 73, 72, 70,   68, 66, 65, 68, 72, 70,
    // Phrase IV — warm golden cadence back home (Ab7sus4 -> Db maj9)
    68, 72, 75, 73, 70, 68,   65, 63, 65, 68, 73, 77
};

// Gentle left-hand accompaniment bass note paired at phrase/bar boundaries (every 6 melody steps)
constexpr std::array<int, 8> kPhraseBassNotes = {
    49, // Db3
    56, // Ab3
    46, // Bb2
    54, // Gb3
    51, // Eb3
    56, // Ab3
    53, // F3
    49  // Db3
};

// Delicate high-register tones for cross-marking ("una corda" muted harmonic touch)
constexpr std::array<int, 6> kCrossSparkNotes = {
    77, 80, 82, 84, 85, 80
};

float midiToFreq(int midiNote)
{
    return 440.0f * std::pow(2.0f, (static_cast<float>(midiNote) - 69.0f) / 12.0f);
}

struct PendingNote {
    int midiNote = 65;
    float velocity = 0.5f;
    float durationSec = 1.6f;
    int delaySamples = 0;
    float brightness = 1.0f;
};

struct PianoVoice {
    bool active = false;
    int age = 0;
    int delaySamples = 0;
    int samplePos = 0;
    int maxSamples = kSampleRate * 3;
    float velocity = 0.0f;
    float brightness = 1.0f;
    float panL = 0.707f;
    float panR = 0.707f;

    // Fundamental + 5 overtones + slightly detuned unison string for warm felt-piano bloom
    std::array<float, 6> phase{};
    std::array<float, 6> phaseInc{};
    std::array<float, 6> env{};
    std::array<float, 6> envDecay{};
    float unisonPhase = 0.0f;
    float unisonInc = 0.0f;

    // Subtle warm felt-hammer thump body
    float hammerPhase = 0.0f;
    float hammerInc = 0.0f;
    float hammerEnv = 0.0f;

    void trigger(const PendingNote &note)
    {
        active = true;
        age = 0;
        delaySamples = std::max(0, note.delaySamples);
        samplePos = 0;
        velocity = std::clamp(note.velocity, 0.04f, 1.0f);
        brightness = std::clamp(note.brightness, 0.35f, 1.4f);

        const float f0 = midiToFreq(note.midiNote);
        const float pitchNorm = std::clamp((static_cast<float>(note.midiNote) - 36.0f) / 60.0f, 0.0f, 1.0f);

        // Stereo grand-piano key-bed pan (bass slightly left, treble slightly right)
        const float pan = std::clamp((pitchNorm - 0.5f) * 0.52f, -0.32f, 0.32f);
        const float angle = (pan + 1.0f) * 0.78539816f;
        panL = std::cos(angle);
        panR = std::sin(angle);

        // Piano string inharmonicity constant B (slightly higher on treble strings)
        const float B = 0.00018f + 0.00024f * pitchNorm;

        // Higher notes decay naturally faster than bass strings
        const float baseDuration = std::max(0.28f, note.durationSec * (1.22f - 0.55f * pitchNorm));
        maxSamples = static_cast<int>(baseDuration * static_cast<float>(kSampleRate) * 1.45f);

        static constexpr std::array<float, 6> kBaseAmp = {1.00f, 0.43f, 0.19f, 0.095f, 0.046f, 0.022f};
        for (int h = 0; h < 6; ++h) {
            const float k = static_cast<float>(h + 1);
            const float fk = k * f0 * std::sqrt(1.0f + B * k * k);
            phase[h] = 0.0f;
            phaseInc[h] = (fk < 0.45f * static_cast<float>(kSampleRate))
                              ? (kTwoPi * fk / static_cast<float>(kSampleRate))
                              : 0.0f;

            // Softer velocities and lower brightness emphasize warm lower partials (felt piano)
            const float brightScale = std::pow(brightness * (0.65f + 0.45f * velocity),
                                               static_cast<float>(h) * 0.65f);
            env[h] = kBaseAmp[h] * brightScale;

            // Higher harmonics damp faster than fundamental
            const float harmonicTau = baseDuration / (1.0f + 0.68f * static_cast<float>(h));
            envDecay[h] = std::exp(-3.4f / (std::max(0.06f, harmonicTau) * static_cast<float>(kSampleRate)));
        }

        // Second unison string detuned ~0.6 cents for natural acoustic chorus warmth
        unisonPhase = 0.37f;
        unisonInc = kTwoPi * (f0 * 1.00035f) / static_cast<float>(kSampleRate);

        // Felt-hammer soft wooden body resonance (~165-240 Hz, ~9ms decay)
        hammerPhase = 0.0f;
        hammerInc = kTwoPi * (165.0f + 75.0f * pitchNorm) / static_cast<float>(kSampleRate);
        hammerEnv = 0.18f * velocity;
    }

    bool renderSample(float &outL, float &outR)
    {
        if (!active)
            return false;
        ++age;
        if (delaySamples > 0) {
            --delaySamples;
            return true;
        }
        if (samplePos >= maxSamples) {
            active = false;
            return false;
        }

        // Smooth 4.5ms felt attack ramp (prevents any digital click)
        constexpr float kAttackSamples = 200.0f;
        float attack = 1.0f;
        if (samplePos < static_cast<int>(kAttackSamples)) {
            const float t = static_cast<float>(samplePos) / kAttackSamples;
            attack = 0.5f - 0.5f * std::cos(t * 3.14159265f);
        }

        // Smooth 30ms release fade at end of voice tail
        float release = 1.0f;
        const int remaining = maxSamples - samplePos;
        if (remaining < 1320)
            release = static_cast<float>(remaining) / 1320.0f;

        float sig = 0.0f;
        for (int h = 0; h < 6; ++h) {
            if (phaseInc[h] <= 0.0f)
                continue;
            sig += std::sin(phase[h]) * env[h];
            phase[h] += phaseInc[h];
            if (phase[h] >= kTwoPi)
                phase[h] -= kTwoPi;
            env[h] *= envDecay[h];
        }

        // Blend subtle detuned unison fundamental
        sig += 0.34f * std::sin(unisonPhase) * env[0];
        unisonPhase += unisonInc;
        if (unisonPhase >= kTwoPi)
            unisonPhase -= kTwoPi;

        // Add subtle warm felt-hammer tap transient
        if (hammerEnv > 0.0005f) {
            sig += std::sin(hammerPhase) * hammerEnv;
            hammerPhase += hammerInc;
            hammerEnv *= 0.991f;
        }

        const float gain = sig * velocity * attack * release * 0.24f;
        outL += gain * panL;
        outR += gain * panR;

        ++samplePos;
        if (env[0] < 0.0004f && samplePos > 4410) {
            active = false;
            return false;
        }
        return true;
    }
};

// Lightweight warm stereo stone-hall ambience (4 prime delay lines with gentle lowpass damping)
class CourtyardReverb
{
public:
    CourtyardReverb()
    {
        // Prime-spaced delay lengths (~29ms, ~43ms, ~61ms, ~83ms)
        m_lines[0].buf.assign(1283, 0.0f);
        m_lines[1].buf.assign(1901, 0.0f);
        m_lines[2].buf.assign(2693, 0.0f);
        m_lines[3].buf.assign(3659, 0.0f);
    }

    void process(float inL, float inR, float &outL, float &outR)
    {
        const float mono = 0.5f * (inL + inR);
        float wetL = 0.0f;
        float wetR = 0.0f;

        for (int i = 0; i < 4; ++i) {
            auto &line = m_lines[i];
            const float delayed = line.buf[line.pos];
            // Single-pole low-pass in feedback path -> warm stone absorption (no metallic ring!)
            line.lp = 0.68f * delayed + 0.32f * line.lp;
            line.buf[line.pos] = mono + line.lp * 0.36f;
            if (++line.pos >= line.buf.size())
                line.pos = 0;

            if (i % 2 == 0)
                wetL += line.lp;
            else
                wetR += line.lp;
        }

        outL = inL + wetL * 0.14f;
        outR = inR + wetR * 0.14f;
    }

private:
    struct DelayLine {
        std::vector<float> buf;
        std::size_t pos = 0;
        float lp = 0.0f;
    };
    std::array<DelayLine, 4> m_lines;
};

}  // namespace

struct PianoAudioEngine::Impl {
    std::atomic<bool> enabled{true};
    std::atomic<bool> running{false};
    std::atomic<bool> stopRequested{false};
    bool initAttempted = false;

    std::mutex queueMutex;
    std::vector<PendingNote> incomingNotes;

    std::array<PianoVoice, kMaxVoices> voices{};
    CourtyardReverb reverb;

    int melodyIndex = 0;
    int crossIndex = 0;
    QElapsedTimer fillThrottle;
    QElapsedTimer hoverThrottle;

#ifdef _WIN32
    HWAVEOUT hWaveOut = nullptr;
    HANDLE wakeEvent = nullptr;
    std::thread audioThread;
    std::array<WAVEHDR, kNumBuffers> headers{};
    std::array<std::array<int16_t, kFramesPerBuffer * kChannels>, kNumBuffers> pcmBuffers{};
#endif

    void drainIncoming()
    {
        std::vector<PendingNote> batch;
        {
            std::lock_guard<std::mutex> lock(queueMutex);
            if (incomingNotes.empty())
                return;
            batch.swap(incomingNotes);
        }

        for (const PendingNote &note : batch) {
            int slot = -1;
            int oldestAge = -1;
            int oldestSlot = 0;
            for (int i = 0; i < kMaxVoices; ++i) {
                if (!voices[i].active) {
                    slot = i;
                    break;
                }
                if (voices[i].age > oldestAge) {
                    oldestAge = voices[i].age;
                    oldestSlot = i;
                }
            }
            voices[slot >= 0 ? slot : oldestSlot].trigger(note);
        }
    }

    void renderBlock(int16_t *outInterleaved, int numFrames)
    {
        drainIncoming();

        for (int f = 0; f < numFrames; ++f) {
            float dryL = 0.0f;
            float dryR = 0.0f;
            for (PianoVoice &v : voices) {
                if (v.active)
                    v.renderSample(dryL, dryR);
            }

            float wetL = 0.0f;
            float wetR = 0.0f;
            reverb.process(dryL, dryR, wetL, wetR);

            // Soft musical warmth limiter
            const float satL = std::tanh(wetL * 1.12f);
            const float satR = std::tanh(wetR * 1.12f);

            outInterleaved[f * 2] = static_cast<int16_t>(std::clamp(satL * 31000.0f, -32767.0f, 32767.0f));
            outInterleaved[f * 2 + 1] = static_cast<int16_t>(std::clamp(satR * 31000.0f, -32767.0f, 32767.0f));
        }
    }

#ifdef _WIN32
    void audioLoop()
    {
        for (int i = 0; i < kNumBuffers; ++i) {
            renderBlock(pcmBuffers[i].data(), kFramesPerBuffer);
            headers[i] = {};
            headers[i].lpData = reinterpret_cast<LPSTR>(pcmBuffers[i].data());
            headers[i].dwBufferLength = static_cast<DWORD>(pcmBuffers[i].size() * sizeof(int16_t));
            waveOutPrepareHeader(hWaveOut, &headers[i], sizeof(WAVEHDR));
            waveOutWrite(hWaveOut, &headers[i], sizeof(WAVEHDR));
        }

        while (!stopRequested.load(std::memory_order_relaxed)) {
            WaitForSingleObject(wakeEvent, 40);
            if (stopRequested.load(std::memory_order_relaxed))
                break;

            for (int i = 0; i < kNumBuffers; ++i) {
                if ((headers[i].dwFlags & WHDR_DONE) != 0) {
                    renderBlock(pcmBuffers[i].data(), kFramesPerBuffer);
                    waveOutWrite(hWaveOut, &headers[i], sizeof(WAVEHDR));
                }
            }
        }

        waveOutReset(hWaveOut);
        for (int i = 0; i < kNumBuffers; ++i)
            waveOutUnprepareHeader(hWaveOut, &headers[i], sizeof(WAVEHDR));
        waveOutClose(hWaveOut);
        hWaveOut = nullptr;
        CloseHandle(wakeEvent);
        wakeEvent = nullptr;
        running.store(false, std::memory_order_release);
    }
#endif
};

PianoAudioEngine &PianoAudioEngine::instance()
{
    static PianoAudioEngine s_engine;
    return s_engine;
}

PianoAudioEngine::PianoAudioEngine()
    : m_impl(std::make_unique<Impl>())
{
    m_impl->fillThrottle.start();
    m_impl->hoverThrottle.start();
}

PianoAudioEngine::~PianoAudioEngine()
{
    shutdown();
}

void PianoAudioEngine::setEnabled(bool enabled)
{
    m_impl->enabled.store(enabled, std::memory_order_release);
}

bool PianoAudioEngine::isEnabled() const
{
    return m_impl->enabled.load(std::memory_order_acquire);
}

void PianoAudioEngine::ensureStarted()
{
    if (!m_impl->enabled.load(std::memory_order_acquire))
        return;
    if (qEnvironmentVariableIsSet("NONETGRID_DISABLE_AUDIO"))
        return;
    if (m_impl->running.load(std::memory_order_acquire) || m_impl->initAttempted)
        return;
    m_impl->initAttempted = true;

#ifdef _WIN32
    if (waveOutGetNumDevs() == 0)
        return;

    m_impl->wakeEvent = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    if (!m_impl->wakeEvent)
        return;

    WAVEFORMATEX wf{};
    wf.wFormatTag = WAVE_FORMAT_PCM;
    wf.nChannels = kChannels;
    wf.nSamplesPerSec = kSampleRate;
    wf.wBitsPerSample = 16;
    wf.nBlockAlign = static_cast<WORD>(wf.nChannels * (wf.wBitsPerSample / 8));
    wf.nAvgBytesPerSec = wf.nSamplesPerSec * wf.nBlockAlign;

    const MMRESULT res = waveOutOpen(&m_impl->hWaveOut, WAVE_MAPPER, &wf,
                                     reinterpret_cast<DWORD_PTR>(m_impl->wakeEvent),
                                     0, CALLBACK_EVENT);
    if (res != MMSYSERR_NOERROR) {
        CloseHandle(m_impl->wakeEvent);
        m_impl->wakeEvent = nullptr;
        m_impl->hWaveOut = nullptr;
        return;
    }

    m_impl->stopRequested.store(false, std::memory_order_release);
    m_impl->running.store(true, std::memory_order_release);
    m_impl->audioThread = std::thread([this] { m_impl->audioLoop(); });
#endif
}

void PianoAudioEngine::shutdown()
{
#ifdef _WIN32
    if (!m_impl)
        return;
    m_impl->stopRequested.store(true, std::memory_order_release);
    if (m_impl->wakeEvent)
        SetEvent(m_impl->wakeEvent);
    if (m_impl->audioThread.joinable())
        m_impl->audioThread.join();
#endif
}

void PianoAudioEngine::enqueueNote(int midiNote, float velocity, float durationSec,
                                   float delaySec, float brightness)
{
    if (!m_impl->enabled.load(std::memory_order_acquire))
        return;
    ensureStarted();
    if (!m_impl->running.load(std::memory_order_acquire))
        return;

    PendingNote n;
    n.midiNote = midiNote;
    n.velocity = velocity;
    n.durationSec = durationSec;
    n.delaySamples = static_cast<int>(std::max(0.0f, delaySec) * static_cast<float>(kSampleRate));
    n.brightness = brightness;

    {
        std::lock_guard<std::mutex> lock(m_impl->queueMutex);
        if (m_impl->incomingNotes.size() < 64)
            m_impl->incomingNotes.push_back(n);
    }
}

void PianoAudioEngine::playUiClick()
{
    const int idx = m_impl->melodyIndex;
    const int note = kMelodyNotes[static_cast<std::size_t>(idx)];
    m_impl->melodyIndex = (idx + 1) % static_cast<int>(kMelodyNotes.size());

    // Gentle felt-piano melody note
    enqueueNote(note, 0.56f, 1.55f, 0.0f, 0.92f);

    // Every phrase downbeat (every 6 taps), softly bloom a warm left-hand bass note
    if (idx % 6 == 0) {
        const int bass = kPhraseBassNotes[static_cast<std::size_t>((idx / 6) % 8)];
        enqueueNote(bass, 0.34f, 2.5f, 0.01f, 0.68f);
    }
}

void PianoAudioEngine::playHoverSoft()
{
    if (m_impl->hoverThrottle.elapsed() < 110)
        return;
    m_impl->hoverThrottle.restart();
    const int note = kMelodyNotes[static_cast<std::size_t>(m_impl->melodyIndex)];
    enqueueNote(note + 12, 0.16f, 0.72f, 0.0f, 0.65f);
}

void PianoAudioEngine::playPortalChord()
{
    // Expressive rolled Db-major9 portal chord (step into the Monument)
    enqueueNote(49, 0.44f, 2.8f, 0.000f, 0.72f); // Db3
    enqueueNote(56, 0.38f, 2.6f, 0.045f, 0.80f); // Ab3
    enqueueNote(63, 0.42f, 2.4f, 0.092f, 0.88f); // Eb4
    enqueueNote(65, 0.48f, 2.3f, 0.138f, 0.95f); // F4
    enqueueNote(68, 0.50f, 2.4f, 0.186f, 1.00f); // Ab4
    enqueueNote(73, 0.42f, 2.5f, 0.238f, 1.05f); // Db5
}

void PianoAudioEngine::playTileFill(int row, int col)
{
    // Keep fast drag painting flowing like a lyrical piano arpeggio rather than dense clutter
    if (m_impl->fillThrottle.elapsed() < 46)
        return;
    m_impl->fillThrottle.restart();

    const int idx = m_impl->melodyIndex;
    const int note = kMelodyNotes[static_cast<std::size_t>(idx)];
    m_impl->melodyIndex = (idx + 1) % static_cast<int>(kMelodyNotes.size());

    // Subtle expressive velocity nuance
    const float nuance = ((row >= 0 && col >= 0) ? (((row + col) % 3) * 0.04f) : 0.0f);
    enqueueNote(note, 0.54f + nuance, 1.45f, 0.0f, 0.95f);

    if (idx % 6 == 0) {
        const int bass = kPhraseBassNotes[static_cast<std::size_t>((idx / 6) % 8)];
        enqueueNote(bass, 0.32f, 2.4f, 0.012f, 0.66f);
    }
}

void PianoAudioEngine::playTileCross()
{
    if (m_impl->fillThrottle.elapsed() < 42)
        return;
    m_impl->fillThrottle.restart();

    // Soft, shorter high-register una-corda harmonic touch
    const int note = kCrossSparkNotes[static_cast<std::size_t>(m_impl->crossIndex)];
    m_impl->crossIndex = (m_impl->crossIndex + 1) % static_cast<int>(kCrossSparkNotes.size());
    enqueueNote(note, 0.30f, 0.62f, 0.0f, 0.72f);
}

void PianoAudioEngine::playTileErase()
{
    if (m_impl->fillThrottle.elapsed() < 48)
        return;
    m_impl->fillThrottle.restart();
    enqueueNote(61, 0.28f, 0.55f, 0.0f, 0.60f); // Gentle muted Db4
}

void PianoAudioEngine::playLineComplete()
{
    // Warm consonant fifth + ninth chime celebrating a completed clue line
    enqueueNote(68, 0.42f, 1.9f, 0.00f, 0.92f); // Ab4
    enqueueNote(75, 0.46f, 2.1f, 0.055f, 1.04f); // Eb5
    enqueueNote(77, 0.36f, 2.2f, 0.115f, 1.08f); // F5
}

void PianoAudioEngine::playUndo()
{
    enqueueNote(68, 0.38f, 0.95f, 0.00f, 0.78f); // Ab4
    enqueueNote(65, 0.34f, 1.15f, 0.065f, 0.72f); // F4
}

void PianoAudioEngine::playRedo()
{
    enqueueNote(65, 0.36f, 0.95f, 0.00f, 0.80f); // F4
    enqueueNote(68, 0.42f, 1.15f, 0.065f, 0.90f); // Ab4
}

void PianoAudioEngine::playHintChime()
{
    // Warm golden lantern bell-piano shimmer
    enqueueNote(73, 0.38f, 1.7f, 0.00f, 1.00f); // Db5
    enqueueNote(77, 0.40f, 1.8f, 0.065f, 1.08f); // F5
    enqueueNote(80, 0.44f, 2.1f, 0.135f, 1.15f); // Ab5
    enqueueNote(84, 0.34f, 2.2f, 0.205f, 1.18f); // C6
}

void PianoAudioEngine::playVictoryMelody()
{
    // Slow, meditative ~3.0s rising piano cadence synchronized with staggered 3D cube ascent
    // Bar 1: soft deep pedal foundation + gentle rising arpeggio
    enqueueNote(49, 0.48f, 4.0f, 0.00f, 0.70f); // Db3
    enqueueNote(56, 0.40f, 3.8f, 0.14f, 0.76f); // Ab3
    enqueueNote(65, 0.46f, 3.1f, 0.42f, 0.88f); // F4
    enqueueNote(68, 0.50f, 3.0f, 0.74f, 0.94f); // Ab4
    enqueueNote(72, 0.52f, 2.9f, 1.08f, 1.00f); // C5

    // Bar 2: gentle harmonic swell (Gb maj9 -> Ab13)
    enqueueNote(54, 0.44f, 3.6f, 1.42f, 0.72f); // Gb3
    enqueueNote(73, 0.54f, 3.0f, 1.48f, 1.04f); // Db5
    enqueueNote(75, 0.52f, 2.9f, 1.88f, 1.06f); // Eb5
    enqueueNote(56, 0.42f, 3.4f, 2.24f, 0.76f); // Ab3
    enqueueNote(77, 0.56f, 3.2f, 2.30f, 1.10f); // F5

    // Final luminous tonic resolution (Db maj9 rolled softly as final cubes settle)
    enqueueNote(49, 0.52f, 4.6f, 2.74f, 0.74f); // Db3
    enqueueNote(56, 0.44f, 4.4f, 2.80f, 0.82f); // Ab3
    enqueueNote(63, 0.46f, 4.3f, 2.86f, 0.92f); // Eb4
    enqueueNote(65, 0.48f, 4.3f, 2.92f, 0.98f); // F4
    enqueueNote(68, 0.50f, 4.4f, 2.98f, 1.02f); // Ab4
    enqueueNote(73, 0.54f, 4.6f, 3.05f, 1.12f); // Db5
}

}  // namespace nonetgrid
