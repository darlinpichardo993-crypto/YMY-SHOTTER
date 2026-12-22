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
// Four-comb stereo room reverb. All delay memory is allocated in prepare(), never
// in process(). The feedback network continues after the drawn region for a natural tail.
class ReverbVoice : public Voice
{
public:
    explicit ReverbVoice (bool rising = false) : isRiser (rising) {}
    void prepare (double sampleRate, int) override
    {
        sr = sampleRate;
        const double ms[] = { 29.7, 37.1, 41.1, 53.3 };
        for (int c = 0; c < 2; ++c)
            for (int k = 0; k < 4; ++k)
                comb[c][k].assign ((size_t) juce::jmax (8, (int) (sr * ms[k] * (c == 0 ? 0.001 : 0.00107))), 0.0f);
        pre[0].assign ((size_t) juce::jmax (8, (int) (sr * 0.25)), 0.0f);
        pre[1].assign (pre[0].size(), 0.0f);
        reset();
    }
    void reset() override
    {
        for (auto& channel : comb) for (auto& line : channel) std::fill (line.begin(), line.end(), 0.0f);
        for (auto& line : pre) std::fill (line.begin(), line.end(), 0.0f);
        for (auto& channel : write) channel.fill (0);
        preWrite = 0; damp[0] = damp[1] = 0.0f; quiet = 0; tail = false;
    }
    bool hasTail() const override { return tail; }
    void process (const Frame& f, const EffectRegion& r, float mix, float* io) override
    {
        const float room = juce::jlimit (0.1f, 0.96f, 0.25f + r.p[0] * 0.68f);
        const float damping = juce::jlimit (0.0f, 0.98f, r.p[1]);
        const float width = juce::jlimit (0.0f, 1.0f, r.p[2]);
        const int pd = juce::jlimit (0, (int) pre[0].size() - 2, (int) (r.p[3] * 0.001f * sr));
        const float wet = juce::jlimit (0.0f, 1.0f, isRiser ? 1.0f : r.p[4]);
        const float feedback = juce::jlimit (0.1f, 0.98f, r.p[5]);
        const float rise = isRiser ? std::pow (juce::jlimit (0.0f, 1.0f, (float) (f.tl - f.start) / (float) juce::jmax<int64_t> (1, f.end - f.start)), juce::jlimit (0.25f, 4.0f, r.p[4])) : 1.0f;
        float out[2] {};
        for (int c = 0; c < 2; ++c)
        {
            pre[c][(size_t) preWrite] = f.dry[c] * f.env;
            int rp = preWrite - pd; if (rp < 0) rp += (int) pre[c].size();
            const float input = pre[c][(size_t) rp];
            float sum = 0.0f;
            for (int k = 0; k < 4; ++k)
            {
                auto& line = comb[c][k];
                int& wp = write[c][(size_t) k];
                const float delayed = line[(size_t) wp];
                damp[c] += (1.0f - damping) * (delayed - damp[c]);
                line[(size_t) wp] = input * (0.12f + 0.13f * (1.0f - room)) + damp[c] * feedback;
                if (++wp >= (int) line.size()) wp = 0;
                sum += delayed;
            }
            out[c] = sum * 0.25f;
        }
        if (++preWrite >= (int) pre[0].size()) preWrite = 0;
        const float mid = 0.5f * (out[0] + out[1]);
        for (int c = 0; c < 2; ++c)
        {
            const float side = out[c] - mid;
            io[c] += mix * wet * rise * (mid + side * width);
        }
        const float energy = std::abs (out[0]) + std::abs (out[1]);
        quiet = (f.env <= 0.0f && energy < 1.0e-5f) ? quiet + 1 : 0;
        tail = quiet < (int) (sr * 2.0);
    }
private:
    bool isRiser = false, tail = false;
    double sr = 48000.0;
    std::array<std::array<std::vector<float>, 4>, 2> comb;
    std::array<std::vector<float>, 2> pre;
    std::array<std::array<int, 4>, 2> write {};
    int preWrite = 0, quiet = 0;
    float damp[2] {};
};

