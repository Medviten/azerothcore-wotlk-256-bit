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

// Custom: Cataclysm's Archaeology (WHE F-150), see Archaeology.h

#include "Archaeology.h"
#include "DatabaseEnv.h"
#include "GameTime.h"
#include "Log.h"
#include "Map.h"
#include "ObjectMgr.h"
#include "Player.h"
#include "Random.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "Timer.h"
#include "World.h"
#include "WorldPacket.h"
#include "WorldSession.h"
#include "Containers.h"
#include <algorithm>
#include <cmath>
#include <limits>

namespace
{
    // Cataclysm's survey tools and their ranges (the 4.3.4 TrinityCore's)
    constexpr uint32 SURVEY_TOOL_GREEN = 204272;
    constexpr uint32 SURVEY_TOOL_YELLOW = 206589;
    constexpr uint32 SURVEY_TOOL_RED = 206590;
    constexpr float FIND_DIST = 10.0f;       // a survey this close turns up the find
    constexpr float GREEN_DIST = 30.0f;
    constexpr float YELLOW_DIST = 100.0f;
    constexpr uint32 SURVEY_TOOL_SECONDS = 4;
    constexpr uint32 FIND_SECONDS = 60;
    constexpr uint16 FIND_SKILL_GAIN_BELOW = 50;  // finds raise the skill only this far; solving does the rest
    constexpr uint32 SPOT_TRIES = 30;

    int8 ContinentOf(uint32 mapId)
    {
        switch (mapId)
        {
            case 0:   return ARCHAEOLOGY_EASTERN_KINGDOMS;
            case 1:   return ARCHAEOLOGY_KALIMDOR;
            case 530: return ARCHAEOLOGY_OUTLAND;
            case 571: return ARCHAEOLOGY_NORTHREND;
            default:  return -1;
        }
    }
}

bool ArchaeologySite::Contains(float x, float y) const
{
    if (Polygon.size() < 3 || x < MinX || x > MaxX || y < MinY || y > MaxY)
        return false;

    // even-odd rule
    bool inside = false;
    for (std::size_t i = 0, j = Polygon.size() - 1; i < Polygon.size(); j = i++)
    {
        auto const& [xi, yi] = Polygon[i];
        auto const& [xj, yj] = Polygon[j];
        if ((yi > y) != (yj > y) && x < (xj - xi) * (y - yi) / (yj - yi) + xi)
            inside = !inside;
    }
    return inside;
}

ArchaeologyMgr* ArchaeologyMgr::instance()
{
    static ArchaeologyMgr instance;
    return &instance;
}

ArchaeologySite const* ArchaeologyMgr::GetSite(uint16 id) const
{
    auto itr = _sites.find(id);
    return itr != _sites.end() ? &itr->second : nullptr;
}

ArchaeologyBranch const* ArchaeologyMgr::GetBranch(uint16 id) const
{
    auto itr = _branches.find(id);
    return itr != _branches.end() ? &itr->second : nullptr;
}

ArchaeologyProject const* ArchaeologyMgr::GetProject(uint16 id) const
{
    auto itr = _projects.find(id);
    return itr != _projects.end() ? &itr->second : nullptr;
}

ArchaeologyBranch const* ArchaeologyMgr::GetBranchByFindObject(uint32 entry) const
{
    auto itr = _findObjects.find(entry);
    return itr != _findObjects.end() ? GetBranch(itr->second) : nullptr;
}

