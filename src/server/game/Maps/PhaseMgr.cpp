/*
 * Zeppelin custom content — Cata-style zone phasing progression (F-194).
 * See PhaseMgr.h for the design.
 */

#include "PhaseMgr.h"
#include "ConditionMgr.h"
#include "ObjectMgr.h"
#include "Player.h"
#include "World.h"
#include "WorldPacket.h"
#include <algorithm>

void PhaseMgr::Recalculate()
{
    if (!_player)
        return;

    // WHE F-152: zones without phase_definitions (or with them off) still get the map-wide terrain swaps
    PhaseDefinitionStore const& store = sObjectMgr->GetPhaseDefinitionStore();
    PhaseDefinitionStore::const_iterator itr = store.end();
    if (sWorld->getBoolConfig(CONFIG_GOBLIN_START_ZONE))
        itr = store.find(_player->GetZoneId());

    if (itr == store.end())
    {
        _zoneTerrainSwap = 0; // left a zone with swapped terrain, if any
        RefreshTerrainSwaps();
        return; // this zone is not phased — leave the phasemask as-is (auras / other systems own it)
    }

    if (_player->IsGameMaster())
    {
        if (_player->GetPhaseMask() != uint32(PHASEMASK_ANYWHERE))
            _player->SetPhaseMask(PHASEMASK_ANYWHERE, true);
        _zoneTerrainSwap = 0;
        RefreshTerrainSwaps(); // GMs see every phase, on the base terrain
        return;
    }

    uint32 phasemask = 0;
    uint32 terrainSwap = 0; // WHE F-102: the terrainswapmap of the definition that set the phasemask last
    for (PhaseDefinition const& def : itr->second)
    {
        ConditionList const conditions = sConditionMgr->GetConditionsForPhaseDefinition(def.zoneId, def.entry);
        if (!sConditionMgr->IsObjectMeetToConditions(_player, conditions))
            continue;

        if (def.IsOverwritingExistingPhases())
        {
            phasemask = def.phasemask;
            terrainSwap = def.terrainswapmap;
        }
        else if (def.terrainswapmap && !def.IsNegatingPhasemask())
            terrainSwap = def.terrainswapmap;
        else if (def.IsNegatingPhasemask())
            phasemask &= ~def.phasemask;
        else
            phasemask |= def.phasemask;

        if (def.IsLastDefinition())
            break;
    }

    // Custom: F-134, phase auras add to the zone's phases (Cataclysm's PhaseMgr merged both): the Wandering Isle's
    // duel phase 102515 must not hide the zone's own phases, nor a recalculation drop the aura's
    uint32 const finalMask = (phasemask ? phasemask : uint32(PHASEMASK_NORMAL)) | _player->GetPhaseByAuras();
    if (_player->GetPhaseMask() != finalMask)
        _player->SetPhaseMask(finalMask, true);

    _zoneTerrainSwap = terrainSwap;
    RefreshTerrainSwaps();
}

void PhaseMgr::ResendTerrainSwaps()
{
    if (int32(_player->GetMapId()) != _terrainSwapMapId)
        _zoneTerrainSwap = 0; // another map's zone; Recalculate sets the new one's

    _terrainSwapMapId = -1;
    RefreshTerrainSwaps();
}

void PhaseMgr::RefreshTerrainSwaps()
{
    // Stock behaviour (no extra SMSG_SET_PHASE_SHIFT) unless a swap source is on
    if (!_player || !(sWorld->getBoolConfig(CONFIG_TERRAIN_PHASING) || sWorld->getBoolConfig(CONFIG_GOBLIN_START_ZONE)))
        return;

    std::vector<uint32> swaps;
    if (!_player->IsGameMaster()) // GMs see every phase, on the base terrain
    {
        if (_zoneTerrainSwap)
            swaps.push_back(_zoneTerrainSwap);

        uint32 const mask = _player->GetPhaseMask();
        if (TerrainSwapInfo const* info = sObjectMgr->GetTerrainSwapInfo(_player->GetMapId()))
            for (TerrainSwapRule const& rule : info->mapRules)
                if ((mask & rule.phasemask) == rule.phasemask && std::find(swaps.begin(), swaps.end(), rule.swapMapId) == swaps.end())
                    swaps.push_back(rule.swapMapId);
    }

    // Sent at least once per PhaseMgr (login), as the client keeps the last swaps it was told
    int32 const mapId = int32(_player->GetMapId());
    if (mapId == _terrainSwapMapId && swaps == _terrainSwaps)
        return;

    _terrainSwapMapId = mapId;
    SendTerrainSwaps(swaps);
}

bool PhaseMgr::HandlesCurrentZone() const
{
    if (!_player || !sWorld->getBoolConfig(CONFIG_GOBLIN_START_ZONE) || _player->IsGameMaster())
        return false;
    PhaseDefinitionStore const& store = sObjectMgr->GetPhaseDefinitionStore();
    return store.find(_player->GetZoneId()) != store.end();
}

void PhaseMgr::SendTerrainSwaps(std::vector<uint32> const& swapMapIds)
{
    _terrainSwaps = swapMapIds;
    WorldPacket data(SMSG_SET_PHASE_SHIFT, 4 + 8 * std::max<std::size_t>(swapMapIds.size(), 1));
    data << uint32(_player->GetPhaseMask());
    if (swapMapIds.empty())
        data << uint32(0) << int32(_player->GetMapId()); // none
    for (uint32 swapMapId : swapMapIds)
        data << uint32(swapMapId) << int32(_player->GetMapId());
    _player->SendDirectMessage(&data);
}

uint32 TerrainSwapInfo::Resolve(uint32 phaseMask) const
{
    // A player's mask is always exactly one definition's (every swap zone's rows OVERWRITE), so an
    // exact match is the same pick PhaseMgr::Recalculate sends the client.
    for (TerrainSwapRule const& rule : rules)
        if (rule.phasemask == phaseMask)
            return rule.swapMapId;

    // Creatures/GOs: one also visible in the normal world is seen on base terrain too - keep it.
    if (phaseMask & 0x1) // PHASEMASK_NORMAL
        return 0;

    // Otherwise swap only when every definition the mask overlaps shows the same terrain
    // (e.g. a creature in phase 8 is seen by 16392/32776/32808 players, all on 659).
    uint32 found = 0;
    bool any = false;
    for (TerrainSwapRule const& rule : rules)
    {
        if (!(rule.phasemask & phaseMask))
            continue;

        if (any && rule.swapMapId != found)
            return 0;

        found = rule.swapMapId;
        any = true;
    }

    return found;
}
