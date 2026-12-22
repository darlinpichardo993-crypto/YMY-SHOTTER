#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <atomic>
#include <memory>

namespace td
{
constexpr double captureSeconds = 180.0;

/** Min/max style peak bins of the captured audio. Written by audio thread, read by the GUI. */
class WaveformData
{
public:
    static constexpr double binSeconds = 0.01;
    static constexpr int numBins = (int) (captureSeconds / binSeconds) + 1;
    WaveformData() : bins (new std::atomic<float>[numBins]) { clear(); }
    void clear()                     { for (int i = 0; i < numBins; ++i) bins[i] = 0.0f; length = 0.0; ++version; }
    float peak (int i) const         { return i >= 0 && i < numBins ? bins[i].load (std::memory_order_relaxed) : 0.0f; }
    void set (int i, float v)        { if (i >= 0 && i < numBins) bins[i].store (v, std::memory_order_relaxed); }
    std::atomic<double> length { 0.0 };
    std::atomic<int> version { 0 };
private:
    std::unique_ptr<std::atomic<float>[]> bins;
};

struct PlaybackPosition
{
    std::atomic<double> seconds { 0.0 }, bpm { 120.0 };
    std::atomic<int> beatsPerBar { 4 };
    std::atomic<bool> playing { false };
};

/** Audio stored at its host-timeline position (up to captureSeconds). */
class CaptureBuffer
{
public:
    void prepare (double sr)
    {
        rate = sr;
        data.setSize (2, (int) (sr * captureSeconds));
        data.clear();
        binPeak = 0; currentBin = -1;
    }
    void write (int64_t pos, float l, float r, WaveformData& w)
    {
        if (pos < 0 || pos >= data.getNumSamples()) return;
        data.setSample (0, (int) pos, l);
        data.setSample (1, (int) pos, r);
        const int bin = (int) ((double) pos / (rate * WaveformData::binSeconds));
        if (bin != currentBin) { currentBin = bin; binPeak = 0; }
        binPeak = juce::jmax (binPeak, std::abs (l), std::abs (r));
        w.set (bin, binPeak);
        const double t = (double) pos / rate;
        if (t > w.length.load (std::memory_order_relaxed)) w.length.store (t);
    }
    float read (int ch, double pos) const
    {
        const int i = (int) pos;
        if (pos < 0 || i + 1 >= data.getNumSamples()) return 0.0f;
        const float f = (float) (pos - i);
        const float* d = data.getReadPointer (ch);
        return d[i] + f * (d[i + 1] - d[i]);
    }
    void clear() { data.clear(); binPeak = 0.0f; currentBin = -1; }
    double rate = 48000.0;
private:
    juce::AudioBuffer<float> data;
    int currentBin = -1;
    float binPeak = 0;
};

/** Power-of-two ring of the live stream; reads are by absolute stream sample index. */
class History
{
public:
    void prepare (int minSize)
    {
        const int n = juce::nextPowerOfTwo (minSize);
        data.setSize (2, n);
        data.clear();
        mask = n - 1;
    }
    void write (int64_t n, float l, float r)
    {
        data.setSample (0, (int) (n & mask), l);
        data.setSample (1, (int) (n & mask), r);
    }
    float at (int ch, int64_t n) const { return n < 0 ? 0.0f : data.getSample (ch, (int) (n & mask)); }
    float read (int ch, double n) const
    {
        const auto i = (int64_t) std::floor (n);
        const float f = (float) (n - (double) i);
        return at (ch, i) + f * (at (ch, i + 1) - at (ch, i));
    }
private:
    juce::AudioBuffer<float> data;
    int mask = 0;
};
}