void ArchaeologyMgr::LoadData()
{
    uint32 oldMSTime = getMSTime();

    _sites.clear();
    for (auto& sites : _continentSites)
        sites.clear();
    _branches.clear();
    _findObjects.clear();
    _projects.clear();

    if (QueryResult result = WorldDatabase.Query("SELECT Id, FragmentItem, KeystoneItem, FindObject FROM archaeology_branches ORDER BY Id"))
    {
        do
        {
            Field* fields = result->Fetch();
            ArchaeologyBranch branch;
            branch.Id = fields[0].Get<uint16>();
            branch.FragmentItem = fields[1].Get<uint32>();
            branch.KeystoneItem = fields[2].Get<uint32>();
            branch.FindObject = fields[3].Get<uint32>();
            if (_branches.size() >= ARCHAEOLOGY_PROJECT_SLOTS)
            {
                LOG_ERROR("sql.sql", "Table `archaeology_branches`: branch {} is past the {} the client shows, skipped", branch.Id, ARCHAEOLOGY_PROJECT_SLOTS);
                continue;
            }
            if (!sObjectMgr->GetItemTemplate(branch.FragmentItem) || !sObjectMgr->GetGameObjectTemplate(branch.FindObject))
            {
                LOG_ERROR("sql.sql", "Table `archaeology_branches`: branch {} has a missing fragment item {} or find object {}, skipped",
                    branch.Id, branch.FragmentItem, branch.FindObject);
                continue;
            }
            if (branch.KeystoneItem && !sObjectMgr->GetItemTemplate(branch.KeystoneItem))
            {
                LOG_ERROR("sql.sql", "Table `archaeology_branches`: branch {} has a missing keystone item {}, set to none", branch.Id, branch.KeystoneItem);
                branch.KeystoneItem = 0;
            }
            branch.Slot = uint8(_branches.size());
            _findObjects[branch.FindObject] = branch.Id;
            _branches[branch.Id] = std::move(branch);
        } while (result->NextRow());
    }

    if (QueryResult result = WorldDatabase.Query("SELECT Id, Branch, Rarity, ReqSkill, Fragments, Keystones, Spell FROM archaeology_projects"))
    {
        do
        {
            Field* fields = result->Fetch();
            ArchaeologyProject project;
            project.Id = fields[0].Get<uint16>();
            project.Branch = fields[1].Get<uint16>();
            project.Rarity = fields[2].Get<uint8>();
            project.ReqSkill = fields[3].Get<uint16>();
            project.Fragments = fields[4].Get<uint32>();
            project.Keystones = fields[5].Get<uint8>();
            project.Spell = fields[6].Get<uint32>();

            auto branch = _branches.find(project.Branch);
            if (branch == _branches.end() || !sSpellMgr->GetSpellInfo(project.Spell))
            {
                LOG_ERROR("sql.sql", "Table `archaeology_projects`: project {} has an unknown branch {} or spell {}, skipped",
                    project.Id, project.Branch, project.Spell);
                continue;
            }
            (project.Rarity ? branch->second.Rares : branch->second.Commons).push_back(project.Id);
            _projects[project.Id] = project;
        } while (result->NextRow());
    }

    if (QueryResult result = WorldDatabase.Query("SELECT Id, MapId, ReqSkill, MinLevel, Branch FROM archaeology_sites"))
    {
        do
        {
            Field* fields = result->Fetch();
            ArchaeologySite site;
            site.Id = fields[0].Get<uint16>();
            site.MapId = fields[1].Get<uint32>();
            site.ReqSkill = fields[2].Get<uint16>();
            site.MinLevel = fields[3].Get<uint8>();
            site.Branch = fields[4].Get<uint16>();
            if (ContinentOf(site.MapId) < 0 || !GetBranch(site.Branch))
            {
                LOG_ERROR("sql.sql", "Table `archaeology_sites`: site {} has an unsupported map {} or unknown branch {}, skipped",
                    site.Id, site.MapId, site.Branch);
                continue;
            }
            _sites[site.Id] = std::move(site);
        } while (result->NextRow());
    }

    if (QueryResult result = WorldDatabase.Query("SELECT SiteId, X, Y FROM archaeology_site_points ORDER BY SiteId, Idx"))
    {
        do
        {
            Field* fields = result->Fetch();
            auto site = _sites.find(fields[0].Get<uint16>());
            if (site != _sites.end())
                site->second.Polygon.emplace_back(fields[1].Get<float>(), fields[2].Get<float>());
        } while (result->NextRow());
    }

    for (auto itr = _sites.begin(); itr != _sites.end();)
    {
        ArchaeologySite& site = itr->second;
        if (site.Polygon.size() < 3)
        {
            LOG_ERROR("sql.sql", "Table `archaeology_site_points`: site {} has no outline, skipped", site.Id);
            itr = _sites.erase(itr);
            continue;
        }
        auto [minX, maxX] = std::minmax_element(site.Polygon.begin(), site.Polygon.end(), [](auto const& a, auto const& b) { return a.first < b.first; });
        auto [minY, maxY] = std::minmax_element(site.Polygon.begin(), site.Polygon.end(), [](auto const& a, auto const& b) { return a.second < b.second; });
        site.MinX = minX->first;
        site.MaxX = maxX->first;
        site.MinY = minY->second;
        site.MaxY = maxY->second;
        _continentSites[ContinentOf(site.MapId)].push_back(&site);
        ++itr;
    }

    LOG_INFO("server.loading", ">> Loaded {} archaeology branches, {} projects and {} dig sites in {} ms",
        _branches.size(), _projects.size(), _sites.size(), GetMSTimeDiffToNow(oldMSTime));
}

