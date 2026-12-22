#include "PluginProcessor.h"
#include "Engine/StateManager.h"
#include <cstdio>

using namespace td;
static int failures = 0;
#define CHECK(c, msg) do { if (! (c)) { ++failures; std::printf ("FAIL %s (%.0f Hz)\n", msg, sr); } } while (0)

static float source (double sr, int i)     // chirp, so any time shift is detectable
{
    const double t = i / sr;
    return (float) (0.4 * std::sin (6.283185307 * (200.0 * t + 40.0 * t * t)));
}

/** Runs `seconds` of audio; returns the latency-compensated left channel. */
static std::vector<float> render (AudioEngine& e, double sr, double seconds, int block = 480)
{
    const int total = (int) (sr * seconds), lat = e.latency();
    std::vector<float> out, l ((size_t) block), r ((size_t) block);
    for (int pos = 0; pos < total + lat; pos += block)
    {
        for (int i = 0; i < block; ++i) l[(size_t) i] = r[(size_t) i] = source (sr, pos + i);
        e.process (l.data(), r.data(), block, { true, true, pos, 120.0, 4 }, {});
        out.insert (out.end(), l.begin(), l.end());
    }
    return { out.begin() + lat, out.begin() + lat + total };
}

int main()
{
    juce::ScopedJuceInitialiser_GUI init;
    for (double sr : { 44100.0, 48000.0, 88200.0, 96000.0 })
        for (int t = 0; t < numEffects; ++t)
        {
            auto e = std::make_unique<AudioEngine>();
            e->prepare (sr);
            const auto id = e->regionManager().create ((EffectType) t, 1.0, 2.0);
            CHECK (id != 0, "create");
            if (t == 1) render (*e, sr, 3.0);               // reverse needs a captured pass
            const auto out = render (*e, sr, 3.0);
            const int a = (int) std::llround (sr), b = 2 * a;
            const int lead = t == 1 ? (int) (sr * 0.5) : 0;

            float before = 0, after = 0, changed = 0, peak = 0;
            bool finite = true;
            for (int i = 0; i < (int) out.size(); ++i)
            {
                finite = finite && std::isfinite (out[(size_t) i]);
                peak = std::max (peak, std::abs (out[(size_t) i]));
                const float d = std::abs (out[(size_t) i] - source (sr, i));
                if (i < a - lead) before = std::max (before, d);
                else if (t == 1 ? i < a : i < b) changed = std::max (changed, d);
                else after = std::max (after, d);
            }
            CHECK (finite && peak < 4.0f, effectName (t));
            CHECK (before == 0.0f, "dry before region is bit exact");
            CHECK (changed > 0.05f, effectName (t));
            if (t == 0 || t == 7 || t == 8) CHECK (after > 0.001f, "effect tail continues");
            else                           CHECK (after == 0.0f, "dry after region is bit exact");

            if (t == 1)     // first swell sample region really is the word played backwards
            {
                const int i = a - (int) (sr * 0.02);
                const float swell = out[(size_t) i] - source (sr, i);
                const float gain = swell / source (sr, a + (a - 1 - i));
                CHECK (gain > 0.3f && gain <= 1.01f, "reverse reads backwards");
            }
        }

    const double sr = 48000.0;
    RegionExchange ex;
    RegionManager m (ex);
    const auto id = m.create (EffectType::Demon, 0.5, 1.5);
    m.duplicate (id);
    CHECK (m.regions().size() == 2, "duplicate");
    CHECK (m.undo() && m.regions().size() == 1, "undo");
    CHECK (m.redo() && m.regions().size() == 2, "redo");
    const auto back = StateManager::fromTree (StateManager::toTree (m.regions()));
    CHECK (back.size() == 2 && back[0].start == 0.5 && back[0].p[0] == -12.0f, "state round trip");

    {   // Demon really lowers the pitch: 440 Hz at -12 semitones -> about 220 Hz
        auto e = std::make_unique<AudioEngine>();
        e->prepare (sr);
        auto& rm = e->regionManager();
        auto* r = rm.find (rm.create (EffectType::Demon, 0.0, 2.0));
        r->p = { -12, 0, 0, 0, 0, 0 };
        rm.commit();
        float l[480], rr[480], prev = 0, sum = 0;
        int crossings = 0, count = 0;
        for (int pos = 0; pos < 72000; pos += 480)
        {
            for (int i = 0; i < 480; ++i) l[i] = rr[i] = (float) (0.4 * std::sin (6.283185307 * 440.0 * (pos + i) / sr));
            e->process (l, rr, 480, { true, true, pos, 120.0, 4 }, {});
            for (int i = 0; i < 480; ++i)
                if (pos + i > 12000) { crossings += prev < 0 && l[i] >= 0; prev = l[i]; sum += l[i] * l[i]; ++count; }
        }
        const double hz = crossings * sr / count, rms = std::sqrt (sum / (float) count);
        std::printf ("demon: %.1f Hz, rms %.3f\n", hz, rms);
        CHECK (hz > 205 && hz < 235, "demon pitch");
        CHECK (rms > 0.1 && rms < 0.6, "demon level");
    }

    ToneDrawProcessor p1, p2;
    p1.engine.regionManager().create (EffectType::Phone, 1.0, 2.0);
    juce::MemoryBlock data;
    p1.getStateInformation (data);
    p2.setStateInformation (data.getData(), (int) data.getSize());
    CHECK (p2.engine.regionManager().regions().size() == 1, "session restore");

    std::printf (failures ? "%d failures\n" : "ALL TESTS PASSED\n", failures);
    return failures != 0;
}
