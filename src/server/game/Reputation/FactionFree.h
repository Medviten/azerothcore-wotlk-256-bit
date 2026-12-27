/*
 * This file is part of the AzerothCore Project. See AUTHORS file for Copyright information
 *
 * This program is free software; you can redistribute it and/or modify it
 * under the terms of the GNU Affero General Public License as published by the
 * Free Software Foundation; either version 3 of the License, or (at your
 * option) any later version.
 *
 * This program is distributed in the hope that it will be useful, but WITHOUT
 * ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS
 * FOR A PARTICULAR PURPOSE. See the GNU Affero General Public License for
 * more details.
 *
 * You should have received a copy of the GNU General Public License along
 * with this program. If not, see <http://www.gnu.org/licenses/>.
 */

#ifndef _FACTION_FREE_H
#define _FACTION_FREE_H

// WHE F-003 (Faction Free), AllowTwoSide.TeamWar: each character is friendly or hostile with the Alliance and with the
// Horde as a whole (.friendlyalliance and .friendlyhorde, or "At War" on any reputation faction of the team). Hostile:
// every faction of the team is at war, its base reputation is Hated, and its creatures and the player can attack each
// other. Friendly: the base reputation is Faction.dbc's. Earned reputation is stored apart from the base, so switching
// never changes it. New characters start hostile with the other team (AllowTwoSide.TeamWarDefault).
// The at-war flag of the team's header faction (HeaderOf), saved with the reputations, holds the choice. A header of
// its own so that ReputationMgr.h, which most of the core includes, stays unchanged.

#include "Config.h"
#include "DBCStores.h"
#include "SharedDefines.h"
#include <unordered_map>

namespace FactionFree
{
    // Read once: the reaction checks that ask run all the time
    inline bool TeamWar()
    {
        static bool const enabled = sConfigMgr->GetOption<bool>("AllowTwoSide.TeamWar", false, false);
        return enabled;
    }

    inline bool TeamWarDefault()
    {
        return sConfigMgr->GetOption<bool>("AllowTwoSide.TeamWarDefault", false, false);
    }

    // The faction all of a team's cities belong to: Alliance or Horde. Its flags are locked and hidden from the player.
    inline uint32 HeaderOf(TeamId team)
    {
        return team == TEAM_ALLIANCE ? 469 : 67;
    }

    // The team of a reputation faction: the team whose group its faction templates belong to (Stormwind, Honor Hold,
    // Valiance Expedition, ... are Alliance), else its parent faction's team (The Frostborn, The Taunka), or neutral
    // (Booty Bay, Argent Dawn, ...). Faction Free changes the templates' friend and enemy groups, not their own group.
    inline TeamId TeamOf(uint32 factionId)
    {
        static std::unordered_map<uint32, TeamId> const teams = []
        {
            std::unordered_map<uint32, uint32> groups;
            for (FactionTemplateEntry const* entry : sFactionTemplateStore)
                groups[entry->faction] |= entry->ourMask;

            std::unordered_map<uint32, TeamId> result;
            for (auto const& [faction, group] : groups)
            {
                bool alliance = (group & FACTION_MASK_ALLIANCE) != 0;
                bool horde = (group & FACTION_MASK_HORDE) != 0;
                if (alliance != horde)
                    result[faction] = alliance ? TEAM_ALLIANCE : TEAM_HORDE;
            }

            // Headers without templates: Alliance Forces, Alliance Vanguard, Horde Forces
            result[891] = TEAM_ALLIANCE;
            result[1037] = TEAM_ALLIANCE;
            result[892] = TEAM_HORDE;

            for (FactionEntry const* entry : sFactionStore)
            {
                auto parent = result.find(entry->team);
                if (entry->team && parent != result.end())
                    result.try_emplace(entry->ID, parent->second);
            }

            return result;
        }();

        auto itr = teams.find(factionId);
        return itr != teams.end() ? itr->second : TEAM_NEUTRAL;
    }
}

#endif
