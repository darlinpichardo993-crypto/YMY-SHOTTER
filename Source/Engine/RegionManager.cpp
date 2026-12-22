#include "RegionManager.h"
#include <algorithm>

namespace td
{
static constexpr double minLength = 0.02;

EffectRegion* RegionManager::find (uint32_t id)
{
    for (auto& r : list) if (r.id == id) return &r;
    return nullptr;
}

uint32_t RegionManager::create (EffectType type, double start, double end)
{
    if ((int) list.size() >= maxRegions) return 0;
    beginEdit();
    EffectRegion r;
    r.id = nextId++;
    r.type = type;
    r.start = std::max (0.0, std::min (start, end));
    r.end = std::max (r.start + minLength, std::max (start, end));
    r.p = defaultParams (type);
    list.push_back (r);
    selected = r.id;
    commit();
    return r.id;
}

uint32_t RegionManager::duplicate (uint32_t id)
{
    auto* src = find (id);
    if (src == nullptr || (int) list.size() >= maxRegions) return 0;
    auto copy = *src;
    beginEdit();
    const double len = copy.end - copy.start;
    copy.id = nextId++;
    copy.start += len;
    copy.end += len;
    list.push_back (copy);
    selected = copy.id;
    commit();
    return copy.id;
}

void RegionManager::remove (uint32_t id)
{
    if (find (id) == nullptr) return;
    beginEdit();
    list.erase (std::remove_if (list.begin(), list.end(), [id] (auto& r) { return r.id == id; }), list.end());
    if (selected == id) selected = 0;
    commit();
}

void RegionManager::move (uint32_t id, double newStart)
{
    if (auto* r = find (id))
    {
        const double len = r->end - r->start;
        r->start = std::max (0.0, newStart);
        r->end = r->start + len;
        commit();
    }
}

void RegionManager::resize (uint32_t id, double start, double end)
{
    if (auto* r = find (id))
    {
        r->start = std::max (0.0, std::min (start, end - minLength));
        r->end = std::max (r->start + minLength, end);
        commit();
    }
}

void RegionManager::clear()
{
    beginEdit();
    list.clear();
    selected = 0;
    commit();
}

void RegionManager::replaceAll (std::vector<EffectRegion> v)
{
    if ((int) v.size() > maxRegions) v.resize (maxRegions);
    list = std::move (v);
    undoStack.clear();
    redoStack.clear();
    selected = 0;
    nextId = 1;
    for (auto& r : list) nextId = std::max (nextId, r.id + 1);
    commit();
}

void RegionManager::beginEdit()
{
    undoStack.push_back (list);
    if (undoStack.size() > 100) undoStack.erase (undoStack.begin());
    redoStack.clear();
}

void RegionManager::commit()
{
    RegionSet s;
    s.count = (int) list.size();
    std::copy (list.begin(), list.end(), s.items.begin());
    exchange.publish (s);
}

bool RegionManager::undo()
{
    if (undoStack.empty()) return false;
    redoStack.push_back (list);
    list = undoStack.back();
    undoStack.pop_back();
    commit();
    return true;
}

bool RegionManager::redo()
{
    if (redoStack.empty()) return false;
    undoStack.push_back (list);
    list = redoStack.back();
    redoStack.pop_back();
    commit();
    return true;
}
}
