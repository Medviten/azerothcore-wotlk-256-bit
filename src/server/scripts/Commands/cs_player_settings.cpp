/*
 * This file is part of the AzerothCore Project. See AUTHORS file for Copyright information
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful, but WITHOUT
 * ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or
 * FITNESS FOR A PARTICULAR PURPOSE. See the GNU General Public License for
 * more details.
 *
 * You should have received a copy of the GNU General Public License along
 * with this program. If not, see <http://www.gnu.org/licenses/>.
 */

#include "Chat.h"
#include "CommandScript.h"
#include "FactionFree.h"
#include "Player.h"
#include "PlayerSettings.h"
#include "RBAC.h"
#include "ReputationMgr.h"

using namespace Acore::ChatCommands;

class player_settings_commandscript : public CommandScript
{
public:
    player_settings_commandscript() : CommandScript("player_settings_commandscript") {}

    ChatCommandTable GetCommands() const override
    {
        static ChatCommandTable playerSettingsCommandTable =
        {
            { "announcer", HandleSettingsAnnouncerFlags, rbac::RBAC_PERM_COMMAND_SETTINGS_ANNOUNCER, Console::No },
        };
        static ChatCommandTable commandTable =
        {
            { "settings", playerSettingsCommandTable },
            { "friendlyalliance", HandleFriendlyAlliance, SEC_PLAYER, Console::No }, // Custom: WHE F-003
            { "friendlyhorde", HandleFriendlyHorde, SEC_PLAYER, Console::No },       // Custom: WHE F-003
        };
        return commandTable;
    }

    // Custom: WHE F-003 (Faction Free): .friendlyalliance and .friendlyhorde on|off|status. Friendly or hostile with
    // the whole team, see FactionFree.h. The WHEOptions add-on (WHE-common) matches the replies: keep their wording.
    static bool HandleFriendlyAlliance(ChatHandler* handler, Optional<std::string_view> argument)
    {
        return HandleFriendly(handler, TEAM_ALLIANCE, argument);
    }

    static bool HandleFriendlyHorde(ChatHandler* handler, Optional<std::string_view> argument)
    {
        return HandleFriendly(handler, TEAM_HORDE, argument);
    }

    static bool HandleFriendly(ChatHandler* handler, TeamId team, Optional<std::string_view> argument)
    {
        char const* teamName = team == TEAM_ALLIANCE ? "Alliance" : "Horde";
        FactionEntry const* header = sFactionStore.LookupEntry(FactionFree::HeaderOf(team));
        if (!FactionFree::TeamWar() || !header || !header->CanHaveReputation())
        {
            handler->PSendSysMessage("Friendly with the {}: not available on this realm", teamName);
            return true;
        }

        Player* player = handler->GetPlayer();
        ReputationMgr& reputationMgr = player->GetReputationMgr();
        if (argument == "on" || argument == "off")
        {
            if (!player->IsInCombat())
            {
                reputationMgr.SetAtWar(uint32(header->reputationListID), argument == "off"); // reports the new state
                return true;
            }

            handler->SendSysMessage("You can't change that in combat.");
        }
        else if (argument && argument != "status")
        {
            handler->PSendSysMessage("Usage: .friendly{} on|off|status", team == TEAM_ALLIANCE ? "alliance" : "horde");
            return true;
        }

        handler->PSendSysMessage("Friendly with the {}: {}", teamName, reputationMgr.IsAtWar(header) ? "off" : "on");
        return true;
    }

    static bool HandleSettingsAnnouncerFlags(ChatHandler* handler, std::string type, bool on)
    {
        Player* player = handler->GetPlayer();

        PlayerSetting setting;
        setting = player->GetPlayerSetting(AzerothcorePSSource, SETTING_ANNOUNCER_FLAGS);

        char const* label = nullptr;

        if (type == "bg")
        {
            on ? setting.RemoveFlag(ANNOUNCER_FLAG_DISABLE_BG_QUEUE) : setting.AddFlag(ANNOUNCER_FLAG_DISABLE_BG_QUEUE);
            player->UpdatePlayerSetting(AzerothcorePSSource, SETTING_ANNOUNCER_FLAGS, setting.value);
            label = "battleground queue";
        }
        else if (type == "arena")
        {
            on ? setting.RemoveFlag(ANNOUNCER_FLAG_DISABLE_ARENA_QUEUE) : setting.AddFlag(ANNOUNCER_FLAG_DISABLE_ARENA_QUEUE);
            player->UpdatePlayerSetting(AzerothcorePSSource, SETTING_ANNOUNCER_FLAGS, setting.value);
            label = "arena queue";
        }
        else if (type == "pvpstart")
        {
            on ? setting.RemoveFlag(ANNOUNCER_FLAG_DISABLE_PVP_START) : setting.AddFlag(ANNOUNCER_FLAG_DISABLE_PVP_START);
            player->UpdatePlayerSetting(AzerothcorePSSource, SETTING_ANNOUNCER_FLAGS, setting.value);
            label = "PvP start";
        }
        else if (type == "pvpall")
        {
            on ? setting.RemoveFlag(ANNOUNCER_FLAG_DISABLE_PVP_ALL) : setting.AddFlag(ANNOUNCER_FLAG_DISABLE_PVP_ALL);
            player->UpdatePlayerSetting(AzerothcorePSSource, SETTING_ANNOUNCER_FLAGS, setting.value);
            label = "PvP";
        }
        else if (type == "autobroadcast")
        {
            if (player->GetLevel() < sWorld->getIntConfig(CONFIG_AUTOBROADCAST_MIN_LEVEL_DISABLE))
            {
                handler->SetSentErrorMessage(true);
                handler->PSendSysMessage(LANG_CMD_AUTOBROADCAST_LVL_ERROR, sWorld->getIntConfig(CONFIG_AUTOBROADCAST_MIN_LEVEL_DISABLE));
            }

            on ? setting.RemoveFlag(ANNOUNCER_FLAG_DISABLE_AUTOBROADCAST) : setting.AddFlag(ANNOUNCER_FLAG_DISABLE_AUTOBROADCAST);
            player->UpdatePlayerSetting(AzerothcorePSSource, SETTING_ANNOUNCER_FLAGS, setting.value);
            label = "autobroadcast";
        }

        handler->SetSentErrorMessage(false);
        handler->PSendSysMessage(on ? LANG_CMD_SETTINGS_ANNOUNCER_ON : LANG_CMD_SETTINGS_ANNOUNCER_OFF, label ? label : type.c_str());
        return true;
    }
};

void AddSC_player_settings_commandscript()
{
    new player_settings_commandscript();
}