//==============================================================================
// Synthesized transition riser: deterministic noise plus a swept oscillator.
// Its envelope is tied to the drawn region, so it cannot leak into unrelated audio.
class RiserVoice : public Voice
{
public:
    void prepare (double sampleRate, int) override { sr = sampleRate; reset(); }
    void reset() override { phase = 0.0; rng = 0x7f4a7c15u; }
    void process (const Frame& f, const EffectRegion& r, float mix, float* io) override
    {
        if (f.env <= 0.0f) return;
        const double length = (double) juce::jmax<int64_t> (1, f.end - f.start);
        const float x = juce::jlimit (0.0f, 1.0f, (float) (f.tl - f.start) / (float) length);
        const float curve = juce::jlimit (0.25f, 4.0f, r.p[5]);
        const float env = std::pow (x, curve) * f.env;
        const double f0 = juce::jlimit (20.0, sr * 0.35, (double) r.p[1]);
        const double f1 = juce::jlimit (20.0, sr * 0.35, (double) r.p[2]);
        const double hz = f0 * std::pow (f1 / f0, x);
        phase += 6.283185307179586 * hz / sr;
        if (phase >= 6.283185307179586) phase -= 6.283185307179586;
        rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5;
        const float noise = ((float) (rng & 0xffffu) / 32767.5f) - 1.0f;
        const float tone = (float) std::sin (phase);
        const float mode = r.p[0];
        const float n = mode < 0.5f ? 1.0f : mode < 1.5f ? 0.0f : juce::jlimit (0.0f, 1.0f, r.p[3]);
        const float signal = noise * n + tone * (1.0f - n);
        const float level = juce::jlimit (0.0f, 1.0f, r.p[4]) * env * mix * 0.22f;
        io[0] += signal * level;
        io[1] += signal * level;
    }
private:
    double sr = 48000.0, phase = 0.0;
    uint32_t rng = 0x7f4a7c15u;
};

//==============================================================================
// Glitch combines rhythmic probability gating and sample-rate/bit-depth reduction.
class GlitchVoice : public Voice
{
public:
    void prepare (double, int) override { reset(); }
    void reset() override { held[0] = held[1] = 0.0f; lastIndex = -1; }
    void process (const Frame& f, const EffectRegion& r, float mix, float* io) override
    {
        if (f.env <= 0.0f) return;
        const double beat = beatSamples (f);
        static const double div[] = { 1.0, 0.5, 0.25, 0.125 };
        const int d = juce::jlimit (0, 3, (int) r.p[0]);
        const double slice = juce::jmax (32.0, beat * div[d]);
        const int64_t step = (int64_t) ((double) (f.tl - f.start) / slice);
        const uint32_t hash = (uint32_t) step * 0x9e3779b9u + r.id * 0x85ebca6bu;
        const float chance = (float) ((hash >> 8) & 0xffffu) / 65535.0f;
        const bool gate = chance <= juce::jlimit (0.0f, 1.0f, r.p[2]);
        const double phase = std::fmod ((double) (f.tl - f.start), slice) / slice;
        static const uint8_t masks[] = { 0xff, 0x55, 0xdb, 0xb7 };
        const int patternIndex = juce::jlimit (0, 3, (int) r.p[5]);
        const bool pattern = ((masks[patternIndex] >> (step & 7)) & 1u) != 0;
        const float gateEnv = (phase < r.p[1] && gate && pattern) ? 1.0f : 0.0f;
        const int hold = juce::jlimit (1, 32, (int) r.p[4]);
        const int64_t index = f.n / hold;
        if (index != lastIndex)
        {
            const int bits = juce::jlimit (4, 16, (int) r.p[3]);
            const float levels = (float) (1 << (bits - 1));
            for (int c = 0; c < 2; ++c)
                held[c] = std::round (f.dry[c] * levels) / levels;
            lastIndex = index;
        }
        for (int c = 0; c < 2; ++c)
        {
            const float wet = gateEnv > 0.0f ? held[c] : 0.0f;
            blend (io, c, wet, mix * f.env);
        }
    }
private:
    float held[2] {};
    int64_t lastIndex = -1;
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
        case EffectType::Reverb:  return std::make_unique<ReverbVoice>();
        case EffectType::ReverbRiser: return std::make_unique<ReverbVoice> (true);
        case EffectType::Riser:   return std::make_unique<RiserVoice>();
        case EffectType::Glitch:  return std::make_unique<GlitchVoice>();
    }
    return {};
}
}
