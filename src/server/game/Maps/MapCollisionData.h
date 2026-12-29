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

#ifndef MAP_COLLISION_DATA_H
#define MAP_COLLISION_DATA_H

#include "DynamicTree.h"
#include "MapTree.h"
#include "MMapMgr.h"
#include "IVMapMgr.h"
#include <memory>
#include <unordered_map>
#include <unordered_set>
#include <vector>

class Map;

namespace VMAP
{
    enum class ModelIgnoreFlags : uint32;
}

// Simple wrappers for vmap static & dynamic trees to enable clear separation of use for increased readability
class StaticVMapCollisionData
{
    friend class MapCollisionData;

public:
    StaticVMapCollisionData(uint32 mapId) : _mapId(mapId) {}

    bool isInLineOfSight(float x1, float y1, float z1, float x2, float y2, float z2, VMAP::ModelIgnoreFlags ignoreFlags) const;
    bool GetObjectHitPos(float x1, float y1, float z1, float x2, float y2, float z2, float& rx, float& ry, float& rz, float modifyDist) const;
    float getHeight(float x, float y, float z, float maxSearchDist) const;
    bool GetAreaAndLiquidData(float x, float y, float z, Optional<uint8> reqLiquidType, VMAP::AreaAndLiquidData& data) const;
protected:
    // _staticTree is a shared_ptr as it will point to a parent maps static tree (if exists) to save on memory
    std::shared_ptr<VMAP::StaticMapTree> _staticTree;
    uint32 _mapId;
};

class DynamicVMapCollisionData : public DynamicMapTree
{
public:
    bool GetObjectHitPos(uint32 phasemask, float x1, float y1, float z1, float x2, float y2, float z2, float& rx, float& ry, float& rz, float modifyDist) const;
};

class MMapData
{
    friend class MapCollisionData;

public:
    dtNavMesh const* GetNavMesh() const { return _navMesh.get(); }
    dtNavMeshQuery const* GetNavMeshQuery();

    // I-385: navmesh of a terrain-swap map (phase_definitions.terrainswapmap), tiles in this map's coords
    dtNavMesh const* GetSwapNavMesh(uint32 swapMapId) const;
    dtNavMeshQuery const* GetSwapNavMeshQuery(uint32 swapMapId);

protected:
    // _navMesh is a shared_ptr as it will point to a parent maps nav mesh (if exists) to save on memory
    std::shared_ptr<dtNavMesh> _navMesh;
    // navMeshQuery is not thread safe and needs its own instance per map
    MMAP::ManagedNavMeshQuery _navMeshQuery;
    std::unordered_map<uint32 /*packed tile*/, dtTileRef> _tileRefs; // Custom: idle grid unloading, see UnloadMMapTile

    struct SwapNavMesh
    {
        uint32 mapId;
        std::shared_ptr<dtNavMesh> navMesh;
        MMAP::ManagedNavMeshQuery navMeshQuery;
        std::unordered_map<uint32 /*packed tile*/, dtTileRef> tileRefs;
    };
    std::vector<SwapNavMesh> _swapNavMeshes; // I-385, base maps only
    bool _swapNavMeshesLoaded = false;        // loaded with the first tile, see LoadMMapTile
};

// Map collision data holders (dynamic&static vmap, mmaps)
class MapCollisionData
{
public:
    MapCollisionData(Map const& map, Map const* parentMap);
    ~MapCollisionData() = default;

    int LoadVMapTile(uint32 tileX, uint32 tileY);
    int LoadMMapTile(uint32 tileX, uint32 tileY);
    void UnloadMMapTile(uint32 tileX, uint32 tileY); // Custom: idle grid unloading
    void LoadSwapNavMeshes(); // I-385

    // Custom: F-152, the buildings of a terrain-swap map (vmaps/<swap>.vmtree) if it has this tile, else nullptr
    StaticVMapCollisionData const* GetSwapStaticTree(uint32 swapMapId, uint32 tileX, uint32 tileY) const;

    DynamicVMapCollisionData& GetDynamicTree() { return _dynamicVMapData; }
    DynamicVMapCollisionData const& GetDynamicTree() const { return _dynamicVMapData; }
    StaticVMapCollisionData& GetStaticTree() { return _staticVMapData; }
    StaticVMapCollisionData const& GetStaticTree() const { return _staticVMapData; }
    MMapData& GetMMapData() { return _mmapData; }
    MMapData const& GetMMapData() const { return _mmapData; }

    std::shared_ptr<VMAP::StaticMapTree> const GetStaticTreeSharedPtr() const { return _staticVMapData._staticTree; }
    std::shared_ptr<dtNavMesh> const GetMMapNavMeshSharedPtr() const { return _mmapData._navMesh; }

private:
    void LoadSwapVMapTile(uint32 tileX, uint32 tileY); // Custom: F-152

    struct SwapVMap
    {
        uint32 mapId;
        StaticVMapCollisionData data;
        std::unordered_set<uint32 /*packed tile*/> tiles;
    };
    std::vector<SwapVMap> _swapVMaps; // Custom: F-152, base maps only
    bool _swapVMapsLoaded = false;    // loaded with the first tile, as the swap navmeshes

    Map const& _map;
    bool _isBaseMap;

    DynamicVMapCollisionData _dynamicVMapData;
    StaticVMapCollisionData _staticVMapData;
    MMapData _mmapData;
};

#endif
