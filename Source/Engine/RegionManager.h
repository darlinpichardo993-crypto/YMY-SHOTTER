#pragma once
#include "EffectRegion.h"
#include <atomic>
#include <vector>

namespace td
{
/** Lock-free single-writer / single-reader hand-off (triple buffer). */
class RegionExchange
{
public:
    void publish (const RegionSet& s)
    {
        buffers[back] = s;
        back = middle.exchange (back | dirty, std::memory_order_acq_rel) & 3;
    }
    const RegionSet& acquire()          // audio thread
    {
        if (middle.load (std::memory_order_acquire) & dirty)
            front = middle.exchange (front, std::memory_order_acq_rel) & 3;
        return buffers[front];
    }
private:
    static constexpr int dirty = 4;
    std::array<RegionSet, 3> buffers {};
    std::atomic<int> middle { 1 };
    int back = 0, front = 2;
};

/** Message-thread owner of all regions, with undo/redo. Call beginEdit() before a gesture. */
class RegionManager
{
public:
    RegionManager (RegionExchange& e) : exchange (e) {}

    const std::vector<EffectRegion>& regions() const { return list; }
    EffectRegion* find (uint32_t id);
    uint32_t create (EffectType, double start, double end);
    uint32_t duplicate (uint32_t id);
    void remove (uint32_t id);
    void move (uint32_t id, double newStart);
    void resize (uint32_t id, double start, double end);
    void clear();
    void replaceAll (std::vector<EffectRegion>);

    void beginEdit();
    void commit();                       // publish changes to the audio thread
    bool undo();
    bool redo();

    uint32_t selected = 0;

private:
    RegionExchange& exchange;
    std::vector<EffectRegion> list;
    std::vector<std::vector<EffectRegion>> undoStack, redoStack;
    uint32_t nextId = 1;
};
}
