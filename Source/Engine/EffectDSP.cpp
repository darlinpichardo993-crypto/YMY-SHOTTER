#include "EffectDSP.h"
#include <complex>

namespace td
{
using juce::MathConstants;

void Biquad::set (int kind, double sr, double hz, double q, double gainDb)
{
    const double w = MathConstants<double>::twoPi * juce::jlimit (10.0, sr * 0.45, hz) / sr;
    const double c = std::cos (w), al = std::sin (w) / (2.0 * q);
    double B0, B1, B2, A0, A1, A2;
    if (kind == 2)
    {
        const double A = std::pow (10.0, gainDb / 40.0), s = 2.0 * std::sqrt (A) * al;
        B0 = A * ((A + 1) - (A - 1) * c + s);  B1 = 2 * A * ((A - 1) - (A + 1) * c);  B2 = A * ((A + 1) - (A - 1) * c - s);
        A0 = (A + 1) + (A - 1) * c + s;        A1 = -2 * ((A - 1) + (A + 1) * c);     A2 = (A + 1) + (A - 1) * c - s;
    }
    else
    {
        const double e = kind == 0 ? 1.0 - c : 1.0 + c;
        B0 = e / 2; B1 = kind == 0 ? e : -e; B2 = e / 2;
        A0 = 1 + al; A1 = -2 * c; A2 = 1 - al;
    }
    b0 = (float) (B0 / A0); b1 = (float) (B1 / A0); b2 = (float) (B2 / A0);
    a1 = (float) (A1 / A0); a2 = (float) (A2 / A0);
}

namespace
{
double beatSamples (const Frame& f) { return f.sr * 60.0 / juce::jlimit (30.0, 300.0, f.bpm); }

void blend (float* io, int c, float wet, float amount) { io[c] += amount * (wet - io[c]); }

//==============================================================================
class ThrowVoice : public Voice
{
public:
    void prepare (double sr, int) override { size = (int) (sr * 2.1); for (auto& b : line) b.assign ((size_t) size, 0.0f); reset(); }
    void reset() override
    {
        for (auto& b : line) std::fill (b.begin(), b.end(), 0.0f);
        lp.reset(); hp.reset(); w = 0; time = 0; quiet = 0; tail = false;
    }
    bool hasTail() const override { return tail; }
    void process (const Frame& f, const EffectRegion& r, float mix, float* io) override
    {
        static const double div[] = { 1.0, 0.5, 0.75, 0.25, 0.375 };   // in quarter notes
        double target = r.p[5] > 0 ? r.p[5] * 0.001 * f.sr : beatSamples (f) * div[juce::jlimit (0, 4, (int) r.p[0])];
        target = juce::jlimit (8.0, (double) size - 4, target);
        time = time <= 0 ? target : time + (target - time) * 0.0008;

        double rp = (double) w - time;
        if (rp < 0) rp += size;
        const int i = (int) rp, j = (i + 1) % size;
        const float fr = (float) (rp - i);
        const float dl = line[0][(size_t) i] + fr * (line[0][(size_t) j] - line[0][(size_t) i]);
        const float dr = line[1][(size_t) i] + fr * (line[1][(size_t) j] - line[1][(size_t) i]);

        lp.set (0, f.sr, r.p[3], 0.707);
        hp.set (1, f.sr, r.p[4], 0.707);
        const float fb = juce::jlimit (0.0f, 0.95f, r.p[1]);
        const bool ping = r.p[2] > 0.5f;
        const float inL = (ping ? 0.5f * (f.dry[0] + f.dry[1]) : f.dry[0]) * f.env;
        const float inR = (ping ? 0.0f : f.dry[1]) * f.env;
        const float fbL = hp.tick (0, lp.tick (0, ping ? dr : dl));
        const float fbR = hp.tick (1, lp.tick (1, ping ? dl : dr));
        line[0][(size_t) w] = inL + fb * fbL;
        line[1][(size_t) w] = inR + fb * fbR;
        w = (w + 1) % size;

        io[0] += mix * dl;                         // dry stays untouched, echoes are added
        io[1] += mix * dr;

        const bool silent = f.env <= 0 && std::abs (dl) + std::abs (dr) < 1.0e-4f;
        quiet = silent ? quiet + 1 : 0;
        tail = quiet < (int) time * 2 + 16;
    }
private:
    std::vector<float> line[2];
    Biquad lp, hp;
    int size = 0, w = 0, quiet = 0;
    double time = 0;
    bool tail = false;
};

//==============================================================================
class ReverseVoice : public Voice   // swell placed BEFORE the word; reads the captured word backwards
{
public:
    void prepare (double, int) override {}
    void reset() override {}
    void process (const Frame& f, const EffectRegion& r, float mix, float* io) override
    {
        const int64_t len = juce::jmin ((int64_t) (beatSamples (f) * r.p[0]), f.start);
        const int64_t into = f.tl - (f.start - len);
        if (len <= 0 || into < 0 || into >= len) return;
        const double src = (double) (f.start + len - 1 - into);
        const float x = (float) into / (float) len;
        const float in = r.p[2] > 0 ? juce::jmin (1.0f, x / r.p[2]) : 1.0f;
        const float outLen = juce::jmax (r.p[3], (float) (0.004 * f.sr / (double) len));
        const float g = juce::Decibels::decibelsToGain (r.p[1]) * in * in * juce::jmin (1.0f, (1.0f - x) / outLen) * mix;
        for (int c = 0; c < 2; ++c) io[c] += g * f.capture->read (c, src);
    }
};

//==============================================================================
class StutterVoice : public Voice
{
public:
    void prepare (double, int) override {}
    void reset() override {}
    void process (const Frame& f, const EffectRegion& r, float mix, float* io) override
    {
        if (f.env <= 0) return;
        const double beat = beatSamples (f);
        const double into = (double) (f.tl - f.start);
        const int d = juce::jlimit (0, 4, (int) r.p[0]);
        static const double divs[] = { 1.0, 0.5, 0.25, 0.125 };
        double slice = beat * divs[juce::jmin (d, 3)];
        double sliceStart = 0;
        if (d == 4)     // build: each quarter of the region repeats twice as fast
        {
            const double quarter = juce::jmax (1.0, (double) (f.end - f.start) / 4.0);
            const int q = juce::jlimit (0, 3, (int) (into / quarter));
            slice = beat * divs[q];
            sliceStart = q * quarter;
        }
        slice = juce::jmax (64.0, slice);
        const double local = into - sliceStart;
        const auto index = (int64_t) (local / slice);
        const double phase = local - (double) index * slice;

        static const uint8_t patterns[4] = { 0xff, 0x55, 0xdb, 0xb7 };
        const bool on = (patterns[juce::jlimit (0, 3, (int) r.p[2])] >> (index % 8)) & 1;
        const double gateLen = slice * juce::jlimit (0.05f, 1.0f, r.p[1]);
        const double fade = juce::jmin (0.003 * f.sr, gateLen * 0.25);
        const float g = on && phase < gateLen
                          ? (float) juce::jmin (1.0, phase / fade, (gateLen - phase) / fade) : 0.0f;

        const double ratio = std::pow (2.0, r.p[3] / 12.0);
        double readPos = std::fmod (phase * ratio, slice);
        // loop mode repeats the first slice; retrigger grabs a new slice every two repeats
        const double base = r.p[4] > 0.5f ? sliceStart + (double) (index / 2 * 2) * slice : 0.0;
        const double origin = (double) (f.n - (f.tl - f.start)) + base;
        double src = origin + readPos;
        if (src > (double) f.n) src = (double) f.n;           // never read the future
        for (int c = 0; c < 2; ++c) blend (io, c, g * f.history->read (c, src), mix * f.env);
    }
};

//==============================================================================
class TapeVoice : public Voice
{
public:
    void prepare (double, int) override {}
    void reset() override {}
    void process (const Frame& f, const EffectRegion& r, float mix, float* io) override
    {
        if (f.env <= 0) return;
        const double t = (double) (f.tl - f.start);
        const double ramp = juce::jmax (64.0, juce::jmin ((double) r.p[1] * f.sr, (double) (f.end - f.start)));
        const int mode = (int) r.p[0];
        double read, gain = 1.0;
        if (mode == 0)          // stop: speed 1 -> 0 at the END of the region
        {
            const double u = t - ((double) (f.end - f.start) - ramp);
            if (u <= 0) return;
            const double x = juce::jmin (1.0, u / ramp);
            read = t - u + ramp * (x - 0.5 * x * x);
            gain = juce::jmin (1.0, (1.0 - x) * 8.0);
        }
        else if (mode == 1)     // start: speed 0 -> 1
        {
            const double x = juce::jmin (1.0, t / ramp);
            read = t < ramp ? 0.5 * ramp * x * x : t - 0.5 * ramp;
            gain = juce::jmin (1.0, x * 8.0);
        }
        else                    // halftime
            read = 0.5 * t;

        const double src = (double) f.n - (t - read);
        for (int c = 0; c < 2; ++c) blend (io, c, (float) gain * f.history->read (c, src), mix * f.env);
    }
};

//==============================================================================
/** STFT pitch shifter with cepstral spectral envelope, so formants move independently.
    Frame size N equals the plugin latency, so output stays aligned with the dry signal. */
class DemonVoice : public Voice
{
public:
    void prepare (double, int fftOrder) override
    {
        order = fftOrder; N = 1 << order; hop = N / 4;
        fft = std::make_unique<juce::dsp::FFT> (order);
        for (auto* v : { &spec, &work }) v->assign ((size_t) N, {});
        for (auto* v : { &tmp, &tmp2 }) v->assign ((size_t) N, {});
        window.resize ((size_t) N);
        for (int i = 0; i < N; ++i) window[(size_t) i] = 0.5f - 0.5f * std::cos (MathConstants<float>::twoPi * (float) i / (float) N);
        for (auto& o : ola) o.assign ((size_t) N, 0.0f);
        for (auto* v : { &lastPhase, &sumPhase }) for (auto& a : *v) a.assign ((size_t) N / 2 + 1, 0.0f);
        for (auto* v : { &env, &mag, &freq, &outMag, &outFreq }) v->assign ((size_t) N / 2 + 1, 0.0f);
        reset();
    }
    void reset() override
    {
        for (auto& o : ola) std::fill (o.begin(), o.end(), 0.0f);
        for (auto* v : { &lastPhase, &sumPhase }) for (auto& a : *v) std::fill (a.begin(), a.end(), 0.0f);
        sat.reset(); shelf.reset(); subLp.reset();
        count = 0; subSign = 1; lastMono = 0;
    }
    void process (const Frame& f, const EffectRegion& r, float mix, float* io) override
    {
        if (f.env <= 0) { if (count != 0) reset(); return; }
        if (count % hop == 0)
        {
            // the first call also synthesises the three frames that overlap this sample
            for (int back = count == 0 ? 3 : 0; back >= 0; --back)
                for (int c = 0; c < 2; ++c) frame (f, r, c, f.n - back * hop, back * hop);
        }
        const int idx = count % N;
        float wet[2];
        for (int c = 0; c < 2; ++c) { wet[c] = ola[c][(size_t) idx]; ola[c][(size_t) idx] = 0; }
        ++count;

        subLp.set (0, f.sr, 160.0, 0.707);
        shelf.set (2, f.sr, 220.0, 0.707, r.p[3]);
        const float mono = subLp.tick (0, 0.5f * (f.dry[0] + f.dry[1]));
        if (lastMono < 0 && mono >= 0) subSign = -subSign;      // octave divider
        lastMono = mono;
        const float sub = r.p[4] * subSign * std::abs (mono);
        const float drive = 1.0f + 5.0f * r.p[2];
        for (int c = 0; c < 2; ++c)
        {
            float y = shelf.tick (c, wet[c] + sub);
            y = sat.tick (c, y * drive) / std::sqrt (drive);
            blend (io, c, y, mix * f.env);
        }
    }
private:
    using Cx = juce::dsp::Complex<float>;
    void frame (const Frame& f, const EffectRegion& r, int c, int64_t at, int skip)
    {
        const int half = N / 2;
        for (int i = 0; i < N; ++i) tmp[(size_t) i] = { window[(size_t) i] * f.history->at (c, at + i), 0.0f };
        fft->perform (tmp.data(), spec.data(), false);

        // spectral envelope = low-quefrency part of the log magnitude
        for (int i = 0; i < N; ++i) tmp[(size_t) i] = { std::log (std::abs (spec[(size_t) i]) + 1.0e-6f), 0.0f };
        fft->perform (tmp.data(), work.data(), true);
        const int lifter = juce::jmax (8, N / 24);
        for (int i = lifter; i <= N - lifter; ++i) work[(size_t) i] = {};
        fft->perform (work.data(), tmp2.data(), false);
        for (int k = 0; k <= half; ++k) env[(size_t) k] = std::exp (tmp2[(size_t) k].real());

        const float expected = MathConstants<float>::twoPi * (float) hop / (float) N;
        for (int k = 0; k <= half; ++k)
        {
            const float ph = std::arg (spec[(size_t) k]);
            float d = ph - lastPhase[c][(size_t) k] - (float) k * expected;
            lastPhase[c][(size_t) k] = ph;
            d -= MathConstants<float>::twoPi * std::round (d / MathConstants<float>::twoPi);
            mag[(size_t) k] = std::abs (spec[(size_t) k]) / env[(size_t) k];     // excitation only
            freq[(size_t) k] = (float) k + d / expected;
        }
        std::fill (outMag.begin(), outMag.end(), 0.0f);
        const float ratio = std::pow (2.0f, r.p[0] / 12.0f);
        const float formant = std::pow (2.0f, r.p[1] / 12.0f);
        for (int k = 0; k <= half; ++k)
        {
            const int j = juce::roundToInt ((float) k * ratio);
            if (j > half) break;
            if (mag[(size_t) k] > outMag[(size_t) j]) outFreq[(size_t) j] = freq[(size_t) k] * ratio;
            outMag[(size_t) j] += mag[(size_t) k];
        }
        for (int k = 0; k <= half; ++k)
        {
            const float pos = juce::jmin ((float) half, (float) k / formant);
            const int i = juce::jmin (half - 1, (int) pos);
            const float e = env[(size_t) i] + (pos - (float) i) * (env[(size_t) i + 1] - env[(size_t) i]);
            sumPhase[c][(size_t) k] = std::fmod (sumPhase[c][(size_t) k] + outFreq[(size_t) k] * expected, MathConstants<float>::twoPi);
            work[(size_t) k] = std::polar (outMag[(size_t) k] * e, sumPhase[c][(size_t) k]);
        }
        for (int k = 1; k < half; ++k) work[(size_t) (N - k)] = std::conj (work[(size_t) k]);
        fft->perform (work.data(), tmp2.data(), true);
        for (int i = skip; i < N; ++i)
            ola[c][(size_t) ((count + i - skip) % N)] += tmp2[(size_t) i].real() * window[(size_t) i] / 1.5f;
    }

