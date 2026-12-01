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

// WHE F-003 (Faction Free), AllowTwoSide.TeamWar: war is declared on a whole team, not one faction. Ticking "At War"
// on any Alliance (or Horde) reputation faction sets it for every faction of that team, the server honours it both
// ways (the player can attack those NPCs, they attack the player), and new characters start at war with the other
// team (AllowTwoSide.TeamWarDefault). A header of its own so that ReputationMgr.h, which most of the core includes,
// stays unchanged.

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

    // The team of a reputation faction: the team whose group its faction templates belong to (Stormwind, Honor Hold,
    // Valiance Expedition, ... are Alliance), or TEAM_NEUTRAL (Booty Bay, Argent Dawn, ...). Faction Free changes the
    // templates' friend and enemy groups, not their own group.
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
            return result;
        }();

        auto itr = teams.find(factionId);
        return itr != teams.end() ? itr->second : TEAM_NEUTRAL;
    }
}

#endif
