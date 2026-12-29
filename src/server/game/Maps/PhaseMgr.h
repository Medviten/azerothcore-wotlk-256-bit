/*
 * Zeppelin custom content — Cata-style zone phasing progression (F-194).
 *
 * Server-side, definition-driven phasing backported from TrinityCore 4.3.4 (Project
 * Neltharion) so a zone's world-state progresses as the player quests. Per-zone ordered
 * phase_definitions are gated by conditions (CONDITION_SOURCE_TYPE_PHASE) on quest state;
 * the resolved phasemask is applied via Player::SetPhaseMask (visibility). The CLIENT terrain
 * swap (terrainswapmap) is sent with SMSG_SET_PHASE_SHIFT (WHE F-102); the SERVER side of it (heights, liquid,
 * area, navmesh) is TerrainSwapInfo below, consumed by Map/GridTerrainLoader/PathGenerator (I-385).
 * phaseId is ignored on 3.3.5a.
 *
 * WHE F-152 (terrain phasing) widens the terrain swap: several swaps at once (the zone's, then map-wide ones), and
 * map-wide swaps by phase bits from terrain_swap_phase (TerrainPhasing.Enable), so a phase aura can swap terrain.
 */

#ifndef ZEPPELIN_PHASEMGR_H
#define ZEPPELIN_PHASEMGR_H

#include "Define.h"
#include <list>
#include <unordered_map>
#include <vector>

class Player;

enum PhasingFlags
{
    PHASE_FLAG_OVERWRITE_EXISTING = 0x01, // replace the accumulated phasemask instead of OR-ing
    PHASE_FLAG_NO_MORE_PHASES     = 0x02, // stop after this definition matches
    PHASE_FLAG_NEGATE_PHASE       = 0x04  // clear these bits instead of setting them
};

struct PhaseDefinition
{
    uint32 zoneId         = 0;
    uint32 entry          = 0;
    uint32 phasemask      = 0;
    uint32 phaseId        = 0;   // client-side (terrain-swap era) — ignored on 3.3.5a
    uint32 terrainswapmap = 0;   // swap map id; server terrain via TerrainSwapInfo (I-385)
    uint32 originmap      = 0;
    uint8  flags          = 0;

    [[nodiscard]] bool IsOverwritingExistingPhases() const { return (flags & PHASE_FLAG_OVERWRITE_EXISTING) != 0; }
    [[nodiscard]] bool IsLastDefinition() const { return (flags & PHASE_FLAG_NO_MORE_PHASES) != 0; }
    [[nodiscard]] bool IsNegatingPhasemask() const { return (flags & PHASE_FLAG_NEGATE_PHASE) != 0; }
};

typedef std::list<PhaseDefinition> PhaseDefinitionContainer;
typedef std::unordered_map<uint32 /*zoneId*/, PhaseDefinitionContainer> PhaseDefinitionStore;

// I-385 server-side terrain swap. For a map that hosts a zone with terrainswapmap definitions:
// every definition of those zones (swapMapId 0 = that phase keeps the base terrain), and the
// distinct swap maps whose maps/<swap><gx><gy>.map overlay the base grids. Which grids actually
// swap is decided by which overlay files exist, so a phase bit only changes terrain where a
// swap tile was shipped.
struct TerrainSwapRule
{
    uint32 phasemask = 0;
    uint32 swapMapId = 0;
};

struct TerrainSwapInfo
{
    std::vector<TerrainSwapRule> rules;   // definition (entry) order
    std::vector<uint32> swapMapIds;

    // WHE F-152: map-wide swaps from terrain_swap_phase, for anything whose phasemask has all of a rule's bits (a
    // phase aura's, e.g. F-153's Cataclysm world). They come after the zone's swap, so a zone phase's tiles win where
    // both have one. mapRuleBits: their bits together, left out of the mask the zone rules match.
    std::vector<TerrainSwapRule> mapRules;
    uint32 mapRuleBits = 0;

    // Swap map for an object's phasemask from the zone rules, 0 = base terrain.
    [[nodiscard]] uint32 Resolve(uint32 phaseMask) const;

    // WHE F-152: the first swap map, the zone's then the map-wide ones, for which has(swapMapId) is true; 0 = none.
    // has() says whether that swap has what the caller needs here (a grid's terrain, a navmesh tile).
    template<class Has>
    [[nodiscard]] uint32 FindSwap(uint32 phaseMask, Has&& has) const
    {
        if (uint32 zoneSwap = Resolve(phaseMask & ~mapRuleBits))
            if (has(zoneSwap))
                return zoneSwap;

        for (TerrainSwapRule const& rule : mapRules)
            if ((phaseMask & rule.phasemask) == rule.phasemask && has(rule.swapMapId))
                return rule.swapMapId;

        return 0;
    }
};

typedef std::unordered_map<uint32 /*mapId*/, TerrainSwapInfo> TerrainSwapStore;

class PhaseMgr
{
public:
    explicit PhaseMgr(Player* player) : _player(player) { }

    // Recompute the player's definition-driven phasemask for their current zone and apply it.
    // Safe to call when the current zone has no phase_definitions (no-op).
    void Recalculate();

    // Fired when something that a phase condition could depend on changed (zone change,
    // quest accept/complete/reward/abandon, login). Currently just recalculates.
    void NotifyConditionChanged() { Recalculate(); }

    // Custom: F-134, whether the player's zone has phase_definitions (then phase auras go through Recalculate)
    [[nodiscard]] bool HandlesCurrentZone() const;

    // WHE F-152: send the client the terrain swaps for the player's map and phasemask if they changed: the zone's
    // (from Recalculate) first, then terrain_swap_phase's. Called after phase aura changes too.
    void RefreshTerrainSwaps();

    // WHE F-152: send them again although they didn't change. The client forgets them when it loads a map, and a saved
    // phase aura is applied before the client is told which map to load. Called before the player is added to the map,
    // so the ground is there when the client places them.
    void ResendTerrainSwaps();

private:
    // WHE F-102/F-152: tell the client which maps' tiles replace the base terrain, first listed first. Our client reads
    // (swap map, base map) pairs after SMSG_SET_PHASE_SHIFT's phase (one pair 0, -1 = none); stock clients only read
    // the phase, and F-102's single-swap client reads only the first pair.
    void SendTerrainSwaps(std::vector<uint32> const& swapMapIds);

    Player* _player;
    uint32 _zoneTerrainSwap = 0;                  // the zone's swap, from Recalculate
    std::vector<uint32> _terrainSwaps;            // last sent
    int32 _terrainSwapMapId = -1;                 // the map they were sent for
};

#endif // ZEPPELIN_PHASEMGR_H