// shortcut: the archaeology rows are written as things happen (as the 4.3.4 TrinityCore does), not in the player's
// save transaction, so a crash between the two can leave them a save ahead of the inventory
void Archaeology::LoadFromDB(PreparedQueryResult sites, PreparedQueryResult projects, PreparedQueryResult completed)
{
    _loaded = true;
    if (!sArchaeologyMgr->IsEnabled())
        return;

    if (sites)
    {
        do
        {
            Field* fields = sites->Fetch();
            uint8 slot = fields[0].Get<uint8>();
            uint16 siteId = fields[1].Get<uint16>();
            ArchaeologySite const* site = sArchaeologyMgr->GetSite(siteId);
            if (slot >= ARCHAEOLOGY_SITE_SLOTS || !site || ContinentOf(site->MapId) != slot / ARCHAEOLOGY_SITES_PER_CONTINENT)
                continue;
            _slots[slot].Site = siteId;
            _slots[slot].Finds = std::min<uint8>(fields[2].Get<uint8>(), ARCHAEOLOGY_FINDS_PER_SITE - 1);
        } while (sites->NextRow());
    }

    if (projects)
    {
        do
        {
            Field* fields = projects->Fetch();
            uint16 branch = fields[0].Get<uint16>();
            ArchaeologyProject const* project = sArchaeologyMgr->GetProject(fields[1].Get<uint16>());
            if (project && project->Branch == branch)
                _projects[branch] = project->Id;
        } while (projects->NextRow());
    }

    if (completed)
    {
        do
        {
            Field* fields = completed->Fetch();
            Completed& entry = _completed[fields[0].Get<uint16>()];
            entry.FirstTime = fields[1].Get<uint32>();
            entry.Count = fields[2].Get<uint32>();
        } while (completed->NextRow());
    }

    if (Active())
    {
        FillSites();
        FillProjects();
    }
}

bool Archaeology::Active() const
{
    return _loaded && sArchaeologyMgr->IsEnabled() && _player->HasSkill(SKILL_ARCHAEOLOGY);
}

bool Archaeology::CanDigAt(ArchaeologySite const* site) const
{
    return _player->GetSkillValue(SKILL_ARCHAEOLOGY) >= site->ReqSkill && _player->GetLevel() >= site->MinLevel;
}

void Archaeology::OnSkillChanged(uint16 oldValue, uint16 newValue)
{
    if (!_loaded || !sArchaeologyMgr->IsEnabled())
        return;

    if (!newValue)
    {
        Clear();
        SendState();
        return;
    }

    // learning it, or a skill-up that opens Outland (300), Northrend (375) or the Cataclysm sites (450)
    FillSites();
    if (!oldValue)
        FillProjects();
    SendState();
}

void Archaeology::Clear()
{
    for (Slot& slot : _slots)
        slot = Slot();
    _projects.clear();

    for (CharacterDatabaseStatements id : { CHAR_DEL_ARCHAEOLOGY_SITES, CHAR_DEL_ARCHAEOLOGY_PROJECTS })
    {
        CharacterDatabasePreparedStatement* stmt = CharacterDatabase.GetPreparedStatement(id);
        stmt->SetData(0, _player->GetGUID().GetCounter());
        CharacterDatabase.Execute(stmt);
    }
}

void Archaeology::FillSites(uint16 exclude)
{
    for (uint8 continent = 0; continent < MAX_ARCHAEOLOGY_CONTINENTS; ++continent)
    {
        uint8 const first = continent * ARCHAEOLOGY_SITES_PER_CONTINENT;
        for (uint8 slot = first; slot < first + ARCHAEOLOGY_SITES_PER_CONTINENT; ++slot)
        {
            if (_slots[slot].Site)
                continue;

            std::vector<uint16> candidates;
            for (ArchaeologySite const* site : sArchaeologyMgr->GetContinentSites(continent))
            {
                if (site->Id == exclude || !CanDigAt(site))
                    continue;
                bool taken = false;
                for (uint8 other = first; other < first + ARCHAEOLOGY_SITES_PER_CONTINENT; ++other)
                    taken |= _slots[other].Site == site->Id;
                if (!taken)
                    candidates.push_back(site->Id);
            }
            if (!candidates.empty())
                SetSite(slot, Acore::Containers::SelectRandomContainerElement(candidates), 0);
        }
    }
}

