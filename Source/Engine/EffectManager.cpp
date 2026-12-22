#include "EffectManager.h"

namespace td
{
void EffectManager::prepare (double sr, int fftOrder)
{
    for (int t = 0; t < numEffects; ++t)
        for (auto& v : voices[(size_t) t])
        {
            v = createVoice ((EffectType) t);
            v->prepare (sr, fftOrder);
            v->regionId = 0;
        }
}

void EffectManager::reset()
{
    for (auto& type : voices)
        for (auto& v : type) { v->reset(); v->regionId = 0; }
}

uint32_t EffectManager::process (Frame& f, const RegionSet& set, const EffectControls& c, float* io)
{
    // fixed order: source effects, then colour, then space
    static constexpr EffectType order[] = { EffectType::Stutter, EffectType::Tape, EffectType::Reverse,
                                            EffectType::Demon, EffectType::Phone, EffectType::Doubler, EffectType::Reverb, EffectType::ReverbRiser, EffectType::Riser, EffectType::Glitch, EffectType::Throw };
    uint32_t active = 0;
    for (auto type : order)
    {
        const int t = (int) type;
        auto& pool = voices[(size_t) t];
        std::array<bool, voicesPerType> used {};

        for (int i = 0; i < set.count; ++i)
        {
            const auto& r = set.items[(size_t) i];
            if (r.type != type || ! r.enabled || ! c.on[(size_t) t]) continue;

            f.start = (int64_t) std::llround (r.start * f.sr);
            f.end   = (int64_t) std::llround (r.end * f.sr);
            const int64_t lead = type == EffectType::Reverse
                                   ? (int64_t) (f.sr * 60.0 / juce::jlimit (30.0, 300.0, f.bpm) * r.p[0]) : 0;
            const bool inside = type == EffectType::Reverse ? (f.tl >= f.start - lead && f.tl < f.start)
                                                            : (f.tl >= f.start && f.tl < f.end);
            if (! inside) continue;

            int slot = -1;
            for (int s = 0; s < voicesPerType; ++s) if (pool[(size_t) s]->regionId == r.id) { slot = s; break; }
            if (slot < 0)
                for (int s = 0; s < voicesPerType; ++s)
                    if (pool[(size_t) s]->regionId == 0) { slot = s; pool[(size_t) s]->reset(); break; }
            if (slot < 0)                                 // steal the tail of a finished region
                for (int s = 0; s < voicesPerType; ++s)
                    if (! used[(size_t) s] && pool[(size_t) s]->last.end * f.sr <= (double) f.tl)
                        { slot = s; pool[(size_t) s]->reset(); break; }
            if (slot < 0) continue;                       // more than 4 overlaps of one type

            auto& v = *pool[(size_t) slot];
            v.regionId = r.id;
            v.last = r;
            used[(size_t) slot] = true;

            f.env = 0;
            if (f.tl >= f.start && f.tl < f.end)
            {
                const double fi = juce::jmax (1.0, (double) r.fadeIn * f.sr), fo = juce::jmax (1.0, (double) r.fadeOut * f.sr);
                f.env = (float) juce::jmin (1.0, (double) (f.tl - f.start + 1) / fi, (double) (f.end - f.tl) / fo);
            }
            v.process (f, r, r.mix * c.mix[(size_t) t], io);
            active |= 1u << t;
        }

        for (int s = 0; s < voicesPerType; ++s)          // tails, then release
        {
            auto& v = *pool[(size_t) s];
            if (used[(size_t) s] || v.regionId == 0) continue;
            f.env = 0;
            if (v.hasTail() && c.on[(size_t) t])
            {
                f.start = (int64_t) std::llround (v.last.start * f.sr);
                f.end = (int64_t) std::llround (v.last.end * f.sr);
                v.process (f, v.last, v.last.mix * c.mix[(size_t) t], io);
                active |= 1u << t;
            }
            else v.regionId = 0;
        }
    }
    return active;
}
}
