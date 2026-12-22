#include "AudioEngine.h"

namespace td
{
void AudioEngine::prepare (double sampleRate)
{
    sr = sampleRate;
    order = sr > 50000.0 ? 11 : 10;
    delay = 1 << order;
    const bool sameRate = capture.rate == sr && wave.length.load() > 0;
    if (! sameRate) { capture.prepare (sr); wave.clear(); }
    history.prepare ((int) (sr * 40.0));       // longest region a source effect can loop
    timeline.assign ((size_t) juce::nextPowerOfTwo (delay * 2), -1);
    effects.prepare (sr, order);
    n = 0;
}

void AudioEngine::setPreview (bool shouldPlay, double from)
{
    if (shouldPlay) previewStart = from;
    preview = shouldPlay;
}

void AudioEngine::process (float* left, float* right, int num, const Transport& t, const EffectControls& controls)
{
    if (clearCaptureRequested.exchange (false, std::memory_order_acq_rel))
    {
        capture.clear();
        wave.clear();
    }
    const auto& set = exchange.acquire();

    const double from = previewStart.exchange (-1.0);
    if (from >= 0) previewPos = (int64_t) (from * sr);
    const bool hostRunning = t.valid && t.playing;
    if (hostRunning) preview = false;
    const bool previewing = preview.load();
    const int mask = (int) timeline.size() - 1;

    Frame f;
    f.sr = sr;
    f.bpm = t.bpm;
    f.history = &history;
    f.capture = &capture;
    uint32_t mask_active = 0;

    for (int i = 0; i < num; ++i, ++n)
    {
        float l = left[i], r = right[i];
        int64_t pos = -1;                               // -1: live input, no timeline
        if (hostRunning)
        {
            pos = t.samplePos + i;
            capture.write (pos, l, r, wave);
        }
        else if (previewing)
        {
            pos = previewPos++;
            l = capture.read (0, (double) pos);
            r = capture.read (1, (double) pos);
        }
        history.write (n, l, r);
        timeline[(size_t) (n & mask)] = pos;

        f.n = n - delay;
        f.tl = f.n >= 0 ? timeline[(size_t) (f.n & mask)] : -1;
        f.dry[0] = history.at (0, f.n);
        f.dry[1] = history.at (1, f.n);
        float io[2] { f.dry[0], f.dry[1] };
        mask_active |= effects.process (f, set, controls, io);
        left[i] = io[0];
        right[i] = io[1];
    }

    const double now = (double) (previewing ? previewPos : t.samplePos) / sr;
    if (t.valid || previewing) playback.seconds = now;
    playback.playing = hostRunning || previewing;
    playback.bpm = t.bpm;
    playback.beatsPerBar = t.beatsPerBar;
    active = mask_active;
    if (previewing && (double) previewPos / sr > wave.length.load() + 1.0) preview = false;
}
}