void Archaeology::SetSite(uint8 slot, uint16 site, uint8 finds)
{
    _slots[slot] = Slot();
    _slots[slot].Site = site;
    _slots[slot].Finds = finds;

    CharacterDatabasePreparedStatement* stmt;
    if (site)
    {
        stmt = CharacterDatabase.GetPreparedStatement(CHAR_REP_ARCHAEOLOGY_SITE);
        stmt->SetData(0, _player->GetGUID().GetCounter());
        stmt->SetData(1, slot);
        stmt->SetData(2, site);
        stmt->SetData(3, finds);
    }
    else
    {
        stmt = CharacterDatabase.GetPreparedStatement(CHAR_DEL_ARCHAEOLOGY_SITE);
        stmt->SetData(0, _player->GetGUID().GetCounter());
        stmt->SetData(1, slot);
    }
    CharacterDatabase.Execute(stmt);
}

// A random spot in the site's outline, on dry ground where there is some (the Vashj'ir sites are on the sea floor).
// Picked on the site's own map, where the terrain can be read.
bool Archaeology::PickSpot(Slot& slot) const
{
    ArchaeologySite const* site = sArchaeologyMgr->GetSite(slot.Site);
    Map* map = _player->GetMap();
    if (!site || map->GetId() != site->MapId)
        return false;

    bool found = false;
    for (uint32 i = 0; i < SPOT_TRIES; ++i)
    {
        float x = frand(site->MinX, site->MaxX);
        float y = frand(site->MinY, site->MaxY);
        if (!site->Contains(x, y))
            continue;

        float ground = map->GetHeight(_player->GetPhaseMask(), x, y, MAX_HEIGHT);
        if (ground <= INVALID_HEIGHT)
            continue;

        slot.X = x;
        slot.Y = y;
        found = true;

        LiquidData const liquid = map->GetLiquidData(_player->GetPhaseMask(), x, y, ground, _player->GetCollisionHeight(), {});
        if (!(liquid.Status & (LIQUID_MAP_IN_WATER | LIQUID_MAP_UNDER_WATER)))
            break;
    }

    slot.HasSpot = found;
    return found;
}

bool Archaeology::CanSurvey() const
{
    return SiteSlotAt() >= 0;
}

int8 Archaeology::SiteSlotAt() const
{
    if (!Active())
        return -1;

    int8 continent = ContinentOf(_player->GetMapId());
    if (continent < 0)
        return -1;

    uint8 const first = continent * ARCHAEOLOGY_SITES_PER_CONTINENT;
    for (uint8 slot = first; slot < first + ARCHAEOLOGY_SITES_PER_CONTINENT; ++slot)
        if (ArchaeologySite const* site = sArchaeologyMgr->GetSite(_slots[slot].Site))
            if (site->Contains(_player->GetPositionX(), _player->GetPositionY()))
                return int8(slot);

    return -1;
}

void Archaeology::Survey()
{
    int8 index = SiteSlotAt();
    if (index < 0)
        return;

    Slot& slot = _slots[index];
    if (!slot.HasSpot && !PickSpot(slot))
        return;

    // the tool goes 2 yards ahead, unless the ground there is out of sight or reach
    float const o = _player->GetOrientation();
    float x = _player->GetPositionX() + std::cos(o) * 2.0f;
    float y = _player->GetPositionY() + std::sin(o) * 2.0f;
    float const z = _player->GetPositionZ();
    float ground = _player->GetMap()->GetHeight(_player->GetPhaseMask(), x, y, z + 5.0f);
    if (std::fabs(z - ground) >= 5.0f || !_player->IsWithinLOS(x, y, ground))
    {
        x = _player->GetPositionX();
        y = _player->GetPositionY();
        ground = z;
    }

    float const dist = _player->GetExactDist2d(slot.X, slot.Y);
    if (dist > FIND_DIST)
    {
        float angle = std::atan2(slot.Y - _player->GetPositionY(), slot.X - _player->GetPositionX());
        uint32 tool;
        if (dist < GREEN_DIST)
        {
            tool = SURVEY_TOOL_GREEN;
            angle += frand(-float(M_PI) / 12.0f, float(M_PI) / 12.0f);
        }
        else if (dist < YELLOW_DIST)
        {
            tool = SURVEY_TOOL_YELLOW;
            angle += frand(-float(M_PI) / 6.0f, float(M_PI) / 6.0f);
        }
        else
        {
            tool = SURVEY_TOOL_RED;
            angle += frand(-float(M_PI) / 3.0f, float(M_PI) / 3.0f);
        }
        _player->SummonGameObject(tool, x, y, ground, angle, 0.0f, 0.0f, std::sin(angle / 2.0f), std::cos(angle / 2.0f), SURVEY_TOOL_SECONDS);
        return;
    }

    ArchaeologySite const* site = sArchaeologyMgr->GetSite(slot.Site);
    ArchaeologyBranch const* branch = sArchaeologyMgr->GetBranch(site->Branch);
    float const angle = frand(0.0f, 2.0f * float(M_PI));
    _player->SummonGameObject(branch->FindObject, x, y, ground, angle, 0.0f, 0.0f, std::sin(angle / 2.0f), std::cos(angle / 2.0f), FIND_SECONDS);

    if (slot.Finds + 1 >= ARCHAEOLOGY_FINDS_PER_SITE)
    {
        // the site is dug out: another one of the continent takes its place
        uint16 const done = slot.Site;
        slot.Site = 0;
        FillSites(done);
        if (!slot.Site)
            SetSite(uint8(index), done, 0);
    }
    else
        SetSite(uint8(index), slot.Site, slot.Finds + 1);

    SendState();
}

