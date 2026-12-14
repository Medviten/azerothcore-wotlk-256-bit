/*
 * This file is part of the AzerothCore Project. See AUTHORS file for Copyright information
 *
 * This program is free software; you can redistribute it and/or modify it
 * under the terms of the GNU Affero General Public License as published by the
 * Free Software Foundation; either version 3 of the License, or (at your
 * option) any later version.
 *
 * This program is distributed in the hope that it will be useful, but WITHOUT
 * ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or
 * FITNESS FOR A PARTICULAR PURPOSE. See the GNU Affero General Public License for
 * more details.
 *
 * You should have received a copy of the GNU General Public License along
 * with this program. If not, see <http://www.gnu.org/licenses/>.
 */

// Custom: Cataclysm's Archaeology (WHE F-150), after the 4.3.4 TrinityCore's. The world data comes from the
// archaeology_* world tables, which F-150 fills from the Cataclysm DBCs and TDB; while they are empty, nothing here
// does anything. 3.3.5a has neither the research update fields nor the research messages, so the state goes to the
// wowdecomp-256-bit client in custom messages (Opcodes.h 0x527-0x52B):
//   SMSG_RESEARCH_STATE          projects(16 x u16, one per branch) sites(16 x u16, 4 per continent) finds(16 x u8)
//   CMSG_RESEARCH_SOLVE          project(u32) keystones(u32)
//   SMSG_RESEARCH_COMPLETE       project(u32) firstCompleted(u32 unix time) completionCount(u32)
//   CMSG_REQUEST_RESEARCH_HISTORY
//   SMSG_RESEARCH_SETUP_HISTORY  count(u32), then count x (project(u32) firstCompleted(u32) completionCount(u32))

#ifndef ACORE_ARCHAEOLOGY_H
#define ACORE_ARCHAEOLOGY_H

#include "DatabaseEnvFwd.h"
#include "Define.h"
#include <array>
#include <map>
#include <unordered_map>
#include <vector>

class Player;

enum ArchaeologyContinent : uint8
{
    ARCHAEOLOGY_EASTERN_KINGDOMS = 0,
    ARCHAEOLOGY_KALIMDOR         = 1,
    ARCHAEOLOGY_OUTLAND          = 2,
    ARCHAEOLOGY_NORTHREND        = 3,
    MAX_ARCHAEOLOGY_CONTINENTS   = 4
};

constexpr uint32 SKILL_ARCHAEOLOGY = 794;  // SkillLine.dbc; F-150 moved F-016's racial skill off Cataclysm's id
constexpr uint8 ARCHAEOLOGY_SITES_PER_CONTINENT = 4;
constexpr uint8 ARCHAEOLOGY_SITE_SLOTS = ARCHAEOLOGY_SITES_PER_CONTINENT * MAX_ARCHAEOLOGY_CONTINENTS;
constexpr uint8 ARCHAEOLOGY_PROJECT_SLOTS = 16;
constexpr uint8 ARCHAEOLOGY_FINDS_PER_SITE = 3;
constexpr uint32 ARCHAEOLOGY_KEYSTONE_FRAGMENTS = 12;  // fragments one keystone stands in for

struct ArchaeologySite
{
    uint16 Id = 0;
    uint32 MapId = 0;
    uint16 ReqSkill = 0;
    uint8 MinLevel = 0;
    uint16 Branch = 0;
    std::vector<std::pair<float, float>> Polygon;  // the QuestPOIPoint outline, in order
    float MinX = 0.0f, MinY = 0.0f, MaxX = 0.0f, MaxY = 0.0f;

    bool Contains(float x, float y) const;
};

struct ArchaeologyBranch
{
    uint16 Id = 0;
    uint8 Slot = 0;          // its place in SMSG_RESEARCH_STATE's projects
    uint32 FragmentItem = 0; // the item behind the branch's fragment currency
    uint32 KeystoneItem = 0;
    uint32 FindObject = 0;   // the chest a survey turns up
    std::vector<uint16> Commons;
    std::vector<uint16> Rares;
};

struct ArchaeologyProject
{
    uint16 Id = 0;
    uint16 Branch = 0;
    uint8 Rarity = 0;        // ResearchProject.rarity: 0 common, 1 rare
    uint16 ReqSkill = 0;
    uint32 Fragments = 0;
    uint8 Keystones = 0;     // keystone sockets
    uint32 Spell = 0;
};

class ArchaeologyMgr
{
public:
    static ArchaeologyMgr* instance();

    void LoadData();
    [[nodiscard]] bool IsEnabled() const { return !_sites.empty() && !_projects.empty(); }

    [[nodiscard]] ArchaeologySite const* GetSite(uint16 id) const;
    [[nodiscard]] ArchaeologyBranch const* GetBranch(uint16 id) const;
    [[nodiscard]] ArchaeologyProject const* GetProject(uint16 id) const;
    [[nodiscard]] ArchaeologyBranch const* GetBranchByFindObject(uint32 entry) const;
    [[nodiscard]] std::map<uint16, ArchaeologyBranch> const& GetBranches() const { return _branches; }
    [[nodiscard]] std::vector<ArchaeologySite const*> const& GetContinentSites(uint8 continent) const { return _continentSites[continent]; }

private:
    std::unordered_map<uint16, ArchaeologySite> _sites;
    std::array<std::vector<ArchaeologySite const*>, MAX_ARCHAEOLOGY_CONTINENTS> _continentSites;
    std::map<uint16, ArchaeologyBranch> _branches;
    std::unordered_map<uint32, uint16> _findObjects;
    std::unordered_map<uint16, ArchaeologyProject> _projects;
};

#define sArchaeologyMgr ArchaeologyMgr::instance()

// One player's dig sites, active projects and solved artifacts
class Archaeology
{
public:
    explicit Archaeology(Player* player) : _player(player) { }

    void LoadFromDB(PreparedQueryResult sites, PreparedQueryResult projects, PreparedQueryResult completed);
    void OnSkillChanged(uint16 oldValue, uint16 newValue);
    void SendState() const;
    void SendHistory() const;

    [[nodiscard]] bool CanSurvey() const;  // standing in one of the player's dig sites
    void Survey();
    void OnFindLooted(uint32 findObject);
    void Solve(uint16 projectId, uint32 keystones);

private:
    struct Slot
    {
        uint16 Site = 0;
        uint8 Finds = 0;
        bool HasSpot = false;  // the next find's spot, picked on the site's map
        float X = 0.0f, Y = 0.0f;
    };

    struct Completed
    {
        uint32 FirstTime = 0;
        uint32 Count = 0;
    };

    [[nodiscard]] bool Active() const;
    [[nodiscard]] bool CanDigAt(ArchaeologySite const* site) const;
    [[nodiscard]] int8 SiteSlotAt() const;
    void FillSites(uint16 exclude = 0);
    void SetSite(uint8 slot, uint16 site, uint8 finds);
    bool PickSpot(Slot& slot) const;
    void FillProjects();
    void NewProject(ArchaeologyBranch const& branch);
    void SaveProject(uint16 branch, uint16 project) const;
    void Clear();

    Player* _player;
    bool _loaded = false;  // skills load before the archaeology rows; changes before that are the load itself
    std::array<Slot, ARCHAEOLOGY_SITE_SLOTS> _slots{};
    std::map<uint16, uint16> _projects;  // branch -> project
    std::map<uint16, Completed> _completed;
};

#endif