    int order = 10, N = 1024, hop = 256, count = 0;
    std::unique_ptr<juce::dsp::FFT> fft;
    std::vector<Cx> spec, work, tmp, tmp2;
    std::vector<float> window, ola[2], lastPhase[2], sumPhase[2], env, mag, freq, outMag, outFreq;
    Saturator sat;
    Biquad shelf, subLp;
    float subSign = 1, lastMono = 0;
};

//==============================================================================
class DoublerVoice : public Voice
{
public:
    void prepare (double, int) override {}
    void reset() override { phase = 0; }
    void process (const Frame& f, const EffectRegion& r, float mix, float* io) override
    {
        if (f.env <= 0) return;
        phase += 1.0 / f.sr;
        const double window = 0.04 * f.sr;
        float voice[2];
        for (int c = 0; c < 2; ++c)
        {
            // two crossfaded taps sweeping through the window give a constant detune
            const double ratio = std::pow (2.0, (c == 0 ? r.p[2] : -r.p[2]) / 1200.0);
            const double drift = r.p[4] * 0.0015 * std::sin (6.2831853 * (c == 0 ? 0.53 : 0.71) * phase)
                               + r.p[5] * 0.003 * std::sin (6.2831853 * (c == 0 ? 0.13 : 0.17) * phase + c);
            const double base = juce::jmax (2.0, (r.p[(size_t) c] * 0.001 + drift) * f.sr);
            const double sweep = (1.0 - ratio) * f.sr * phase / window;
            float y = 0;
            for (int t = 0; t < 2; ++t)
            {
                double s = sweep + 0.5 * t;
                s -= std::floor (s);
                const float g = 0.5f - 0.5f * std::cos (6.2831853f * (float) s);
                y += g * f.history->read (c, (double) f.n - base - s * window);
            }
            voice[c] = y;
        }
        const float width = juce::jlimit (0.0f, 1.0f, r.p[3]);
        const float mid = 0.5f * (voice[0] + voice[1]);
        for (int c = 0; c < 2; ++c)
            io[c] += mix * f.env * 0.7f * (mid + width * (voice[c] - mid));   // dry stays intact
    }
private:
    double phase = 0;
};

//==============================================================================
class PhoneVoice : public Voice
{
public:
    void prepare (double, int) override { reset(); }
    void reset() override { hp.reset(); hp2.reset(); lp.reset(); lp2.reset(); sat.reset(); }
    void process (const Frame& f, const EffectRegion& r, float mix, float* io) override
    {
        if (f.env <= 0) return;
        hp.set (1, f.sr, r.p[0], r.p[3]);  hp2.set (1, f.sr, r.p[0], 0.707);
        lp.set (0, f.sr, r.p[1], r.p[3]);  lp2.set (0, f.sr, r.p[1], 0.707);
        const float drive = 1.0f + 8.0f * r.p[2];
        for (int c = 0; c < 2; ++c)
        {
            float y = hp2.tick (c, hp.tick (c, io[c]));
            y = sat.tick (c, y * drive) / std::sqrt (drive);
            y = lp2.tick (c, lp.tick (c, y));
            blend (io, c, y, mix * f.env);
        }
    }
private:
    Biquad hp, hp2, lp, lp2;
    Saturator sat;
};
}

std::unique_ptr<Voice> createVoice (EffectType t)
{
    switch (t)
    {
        case EffectType::Throw:   return std::make_unique<ThrowVoice>();
        case EffectType::Reverse: return std::make_unique<ReverseVoice>();
        case EffectType::Stutter: return std::make_unique<StutterVoice>();
        case EffectType::Tape:    return std::make_unique<TapeVoice>();
        case EffectType::Demon:   return std::make_unique<DemonVoice>();
        case EffectType::Doubler: return std::make_unique<DoublerVoice>();
        case EffectType::Phone:   return std::make_unique<PhoneVoice>();
    }
    return {};
}
}