void Archaeology::OnFindLooted(uint32 findObject)
{
    if (!Active())
        return;

    if (ArchaeologyBranch const* branch = sArchaeologyMgr->GetBranchByFindObject(findObject))
        if (!_projects.count(branch->Id))
        {
            NewProject(*branch);
            SendState();
        }

    if (_player->GetPureSkillValue(SKILL_ARCHAEOLOGY) < FIND_SKILL_GAIN_BELOW)
        _player->UpdateSkillPro(SKILL_ARCHAEOLOGY, 1000, sWorld->getIntConfig(CONFIG_SKILL_GAIN_GATHERING));
}

void Archaeology::FillProjects()
{
    for (auto const& [id, branch] : sArchaeologyMgr->GetBranches())
    {
        auto itr = _projects.find(id);
        if (itr != _projects.end())
        {
            // a rare artifact is solved once
            ArchaeologyProject const* project = sArchaeologyMgr->GetProject(itr->second);
            if (project && !(project->Rarity && _completed.count(project->Id)))
                continue;
        }
        else if (!_player->GetItemCount(branch.FragmentItem))
            continue;  // a branch starts with its first fragments

        NewProject(branch);
    }
}

// The 4.3.4 TrinityCore's choice: a rare artifact not solved yet, with the chance of the rares' share of the branch;
// otherwise a common one, one not solved yet first
void Archaeology::NewProject(ArchaeologyBranch const& branch)
{
    uint16 const skill = _player->GetPureSkillValue(SKILL_ARCHAEOLOGY);

    std::vector<uint16> rares, commons, solvedCommons;
    for (uint16 id : branch.Rares)
        if (sArchaeologyMgr->GetProject(id)->ReqSkill <= skill && !_completed.count(id))
            rares.push_back(id);
    for (uint16 id : branch.Commons)
        if (sArchaeologyMgr->GetProject(id)->ReqSkill <= skill)
            (_completed.count(id) ? solvedCommons : commons).push_back(id);

    float const rareChance = float(rares.size()) / float(std::max<std::size_t>(1, branch.Rares.size() + branch.Commons.size()));
    uint16 project = 0;
    if (!rares.empty() && (frand(0.0f, 1.0f) < rareChance || (commons.empty() && solvedCommons.empty())))
        project = Acore::Containers::SelectRandomContainerElement(rares);
    else if (!commons.empty())
        project = Acore::Containers::SelectRandomContainerElement(commons);
    else if (!solvedCommons.empty())
        project = Acore::Containers::SelectRandomContainerElement(solvedCommons);

    if (!project)
        return;

    _projects[branch.Id] = project;
    SaveProject(branch.Id, project);
}

void Archaeology::SaveProject(uint16 branch, uint16 project) const
{
    CharacterDatabasePreparedStatement* stmt = CharacterDatabase.GetPreparedStatement(CHAR_REP_ARCHAEOLOGY_PROJECT);
    stmt->SetData(0, _player->GetGUID().GetCounter());
    stmt->SetData(1, branch);
    stmt->SetData(2, project);
    CharacterDatabase.Execute(stmt);
}

