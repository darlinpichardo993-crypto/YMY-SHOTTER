#pragma once
#include "EffectManager.h"
#include "RegionManager.h"

namespace td
{
struct Transport
{
    bool valid = false, playing = false;
    int64_t samplePos = 0;
    double bpm = 120;
    int beatsPerBar = 4;
};

/** Host-independent engine. Output is delayed by latency() samples; the host compensates.
    Live stream -> History (+ CaptureBuffer at its timeline position) -> regions -> voices. */
class AudioEngine
{
public:
    void prepare (double sampleRate);
    int latency() const { return delay; }
    void process (float* left, float* right, int numSamples, const Transport&, const EffectControls&);

    RegionManager& regionManager()              { return regions; }
    const WaveformData& waveform() const        { return wave; }
    const PlaybackPosition& position() const    { return playback; }
    uint32_t activeEffects() const              { return active.load(); }

    // audition of the captured audio while the host is stopped
    void setPreview (bool shouldPlay, double fromSeconds = 0);
    bool isPreviewing() const                   { return preview.load(); }
    void clearCapture()                         { clearCaptureRequested.store (true, std::memory_order_release); }

private:
    RegionExchange exchange;
    RegionManager regions { exchange };
    EffectManager effects;
    CaptureBuffer capture;
    History history;
    WaveformData wave;
    PlaybackPosition playback;
    std::vector<int64_t> timeline;          // timeline position of every history sample
    double sr = 48000;
    int delay = 1024, order = 10;
    int64_t n = 0;
    std::atomic<bool> preview { false };
    std::atomic<double> previewStart { -1.0 };
    int64_t previewPos = 0;
    std::atomic<uint32_t> active { 0 };
    std::atomic<bool> clearCaptureRequested { false };
};
}