// Cataclysm's rules: up to the project's sockets of keystones, each standing in for 12 fragments
void Archaeology::Solve(uint16 projectId, uint32 keystones)
{
    if (!Active())
        return;

    ArchaeologyProject const* project = sArchaeologyMgr->GetProject(projectId);
    if (!project)
        return;

    auto active = _projects.find(project->Branch);
    if (active == _projects.end() || active->second != projectId || keystones > project->Keystones)
        return;

    ArchaeologyBranch const* branch = sArchaeologyMgr->GetBranch(project->Branch);
    if (keystones && !branch->KeystoneItem)
        return;

    uint32 const saved = keystones * ARCHAEOLOGY_KEYSTONE_FRAGMENTS;
    uint32 const fragments = project->Fragments > saved ? project->Fragments - saved : 0;
    if (_player->GetItemCount(branch->FragmentItem) < fragments || (keystones && _player->GetItemCount(branch->KeystoneItem) < keystones))
        return;

    // room for the artifact before anything is spent
    SpellInfo const* spellInfo = sSpellMgr->GetSpellInfo(project->Spell);
    for (SpellEffectInfo const& effect : spellInfo->Effects)
    {
        if (effect.Effect != SPELL_EFFECT_CREATE_ITEM || !effect.ItemType)
            continue;
        ItemPosCountVec dest;
        InventoryResult msg = _player->CanStoreNewItem(NULL_BAG, NULL_SLOT, dest, effect.ItemType, 1);
        if (msg != EQUIP_ERR_OK)
        {
            _player->SendEquipError(msg, nullptr, nullptr, effect.ItemType);
            return;
        }
    }

    if (_player->CastSpell(_player, project->Spell, true) != SPELL_CAST_OK)
        return;

    if (fragments)
        _player->DestroyItemCount(branch->FragmentItem, fragments, true);
    if (keystones)
        _player->DestroyItemCount(branch->KeystoneItem, keystones, true);

    Completed& entry = _completed[projectId];
    if (!entry.Count)
        entry.FirstTime = uint32(GameTime::GetGameTime().count());
    ++entry.Count;

    CharacterDatabasePreparedStatement* stmt = CharacterDatabase.GetPreparedStatement(CHAR_REP_ARCHAEOLOGY_COMPLETED);
    stmt->SetData(0, _player->GetGUID().GetCounter());
    stmt->SetData(1, projectId);
    stmt->SetData(2, entry.FirstTime);
    stmt->SetData(3, entry.Count);
    CharacterDatabase.Execute(stmt);

    WorldPacket data(SMSG_RESEARCH_COMPLETE, 12);
    data << uint32(projectId) << uint32(entry.FirstTime) << uint32(entry.Count);
    _player->SendDirectMessage(&data);

    _projects.erase(active);
    NewProject(*branch);
    SendState();
}

void Archaeology::SendState() const
{
    if (!_player->IsInWorld() || !sArchaeologyMgr->IsEnabled())
        return;

    std::array<uint16, ARCHAEOLOGY_PROJECT_SLOTS> projects{};
    for (auto const& [branch, project] : _projects)
        if (ArchaeologyBranch const* entry = sArchaeologyMgr->GetBranch(branch))
            projects[entry->Slot] = project;

    WorldPacket data(SMSG_RESEARCH_STATE, ARCHAEOLOGY_PROJECT_SLOTS * 2 + ARCHAEOLOGY_SITE_SLOTS * 3);
    for (uint16 project : projects)
        data << uint16(project);
    for (Slot const& slot : _slots)
        data << uint16(slot.Site);
    for (Slot const& slot : _slots)
        data << uint8(slot.Finds);
    _player->SendDirectMessage(&data);
}

void Archaeology::SendHistory() const
{
    WorldPacket data(SMSG_RESEARCH_SETUP_HISTORY, 4 + _completed.size() * 12);
    data << uint32(_completed.size());
    for (auto const& [project, entry] : _completed)
        data << uint32(project) << uint32(entry.FirstTime) << uint32(entry.Count);
    _player->SendDirectMessage(&data);
}

void WorldSession::HandleResearchSolveOpcode(WorldPacket& recvData)
{
    uint32 project, keystones;
    recvData >> project >> keystones;
    if (project <= std::numeric_limits<uint16>::max())
        _player->GetArchaeology().Solve(uint16(project), keystones);
}

void WorldSession::HandleRequestResearchHistoryOpcode(WorldPacket& /*recvData*/)
{
    _player->GetArchaeology().SendHistory();
}
