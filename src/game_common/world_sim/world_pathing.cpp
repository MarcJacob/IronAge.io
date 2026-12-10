// Pathfinding: SKELETON. The generalist pathfinder and the world's path store are stubs, to be written from scratch.

#include "game_common/match/world/world_pathing.h"
#include "core/memory.h"
#include "game_common/match/world/world.h"
#include "game_common/match/world/world_state.h"
#include "game_common/match/world/world_terrain.h"
#include "world_movement.h"

// Initializes the areas in the grid cell at the provided coordinates.
// Places the new areas in the provided memory, and sets the area id on the tile_areas collection.
// The areas array grows contiguously in mem, so nothing else may be allocated from it while this runs.
// Returns false if the area limit or the memory ran out.
static bool world_path_store_init_grid_cell_areas(const world_terrain& terrain, world_path_areas* areas, mem_arena& mem,
        ui16 grid_x, ui16 grid_y, path_area_id& next_area_id)
{
    enum FLOODFILL_TILE_STATE : ui8
    {
        UNEXPLORED,
        OPEN,
        CLOSED,
    } floodfillBuffer[16 * 16]; // Flags buffer for determining what tiles are open / remain to be evaluated
                                // for addition to area being built.

    for (ui16 tileY = 0; tileY < 16; tileY++)
    {
        for (ui16 tileX = 0; tileX < 16; tileX++)
        {
            world_location originTileLoc = { grid_x * 16 + tileX, grid_y * 16 + tileY };
            
            ui16 originRegionIndex, originTileIndex;
            world_get_tile(terrain, originTileLoc, originRegionIndex, originTileIndex);

            ui32 originTileWorldIndex = originRegionIndex * world_terrain::REGION_TILE_COUNT + originTileIndex;
            if (areas->tile_areas[originTileWorldIndex] != 0) continue;
            
            // Create new area starting on this tile.
            if (next_area_id == (path_area_id)~0) return false;
            path_area* newArea = mem.alloc<path_area>();
            if (newArea == nullptr) return false;
            areas->area_count++;

            areas->tile_areas[originTileWorldIndex] = next_area_id;
            newArea->type = terrain_is_land(terrain.regions[originRegionIndex].terrain_types[originTileIndex]) ?
                                        PATH_AREA_TYPE::LAND : PATH_AREA_TYPE::SEA;

            path_area_id areaID = next_area_id++;

            // Reinit floodfill buffer. Open origin tile.
            ia_memzero(floodfillBuffer, sizeof(floodfillBuffer));
            floodfillBuffer[tileY * 16 + tileX] = OPEN;

            // Begin flood-filling.
            ui16 openTileCount = 1;
            ui16 areaSize = 1;

            // Sum of the area's tile coordinates, for its average location.
            ui32 locationSumX = 0, locationSumY = 0;

            for (;openTileCount > 0;)
            {
                for (ui16 floodTileIndex = 0; floodTileIndex < 256; floodTileIndex++)
                {
                    if (floodfillBuffer[floodTileIndex] != OPEN) continue;

                    floodfillBuffer[floodTileIndex] = CLOSED;
                    openTileCount--;

                    world_location tileLoc = { grid_x * 16 + floodTileIndex % 16,
                            grid_y * 16 + floodTileIndex / 16 };

                    locationSumX += tileLoc.x;
                    locationSumY += tileLoc.y;

                    ui16 regionIndex, tileIndex;
                    world_get_tile(terrain, tileLoc, regionIndex, tileIndex);

                    ui32 tileWorldIndex = regionIndex * world_terrain::REGION_TILE_COUNT + tileIndex;

                    const TERRAIN_TILE_TYPE& tileTerrainType = terrain.regions[regionIndex].terrain_types[tileIndex];
                    // We assume the path grid to be aligned with regions, meaning we can assume region index
                    // is the same, and that neighbours can be found directly with region size arithmetic.

                    // WEST
                    if (tileLoc.x > grid_x * 16
                            && floodfillBuffer[floodTileIndex - 1] == UNEXPLORED)
                    {
                        const TERRAIN_TILE_TYPE& neighbourTerrainType = terrain.regions[regionIndex].terrain_types[tileIndex - 1];

                        if (terrain_is_land(tileTerrainType) == terrain_is_land(neighbourTerrainType))
                        {
                            floodfillBuffer[floodTileIndex - 1] = OPEN;
                            openTileCount++;
                            areaSize++;

                            ui32 neighbourWorldIndex = tileWorldIndex - 1;
                            areas->tile_areas[neighbourWorldIndex] = areas->tile_areas[tileWorldIndex];
                        }
                        else
                        {
                            floodfillBuffer[floodTileIndex - 1] = CLOSED;
                        }
                    }
                    // EAST
                    if (tileLoc.x < grid_x * 16 + 15
                            && floodfillBuffer[floodTileIndex + 1] == UNEXPLORED)
                    {
                        const TERRAIN_TILE_TYPE& neighbourTerrainType = terrain.regions[regionIndex].terrain_types[tileIndex + 1];

                        if (terrain_is_land(tileTerrainType) == terrain_is_land(neighbourTerrainType))
                        {
                            floodfillBuffer[floodTileIndex + 1] = OPEN;
                            openTileCount++;
                            areaSize++;

                            ui32 neighbourWorldIndex = tileWorldIndex + 1;
                            areas->tile_areas[neighbourWorldIndex] = areas->tile_areas[tileWorldIndex];
                        }
                        else
                        {
                            floodfillBuffer[floodTileIndex + 1] = CLOSED;
                        }
                    }
                    // SOUTH
                    if (tileLoc.y > grid_y * 16
                            && floodfillBuffer[floodTileIndex - 16] == UNEXPLORED)
                    {
                        const TERRAIN_TILE_TYPE& neighbourTerrainType = 
                            terrain.regions[regionIndex].terrain_types[tileIndex - world_terrain::REGION_SIZE];

                        if (terrain_is_land(tileTerrainType) == terrain_is_land(neighbourTerrainType))
                        {
                            floodfillBuffer[floodTileIndex - 16] = OPEN;
                            openTileCount++;
                            areaSize++;

                            ui32 neighbourWorldIndex = tileWorldIndex - world_terrain::REGION_SIZE;
                            areas->tile_areas[neighbourWorldIndex] = areas->tile_areas[tileWorldIndex];
                        }
                        else
                        {
                            floodfillBuffer[floodTileIndex - 16] = CLOSED;
                        }
                    }
                    // NORTH
                    if (tileLoc.y < grid_y * 16 + 15
                            && floodfillBuffer[floodTileIndex + 16] == UNEXPLORED)
                    {
                        const TERRAIN_TILE_TYPE& neighbourTerrainType = 
                            terrain.regions[regionIndex].terrain_types[tileIndex + world_terrain::REGION_SIZE];

                        if (terrain_is_land(tileTerrainType) == terrain_is_land(neighbourTerrainType))
                        {
                            floodfillBuffer[floodTileIndex + 16] = OPEN;
                            openTileCount++;
                            areaSize++;

                            ui32 neighbourWorldIndex = tileWorldIndex + world_terrain::REGION_SIZE;
                            areas->tile_areas[neighbourWorldIndex] = areas->tile_areas[tileWorldIndex];
                        }
                        else
                        {
                            floodfillBuffer[floodTileIndex + 16] = CLOSED;
                        }
                    }
                }
            }

            // Compute average location of this area.
            areas->areas[areaID].center_location = { (ui16)(locationSumX / areaSize), (ui16)(locationSumY / areaSize) };

            LOGF(LOG_NORMAL, "New path area created:%d. Grid %d, %d, Size = %d", next_area_id - 1, grid_x, grid_y, areaSize);
        }
    }

    return true;
}

// Initializes area-to-area connections across cell boundaries
// Places the new connections in the provided memory.
static void world_path_store_init_grid_cell_area_connections(const world_terrain& terrain, world_path_areas& areas, mem_arena& mem, ui16 grid_x, ui16 grid_y)
{
    // Entry in each edge list.
    // Contains the world location of the concerned tile, its own area id and the neighbouring area ID in the linked cell.
    // Each entry is checked for reachability and participates in creating area connections.
    struct cell_edge_tile
    {
        world_location tile_location;
        path_area_id area_id;
        path_area_id neighbour_area_id;
        bool accessible; // Are the tiles cross-accessible ? IE, both land or sea.
    };


    world_location grid_loc { grid_x * 16, grid_y * 16 };

    // Construct each edge list.
    cell_edge_tile edgeTiles[65] = {}; // Last entry stays zeroed: sentinel closing any run still open.

    cell_edge_tile *northEdge = edgeTiles, *eastEdge = edgeTiles + 16,
                   *southEdge = edgeTiles + 32, *westEdge = edgeTiles + 48;

    // North
    if (grid_y < (terrain.size_tiles.y / 16 - 1))
    for (ui8 i = 0; i < 16; i++)
    {
        northEdge[i].tile_location = grid_loc + world_location { i, 15 };

        ui16 regionIndex, tileIndex;
        world_get_tile(terrain, northEdge[i].tile_location, regionIndex, tileIndex);

        ui16 neighbourRegionIndex, neighbourTileIndex;
        world_get_tile(terrain, northEdge[i].tile_location + world_location {0, 1}, neighbourRegionIndex, neighbourTileIndex);

        northEdge[i].area_id = areas.tile_areas[regionIndex * world_terrain::REGION_TILE_COUNT + tileIndex];
        northEdge[i].neighbour_area_id = areas.tile_areas[neighbourRegionIndex * world_terrain::REGION_TILE_COUNT + neighbourTileIndex];

        northEdge[i].accessible = areas.areas[northEdge[i].area_id].type == areas.areas[northEdge[i].neighbour_area_id].type;
    }

    // South
    if (grid_y > 0)
    for (ui8 i = 0; i < 16; i++)
    {
        southEdge[i].tile_location = grid_loc + world_location { i, 0 };

        ui16 regionIndex, tileIndex;
        world_get_tile(terrain, southEdge[i].tile_location, regionIndex, tileIndex);

        ui16 neighbourRegionIndex, neighbourTileIndex;
        world_get_tile(terrain, southEdge[i].tile_location - world_location {0, 1}, neighbourRegionIndex, neighbourTileIndex);

        southEdge[i].area_id = areas.tile_areas[regionIndex * world_terrain::REGION_TILE_COUNT + tileIndex];
        southEdge[i].neighbour_area_id = areas.tile_areas[neighbourRegionIndex * world_terrain::REGION_TILE_COUNT + neighbourTileIndex];

        southEdge[i].accessible = areas.areas[southEdge[i].area_id].type == areas.areas[southEdge[i].neighbour_area_id].type;
    }

    // East
    if (grid_x < (terrain.size_tiles.x / 16 - 1))
    for (ui8 i = 0; i < 16; i++)
    {
        eastEdge[i].tile_location = grid_loc + world_location { 15, i };

        ui16 regionIndex, tileIndex;
        world_get_tile(terrain, eastEdge[i].tile_location, regionIndex, tileIndex);

        ui16 neighbourRegionIndex, neighbourTileIndex;
        world_get_tile(terrain, eastEdge[i].tile_location + world_location { 1, 0 }, neighbourRegionIndex, neighbourTileIndex);

        eastEdge[i].area_id = areas.tile_areas[regionIndex * world_terrain::REGION_TILE_COUNT + tileIndex];
        eastEdge[i].neighbour_area_id = areas.tile_areas[neighbourRegionIndex * world_terrain::REGION_TILE_COUNT + neighbourTileIndex];

        eastEdge[i].accessible = areas.areas[eastEdge[i].area_id].type == areas.areas[eastEdge[i].neighbour_area_id].type;
    }

    // West
    if (grid_x > 0)
    for (ui8 i = 0; i < 16; i++)
    {
        westEdge[i].tile_location = grid_loc + world_location { 0, i };

        ui16 regionIndex, tileIndex;
        world_get_tile(terrain, westEdge[i].tile_location, regionIndex, tileIndex);

        ui16 neighbourRegionIndex, neighbourTileIndex;
        world_get_tile(terrain, westEdge[i].tile_location - world_location { 1, 0 }, neighbourRegionIndex, neighbourTileIndex);

        westEdge[i].area_id = areas.tile_areas[regionIndex * world_terrain::REGION_TILE_COUNT + tileIndex];
        westEdge[i].neighbour_area_id = areas.tile_areas[neighbourRegionIndex * world_terrain::REGION_TILE_COUNT + neighbourTileIndex];

        westEdge[i].accessible = areas.areas[westEdge[i].area_id].type == areas.areas[westEdge[i].neighbour_area_id].type;
    }

    // Process each lists into a series of connections, area by area, in ID order.

    path_area_id previousAreaID = 0;

    for (;;)
    {
        // Pick the lowest area ID on the edges that hasn't been processed yet.
        path_area_id originAreaID = 0;
        for (ui8 edgeTileIndex = 0; edgeTileIndex < 64; edgeTileIndex++)
        {
            path_area_id areaID = edgeTiles[edgeTileIndex].area_id;
            if (areaID > previousAreaID && (originAreaID == 0 || areaID < originAreaID))
            {
                originAreaID = areaID;
            }
        }

        // If no area could be picked, then we're done.
        if (originAreaID == 0) break;
        previousAreaID = originAreaID;

        areas.areas[originAreaID].connection_count = 0;

        ui8 connectionTileCount = 0;
        path_area_id destAreaID = 0;
        world_location portalLoc = {};
        for (ui8 edgeTileIndex = 0; edgeTileIndex < 65; edgeTileIndex++)
        {
            if (edgeTiles[edgeTileIndex].area_id != originAreaID
                    || edgeTiles[edgeTileIndex].neighbour_area_id != destAreaID
                    || !edgeTiles[edgeTileIndex].accessible)
            {
                // Wrong / non-existent area, or destination changed / is of wrong type. Create new connnection for current area if applicable.
                if (connectionTileCount > 0)
                {
                    // Alloc new connection from the passed memory.
                    path_area_connection* newConnection = mem.alloc<path_area_connection>();
                    ASSERT(newConnection);

                    newConnection->dest_area = destAreaID;
                    newConnection->portal_tile = portalLoc;
                    newConnection->travel_cost = 0;

                    connectionTileCount = 0;

                    // Increase total & per-area connection count.
                    if (areas.areas[originAreaID].connection_count == 0)
                        areas.areas[originAreaID].connections = newConnection;
                    areas.connection_count++;
                    areas.areas[originAreaID].connection_count++;
                }

                // Update destination area of new connection to be *potentially* built to new neighbour area.
                destAreaID = edgeTiles[edgeTileIndex].neighbour_area_id;
            }

            // Increase length / tile count of connection being built if edge is accessible.
            if (originAreaID == edgeTiles[edgeTileIndex].area_id 
                    && edgeTiles[edgeTileIndex].accessible)
            {
                // The portal is the first tile of the run, on this area's side.
                if (connectionTileCount == 0) portalLoc = edgeTiles[edgeTileIndex].tile_location;
                connectionTileCount++;
            }
        }
    }

    // Global connections buffer + per-area connections bookkeeping is done.
}

// Returns the average travel cost from every tile of the target's area to the target tile, without leaving the area.
// A step costs the move cost of the tile left, so the result is in the same units as a sum of tile move costs.
static ui16 world_path_store_average_cost_to_tile(const world_terrain& terrain, const world_path_areas& areas, world_location target)
{
    // Areas are contained in a grid cell, itself contained in a region.
    const world_location cellOrigin = { (ui16)(target.x / 16 * 16), (ui16)(target.y / 16 * 16) };
    const ui16 targetTile = (ui16)((target.y - cellOrigin.y) * 16 + (target.x - cellOrigin.x));

    ui16 regionIndex, originTileIndex;
    world_get_tile(terrain, cellOrigin, regionIndex, originTileIndex);
    const ui32 regionFirstTile = regionIndex * world_terrain::REGION_TILE_COUNT;

    ui16 targetRegionIndex, targetTileIndex;
    world_get_tile(terrain, target, targetRegionIndex, targetTileIndex);
    const path_area_id areaID = areas.tile_areas[regionFirstTile + targetTileIndex];

    ui8 moveCost[256]; // 0 = not part of the area.
    ui16 distance[256];
    bool open[256] = {};

    for (ui16 tile = 0; tile < 256; tile++)
    {
        const ui16 tileIndex = (ui16)(originTileIndex + (tile / 16) * world_terrain::REGION_SIZE + tile % 16);
        moveCost[tile] = areas.tile_areas[regionFirstTile + tileIndex] == areaID ?
                world_tile_move_cost(terrain, regionIndex, tileIndex, {}) : 0;
        distance[tile] = 0xFFFF;
    }

    // Spread outwards from the target. A tile is re-opened whenever a shorter way to it is found.
    distance[targetTile] = 0;
    open[targetTile] = true;
    ui16 openCount = 1;

    while (openCount > 0)
    {
        for (ui16 tile = 0; tile < 256; tile++)
        {
            if (!open[tile]) continue;

            open[tile] = false;
            openCount--;

            // Orthogonal neighbours only, as movement is orthogonal.
            for (ui8 neighbourIndex = 0; neighbourIndex < 4; neighbourIndex++)
            {
                const i32 x = tile % 16 + NEIGHBOUR_OFFSETS_ORTHOGONAL[neighbourIndex].x;
                const i32 y = tile / 16 + NEIGHBOUR_OFFSETS_ORTHOGONAL[neighbourIndex].y;
                if (x < 0 || x > 15 || y < 0 || y > 15) continue;

                const ui16 neighbour = (ui16)(y * 16 + x);
                if (moveCost[neighbour] == 0) continue;

                // Travel goes neighbour -> tile, so the neighbour is the tile being left.
                const ui16 newDistance = (ui16)(distance[tile] + moveCost[neighbour]);
                if (newDistance >= distance[neighbour]) continue;

                distance[neighbour] = newDistance;
                if (!open[neighbour])
                {
                    open[neighbour] = true;
                    openCount++;
                }
            }
        }
    }

    ui32 distanceSum = 0;
    ui32 tileCount = 0;
    for (ui16 tile = 0; tile < 256; tile++)
    {
        if (distance[tile] == 0xFFFF) continue;

        distanceSum += distance[tile];
        tileCount++;
    }

    return (ui16)(distanceSum / tileCount); // The target itself always counts.
}

// Updates the cost estimate for travelling between areas in the world.
// Runs a full scan through. @TODO(Marc): Batch ?
// A connection's cost is the average travel cost from the tiles of its origin area to its portal tile.
static void world_path_store_update_connection_costs(const world_terrain& terrain, world_path_areas& areas)
{
    for (ui32 areaID = 1; areaID < areas.area_count; areaID++)
    {
        const path_area& area = areas.areas[areaID];
        for (ui32 i = 0; i < area.connection_count; i++)
        {
            path_area_connection& connection = *(area.connections + i);
            connection.travel_cost = world_path_store_average_cost_to_tile(terrain, areas, connection.portal_tile);
        }
    }
}

// Gives every area the ID of its global component ("continent" or "sea"): areas share one if connections link them.
// Component IDs start at 1. Uses scratch for the flood fill stack. Returns false if it doesn't fit.
static bool world_path_store_init_components(world_path_areas& areas, mem_arena& scratch)
{
    // Each area is pushed at most once, so area_count entries are enough.
    path_area_id* stack = scratch.alloc<path_area_id>(areas.area_count, false);
    if (stack == nullptr) return false;

    path_area_id componentCount = 0;
    for (ui32 startAreaID = 1; startAreaID < areas.area_count; startAreaID++)
    {
        if (areas.areas[startAreaID].component != 0) continue;

        // Not reached by any previous fill: new component.
        componentCount++;
        areas.areas[startAreaID].component = componentCount;
        stack[0] = (path_area_id)startAreaID;
        ui32 stackSize = 1;

        while (stackSize > 0)
        {
            const path_area& area = areas.areas[stack[--stackSize]];
            for (ui32 i = 0; i < area.connection_count; i++)
            {
                const path_area_id destID = (area.connections + i)->dest_area;
                if (areas.areas[destID].component != 0) continue;

                // Assigned on push, so that it can't be pushed twice.
                areas.areas[destID].component = componentCount;
                stack[stackSize++] = destID;
            }
        }
    }

    LOGF(LOG_NORMAL, "Created %d path components.",componentCount);

    scratch.clear();
    return true;
}

world_path_store* world_path_store_init(const world_terrain& terrain, mem_arena& memory)
{
    world_path_store* store = memory.alloc<world_path_store>();
    if (store == nullptr) return nullptr;

    // Allocate search scratch buffer.
    if (memory.mem_size - memory.allocated_count < WORLD_PATH_STORE_SCRATCH_SIZE) return nullptr;
    store->search_scratch = mem_arena_create_sub(memory, WORLD_PATH_STORE_SCRATCH_SIZE);

    static constexpr ui64 STORAGE_SIZE = MiB(4);
    if (memory.mem_size - memory.allocated_count < STORAGE_SIZE) return nullptr;

    // @TODO(Marc): Pre-calc required memory for storage and allocate exactly as needed.
    // For now we just allocate one size that we consider as "as much as we could possibly need".
    store->storage = mem_arena_create_sub(memory, STORAGE_SIZE);

    store->areas = store->storage.alloc<world_path_areas>();
    if (store->areas == nullptr) return nullptr;

    store->stored_path.points = store->storage.alloc<world_location>(world_path_store::STORED_POINT_CAPACITY);
    if (store->stored_path.points == nullptr) return nullptr;

    // Build path areas, connections and determine start high-level costs.
    const ui8 GRID_SIZE_MULT = (world_terrain::REGION_SIZE / 16);
    vec2<ui16> pathGridDims = {
        terrain.size_regions.x * GRID_SIZE_MULT,
        terrain.size_regions.y * GRID_SIZE_MULT
    };

    // Each grid cell covers 16 x 16 tiles.
    // For each tile, scan for an existing local component the tile could be part of.
    // If there are none, create a new one by picking the next component ID.

    path_area_id nextAreaID = 1; // Begin area IDs at 1 since 0 means none / invalid.

    // Alloc area data.
    store->areas->tile_areas = store->storage.alloc<path_area_id>(terrain.size_tiles.x * terrain.size_tiles.y);
    ASSERT(store->areas->tile_areas != nullptr);

    // The areas array grows in storage during the areas pass, so it must be the only thing allocated meanwhile.
    // Slot 0 is the reserved "none" area.
    store->areas->areas = store->storage.alloc<path_area>();
    ASSERT(store->areas->areas != nullptr);
    store->areas->area_count = 1;

    ui32 worldTileCount = terrain.size_tiles.x * terrain.size_tiles.y;
    ia_memzero(store->areas->tile_areas, worldTileCount * sizeof(path_area_id));

    for (ui16 gridX = 0; gridX < pathGridDims.x; gridX++)
    {
        for (ui16 gridY = 0; gridY < pathGridDims.y; gridY++)
        {
            if (!world_path_store_init_grid_cell_areas(terrain, store->areas, store->storage,
                    gridX, gridY, nextAreaID)) return nullptr;
        }
    }

    LOGF(LOG_NORMAL, "Created %d path areas.",nextAreaID - 1);

    // Connections are stored contiguously from the current tip of the storage arena. Nothing else may be allocated
    // in it until the connections pass is done.
    store->areas->connections = (path_area_connection*)mem_arena_get_next_alloc(store->storage);

    for (ui16 gridX = 0; gridX < pathGridDims.x; gridX++)
    {
        for (ui16 gridY = 0; gridY < pathGridDims.y; gridY++)
        {
            world_path_store_init_grid_cell_area_connections(terrain, *store->areas, store->storage, 
                    gridX, gridY);
        }
    }

    world_path_store_update_connection_costs(terrain, *store->areas);

    if (!world_path_store_init_components(*store->areas, store->search_scratch)) return nullptr;

    return store;
}


bool world_path_reachable(const match_world_state& world, world_location from, world_location to)
{
    const world_path_areas& areas = *world.path_store->areas;

    ui16 fromRegionIndex, fromTileIndex;
    world_get_tile(*world.terrain, from, fromRegionIndex, fromTileIndex);

    ui16 toRegionIndex, toTileIndex;
    world_get_tile(*world.terrain, to, toRegionIndex, toTileIndex);

    const path_area_id fromAreaID = areas.tile_areas[fromRegionIndex * world_terrain::REGION_TILE_COUNT + fromTileIndex];
    const path_area_id toAreaID = areas.tile_areas[toRegionIndex * world_terrain::REGION_TILE_COUNT + toTileIndex];

    return areas.areas[fromAreaID].component == areas.areas[toAreaID].component;
}

world_path_store::path_handle world_path_store_get_path(match_world_state& world, const path_params& parameters)
{
    // @TODO(Marc): Lookup path in cache that fits the passed parameters.
    // If no path exists, get a new one.

    world_path_store& pathStore = *world.path_store;

    // @TEMP(Marc): The new path replaces the stored one.
    pathStore.stored_path.point_count = world_path_store::STORED_POINT_CAPACITY;
    world_path_find(world, parameters, pathStore.search_scratch, pathStore.stored_path);
    pathStore.search_scratch.clear();

    if (pathStore.stored_path.point_count == 0)
    {
        pathStore.stored_handle = INVALID_PATH_HANDLE;
        return INVALID_PATH_HANDLE;
    }

    pathStore.stored_params = parameters;

    // Hash the request into the handle's key, so that handles of replaced paths are very unlikely to match.
    ui32 hash = (ui32)world.age;
    hash = hash * 31 + parameters.start.x;
    hash = hash * 31 + parameters.start.y;
    hash = hash * 31 + parameters.end.x;
    hash = hash * 31 + parameters.end.y;
    hash = hash * 31 + parameters.mode;

    world_path_store::path_handle handle = {};
    handle.key = (ui16)((hash * 2654435761u) >> 16); // Multiplicative hashing: the high bits are the well mixed ones.
    if (handle.key == 0) handle.key = 1; // The whole handle must not be 0.

    pathStore.stored_handle = handle;
    return handle;
}

bool world_path_store_move_entity(match_world_state& world, world_location& location, world_entity_movement& entity_movement)
{
    // On the destination tile, only the walk to its center is left, which needs no path.
    if (location == entity_movement.destination)
    {
        if (entity_movement.fractional_loc.x == 0 && entity_movement.fractional_loc.y == 0) return false;

        return world_entity_step_towards(world, entity_movement, location, location, path_params{});
    }

    const world_path_store& pathStore = *world.path_store;

    world_path_store::path_handle handle = {};
    handle.value = entity_movement.path_handle;
    if (!pathStore.is_valid_handle(handle)) return false;

    // Find the segment of the path closest to the entity, and head to its end. Ties go to the later segment, so
    // that an entity on a turning point moves on to the next one.
    // Positions are in thousandths of a tile.
    // @TODO(Marc): Searching the whole path on every move isn't ideal. Entity movement structures should probably
    // cache which point of the path they're on.
    const i64 posX = (i64)location.x * 1000 + entity_movement.fractional_loc.x;
    const i64 posY = (i64)location.y * 1000 + entity_movement.fractional_loc.y;

    world_location segmentStart = pathStore.stored_params.start;
    world_location target = pathStore.stored_path.points[0];
    i64 closestDistSquared = -1;
    for (ui16 pointIndex = 0; pointIndex < pathStore.stored_path.point_count; pointIndex++)
    {
        const world_location segmentEnd = pathStore.stored_path.points[pointIndex];

        const i64 segmentX = ((i64)segmentEnd.x - segmentStart.x) * 1000;
        const i64 segmentY = ((i64)segmentEnd.y - segmentStart.y) * 1000;
        const i64 toPosX = posX - (i64)segmentStart.x * 1000;
        const i64 toPosY = posY - (i64)segmentStart.y * 1000;

        // Closest point of the segment: projection of the position on it, kept between its two ends.
        const i64 lengthSquared = segmentX * segmentX + segmentY * segmentY;
        const i64 projection = ia_clamped(toPosX * segmentX + toPosY * segmentY, (i64)0, lengthSquared);

        i64 distX = toPosX;
        i64 distY = toPosY;
        if (lengthSquared > 0)
        {
            distX -= segmentX * projection / lengthSquared;
            distY -= segmentY * projection / lengthSquared;
        }

        const i64 distSquared = distX * distX + distY * distY;
        if (closestDistSquared < 0 || distSquared <= closestDistSquared)
        {
            closestDistSquared = distSquared;
            target = segmentEnd;
        }

        segmentStart = segmentEnd;
    }

    return world_entity_step_towards(world, entity_movement, location, target, pathStore.stored_params);
}

world_location world_path_store_next_tile(match_world_state& world, world_path_store::path_handle path_handle, world_location location, world_location destination)
{
    const world_path_store& pathStore = *world.path_store;
    if (location == destination || !pathStore.is_valid_handle(path_handle)) return location;

    // @TEMP(Marc): Returns the end of the segment closest to the location, ties going to the later segment. Only
    // the next tile while path points are neighbouring tiles: with longer segments this must instead walk the
    // tiles crossed by the segment's line.
    world_location segmentStart = pathStore.stored_params.start;
    world_location target = pathStore.stored_path.points[0];
    i64 closestDistSquared = -1;
    for (ui16 pointIndex = 0; pointIndex < pathStore.stored_path.point_count; pointIndex++)
    {
        const world_location segmentEnd = pathStore.stored_path.points[pointIndex];

        const i64 segmentX = (i64)segmentEnd.x - segmentStart.x;
        const i64 segmentY = (i64)segmentEnd.y - segmentStart.y;
        const i64 toPosX = (i64)location.x - segmentStart.x;
        const i64 toPosY = (i64)location.y - segmentStart.y;

        // Closest point of the segment: projection of the location on it, kept between its two ends.
        // Distances are in thousandths of a tile to keep precision.
        const i64 lengthSquared = segmentX * segmentX + segmentY * segmentY;
        const i64 projection = ia_clamped(toPosX * segmentX + toPosY * segmentY, (i64)0, lengthSquared);

        i64 distX = toPosX * 1000;
        i64 distY = toPosY * 1000;
        if (lengthSquared > 0)
        {
            distX -= segmentX * 1000 * projection / lengthSquared;
            distY -= segmentY * 1000 * projection / lengthSquared;
        }

        const i64 distSquared = distX * distX + distY * distY;
        if (closestDistSquared < 0 || distSquared <= closestDistSquared)
        {
            closestDistSquared = distSquared;
            target = segmentEnd;
        }

        segmentStart = segmentEnd;
    }

    return target;
}

// PATH FINDING IMPLEMENTATION

struct path_find_high_level
{
    enum NODE_STATE { NONE, OPEN, CLOSED };
    struct node
    {
        NODE_STATE state; // State of this node. Open = evaluate / open neighbours that are in None / Open state and Closed state if cost is lower. 
        path_area_id area_id; // Area this node corresponds to.
                              // @TODO(Marc): Add specific connection to use as well.

        ui32 path_cost; // Total accumulate traversal cost when reaching this node.
        ui32 heuristic_cost; // Individual heuristic cost of this node based on distance to destination.
        node* origin; // Node cost was calculated from. When search is complete, destination node links to start node, at least indirectly.
    };

    // Tile move cost the heuristic assumes, to bring distances to the same units as connection costs.
    // Between road (2) and plains (5): lower explores more but favours roads, higher is faster.
    static constexpr ui16 HEURISTIC_TILE_COST = 3;

    path_area_id dest_area; // Destination area we want to reach.
    node* dest_node; // Node of the destination area. Set as soon as it is reached, stays null if the search fails.

    node* nodes_buff; // Contains all nodes that were ever opened. First node = start node.
    ui16 nodes_buff_size;
    ui16 node_count;

    node* get_node_for_area(path_area_id area)
    {
        for (ui16 nodeIndex = 0; nodeIndex < node_count; nodeIndex++)
        {
            if (nodes_buff[nodeIndex].area_id == area)
                return nodes_buff + nodeIndex;
        }

        return nullptr;
    }

    // Opens node corresponding to the given area.
    // Takes in the origin node and the cost of the connection used to reach the new node.
    // Returns the node.
    node* try_open_node(const world_path_areas& areas, path_area_id area, node* origin, ui16 connection_cost)
    {
        // Check for existing node for this area, or create a new one in the buffer.
        // Then compute cost given origin. If the node has an existing cost, only re-open it if new cost is lower.
        node* areaNode = get_node_for_area(area);
        if (areaNode == nullptr)
        {
            // New node.
            ASSERT(node_count < nodes_buff_size);
            areaNode = nodes_buff + node_count;
            node_count++;

            *areaNode = {};
            areaNode->area_id = area;

            // Calculate heuristic cost.
            vec2i toDest = (vec2i)areas.areas[dest_area].center_location
                - (vec2i)areas.areas[area].center_location;

            // Manhattan distance, as movement is orthogonal.
            areaNode->heuristic_cost = (ia_abs(toDest.x) + ia_abs(toDest.y)) * HEURISTIC_TILE_COST;
        }

        ui32 newPathCost = 0;
        if (origin != nullptr)
        {
            newPathCost = origin->path_cost + connection_cost;
        }

        // Open on first visit, or re-open if this way is cheaper.
        if (areaNode->state == NONE
                || newPathCost < areaNode->path_cost)
        {
            areaNode->origin = origin;
            areaNode->path_cost = newPathCost;

            areaNode->state = OPEN;
        }

        if (area == dest_area) dest_node = areaNode;

        return areaNode;
    }

    void process_open_node(const world_path_areas& areas, node* open_node)
    {
        ASSERT(open_node != nullptr);
        
        // Open neighbouring area nodes unless they are closed and have a cost we couldn't beat.
        // Opening each neighbour involves calculating their base cost (distance to destination) 
        // + the cost of the connection linking to them.

        const path_area& area = areas.areas[open_node->area_id];
        for (ui8 connectionIndex = 0; connectionIndex < area.connection_count; connectionIndex++)
        {
            const path_area_connection& connection = area.connections[connectionIndex];
            if (open_node->origin != nullptr && connection.dest_area == open_node->origin->area_id) continue;

            node* neighbourNode = try_open_node(areas, connection.dest_area, open_node, connection.travel_cost);
            ASSERT(neighbourNode != nullptr);

            if (neighbourNode->area_id == dest_area)
            {
                // We've found a path to the destination area !
                // End the process now. The last open node in the buffer is the destination.
                break;
            }
        }

        open_node->state = CLOSED;
    }
};

// Low level path search structure, taking a chain of high-level nodes as input, and outputting the tile-by-tile path
// leading from start location to either destination or portal tile to last provided area.
struct path_find_low_level
{
    enum NODE_STATE { NONE, OPEN, CLOSED };
    struct node
    {
        NODE_STATE state;
        world_location location;
        path_area_id area_id;

        node* origin;
        ui32 path_cost;
        ui32 heuristic_cost;
    };

    path_params path_params;

    // Buffered high level nodes we're pathing through. Search ends at destination if located in the last area,
    // or at the portal tile between the penultimate and last area / high level node.
    // @TODO(Marc): Could probably be sped up if instead of storing high level node pointers we just stored
    // area ids, since the low level pathfinding is basically just a bounded path finding system limited to
    // the provided areas.
    static constexpr ui8 HIGH_LEVEL_NODE_MAX_COUNT = 8;
    path_find_high_level::node* high_level_nodes[HIGH_LEVEL_NODE_MAX_COUNT];
    ui8 high_level_node_count;

    ui8 area_index; // Index of "search base" area in the high_level_nodes collection. Unused until the search has
                    // a moving window: for now all the areas are searched at once.

    world_location search_target; // Location we're currently trying to reach: the path destination for now.

    static constexpr ui16 MAX_NODE_COUNT = HIGH_LEVEL_NODE_MAX_COUNT * 16 * 16;
    node* nodes_buff; // MAX_NODE_COUNT nodes, zeroed, allocated by whoever sets up the search.

    node* end_node; // Set to node corresponding to dest_location when search is done.

    // Move cost of the tile at the given location for the path parameters. 0 means it can't be walked on.
    ui8 get_tile_move_cost(const match_world_state& world, i32 x, i32 y) const
    {
        ui16 regionIndex, tileIndex;
        world_get_tile(*world.terrain, { (ui16)x, (ui16)y }, regionIndex, tileIndex);

        return world_tile_move_cost(*world.terrain, regionIndex, tileIndex, path_params);
    }

    // Estimated cost of travelling from the given location to the search target, in the weighted units of the
    // path costs (an orthogonal step costs TRAVEL_DIST_WEIGHT_ORTHOGONAL * the move cost of the tile).
    // Straight line distance, which is what an entity moving at sub-tile precision would travel. Scaled by the
    // lowest tile move cost so it never overestimates. The scale goes inside the square root to keep the precision
    // of the integer square root (which rounds down) to a fraction of a tile.
    ui32 get_heuristic_cost(const world_location location) const
    {
        constexpr ui64 SCALE = TRAVEL_DIST_WEIGHT_ORTHOGONAL * ROAD_TRAVEL_COST;

        const i64 distX = (i64)search_target.x - (i64)location.x;
        const i64 distY = (i64)search_target.y - (i64)location.y;

        // A diagonal step of weight 7 covers 1.414 tiles, so 4.95 per tile against 5 for an orthogonal one:
        // scaled down by 2% so that the estimate stays under the cost of the cheapest path.
        return ia_sqrt_i((ui64)(distX * distX + distY * distY) * SCALE * SCALE) * 98 / 100;
    }

    // Returns the index of the area in the areas being pathed through, or -1 if it is not one of them.
    i32 get_corridor_index(path_area_id area_id) const
    {
        for (ui8 index = 0; index < high_level_node_count; index++)
        {
            if (high_level_nodes[index]->area_id == area_id) return index;
        }

        return -1;
    }

    // Sets the location the search is trying to reach, then recomputes the heuristic cost of existing nodes for it.
    // @TODO(Marc): With a moving window, this will be the portal tile leading from the next area to the one after
    // it, or the search destination if there is no area after the next one. Called whenever the search area changes.
    void update_search_target(const match_world_state& world)
    {
        search_target = path_params.end;

        for (ui16 node_index = 0; node_index < MAX_NODE_COUNT; node_index++)
        {
            if (nodes_buff[node_index].state == NONE) continue;

            nodes_buff[node_index].heuristic_cost = get_heuristic_cost(nodes_buff[node_index].location);
        }
    }

    // Finds / creates and opens the node corresponding to the location, which is located in the corridor area
    // with the given index (see get_corridor_index). If it has not been opened yet or has a path cost higher than
    // path_cost, it is (re)opened with the provided origin / cost.
    node* try_open_node(world_location node_location, ui8 corridor_index, node* origin, ui32 path_cost)
    {
        // Each node has its own slot: one block of 16 x 16 nodes per corridor area, since an area is contained in a
        // grid cell, then the position of the tile inside of that cell.
        node* open_node = nodes_buff + corridor_index * 16 * 16 + (node_location.y % 16) * 16 + node_location.x % 16;
        if (open_node->state == NONE)
        {
            // Slots start zeroed, so only the new node's own values need to be set.
            open_node->location = node_location;
            open_node->area_id = high_level_nodes[corridor_index]->area_id;

            // Calculate heuristic cost.
            open_node->heuristic_cost = get_heuristic_cost(node_location);
        }

        // Open on first visit, or re-open if this way is cheaper.
        if (open_node->state == NONE
                || open_node->path_cost > path_cost)
        {
            open_node->origin = origin;
            open_node->path_cost = path_cost;

            open_node->state = OPEN;
        }

        return open_node;
    }

    void process_open_node(const match_world_state& world, node* open_node)
    {
        // Attempt to open all neighbouring nodes, within any of the areas being pathed through.
        // @TODO(Marc): Moving window: when this node is located in the NEXT area from the current area, increment
        // area index, close all open nodes located in the previous area (keeping them so the path can still be
        // traced back through them), and update the search target. For now the whole corridor is searched at once.

        ASSERT(open_node != nullptr && open_node->state == OPEN);
        open_node->state = CLOSED;

        // All 8 neighbours: entities move in straight lines at sub-tile precision, so diagonal steps are a good
        // approximation of their actual travel.
        for (ui8 neighbourIndex = 0; neighbourIndex < 8; neighbourIndex++)
        {
            const vec2<i8>& offset = NEIGHBOUR_OFFSETS_ALL[neighbourIndex];
            const bool isDiagonal = offset.x != 0 && offset.y != 0;

            // Check against the world bounds on signed values: a location can't go below 0.
            const i32 neighbourX = open_node->location.x + offset.x;
            const i32 neighbourY = open_node->location.y + offset.y;
            if (neighbourX < 0 || neighbourY < 0
                    || neighbourX >= world.terrain->size_tiles.x || neighbourY >= world.terrain->size_tiles.y) continue;

            world_location neighbourLoc = { (ui16)neighbourX, (ui16)neighbourY };

            ui16 neighbourRegionIndex, neighbourTileIndex;
            world_get_tile(*world.terrain, neighbourLoc, neighbourRegionIndex, neighbourTileIndex);

            ui32 neighbourTileWorldIndex = neighbourRegionIndex * world_terrain::REGION_TILE_COUNT + neighbourTileIndex;
            path_area_id neighbourAreaID = world.path_store->areas->tile_areas[neighbourTileWorldIndex];

            // Can only open nodes within the areas being pathed through.
            const i32 corridorIndex = get_corridor_index(neighbourAreaID);
            if (corridorIndex >= 0)
            {
                // A move cost of 0 means the tile is impassable for the path parameters.
                const ui8 moveCost = world_tile_move_cost(*world.terrain, neighbourRegionIndex, neighbourTileIndex, path_params);
                if (moveCost == 0) continue;

                // A diagonal step can't squeeze through a corner: both tiles beside it must be accessible too.
                if (isDiagonal && (get_tile_move_cost(world, neighbourX, open_node->location.y) == 0
                        || get_tile_move_cost(world, open_node->location.x, neighbourY) == 0)) continue;

                // Costs are weighted by the length of the step.
                const ui32 stepWeight = isDiagonal ? TRAVEL_DIST_WEIGHT_DIAGONAL : TRAVEL_DIST_WEIGHT_ORTHOGONAL;

                try_open_node(neighbourLoc, (ui8)corridorIndex, open_node, open_node->path_cost + stepWeight * moveCost);
            }
        }
    }
};

// Move cost of the tile for the given path parameters. 0 means it can't be walked on.
static ui8 world_path_tile_cost(const world_terrain& terrain, const path_params& params, i32 x, i32 y)
{
    ui16 regionIndex, tileIndex;
    world_get_tile(terrain, { (ui16)x, (ui16)y }, regionIndex, tileIndex);

    return world_tile_move_cost(terrain, regionIndex, tileIndex, params);
}

// True if a straight line between the centers of the two tiles only goes through accessible tiles, and
// the total cost of the tiles it enters (every tile but the first) is not higher than max_cost.
// A line going exactly through a tile corner also needs both tiles beside that corner to be accessible,
// so paths never squeeze through between two blocked tiles.
static bool world_path_line_clear(const world_terrain& terrain, const path_params& params, world_location from, world_location to,
        ui32 max_cost)
{
    ui32 cost = 0;
    i32 x = from.x;
    i32 y = from.y;
    const i32 xStep = to.x > from.x ? 1 : -1;
    const i32 yStep = to.y > from.y ? 1 : -1;

    // Walks along the line one tile at a time. The error tells on which side of the line the walk is, and so
    // whether the line crosses a vertical edge (step in x), a horizontal edge (step in y) or a corner (both).
    i32 xDist = ia_abs((i32)to.x - (i32)from.x);
    i32 yDist = ia_abs((i32)to.y - (i32)from.y);
    i32 tilesLeft = 1 + xDist + yDist;
    i32 error = xDist - yDist;
    xDist *= 2;
    yDist *= 2;

    for (;;)
    {
        const ui8 tileCost = world_path_tile_cost(terrain, params, x, y);
        if (tileCost == 0) return false;

        if (x != from.x || y != from.y)
        {
            cost += tileCost;
            if (cost > max_cost) return false;
        }

        if (tilesLeft == 1) return true;

        if (error > 0)
        {
            x += xStep;
            error -= yDist;
        }
        else if (error < 0)
        {
            y += yStep;
            error += xDist;
        }
        else
        {
            if (world_path_tile_cost(terrain, params, x + xStep, y) == 0
                    || world_path_tile_cost(terrain, params, x, y + yStep) == 0) return false;

            x += xStep;
            y += yStep;
            error += xDist - yDist;
            tilesLeft--;
        }

        tilesLeft--;
    }
}

// Turns a chain of adjacent tiles into straight segments, and appends the end of each to points.
// The first tile is where the path starts and is not added. A segment is only ended where continuing the
// straight line would go through an inaccessible tile, or cost more than the tiles of the path it replaces.
static void world_path_add_segments(const world_terrain& terrain, const path_params& params,
        const world_location* tiles, ui16 tile_count, world_location* points, ui16 point_capacity, ui16& point_count)
{
    ui16 anchor = 0; // Tile the segment being built starts from.
    ui32 pathCost = 0; // Cost of the path tiles after the anchor, up to the tile before the one being tested.
    if (tile_count > 1) pathCost = world_path_tile_cost(terrain, params, tiles[1].x, tiles[1].y);

    for (ui16 tile = 2; tile < tile_count; tile++)
    {
        pathCost += world_path_tile_cost(terrain, params, tiles[tile].x, tiles[tile].y);
        if (world_path_line_clear(terrain, params, tiles[anchor], tiles[tile], pathCost)) continue;

        // The line can't reach this tile at that cost, so the previous one is where the segment ends.
        ASSERT(point_count < point_capacity);
        points[point_count++] = tiles[tile - 1];
        anchor = tile - 1;

        // The path from the new anchor to this tile is just this tile.
        pathCost = world_path_tile_cost(terrain, params, tiles[tile].x, tiles[tile].y);
    }

    if (tile_count > 1)
    {
        ASSERT(point_count < point_capacity);
        points[point_count++] = tiles[tile_count - 1];
    }
}

// General-purpose path finder. Has a read-only relationship with the path store.
void world_path_find(const match_world_state& world, const path_params& params, mem_arena& scratch, path& out_path)
{
    // point_count holds the capacity of the points memory on input, and the number of points on output.
    world_location* const points = out_path.points;
    const ui16 pointCapacity = out_path.point_count;
    ui16 pointCount = 0;
    out_path.point_count = 0;

    out_path.length = 0;
    out_path.cost = 0;

    path_area_id startArea, destArea;
    
    ui16 startRegionIndex, startTileIndex, destRegionIndex, destTileIndex;
    world_get_tile(*world.terrain, params.start, startRegionIndex, startTileIndex);
    world_get_tile(*world.terrain, params.end, destRegionIndex, destTileIndex);

    startArea = world.path_store->areas->tile_areas[startRegionIndex * world_terrain::REGION_TILE_COUNT + startTileIndex];
    destArea = world.path_store->areas->tile_areas[destRegionIndex * world_terrain::REGION_TILE_COUNT + destTileIndex];

    // Check for reachability. Destinations that can't be reached are rejected before any search happens.
    // @TODO(Marc): PATH_MODE_ANY is meant to cross between land and sea, but areas of different types are never
    // connected, so for now it is rejected like the other modes when start and end are in different components.
    // It needs some way to bridge the gap between land and sea areas, maybe a dedicated kind of connection.
    if (!world_path_reachable(world, params.start, params.end))
    {
        return; // Return non-existent path.
    }

    // Part 1: High level search, area-by-area, using area center locations as heuristic.
    path_find_high_level highLevel = {};
    highLevel.nodes_buff = scratch.alloc<path_find_high_level::node>(1024);
    highLevel.nodes_buff_size = 1024;
    highLevel.dest_area = destArea;
 
    // Open start node.
    highLevel.try_open_node(*world.path_store->areas, startArea, nullptr, 0);

    // Loop over nodes. On each iteration, find and process the lowest total cost open node,
    // until destination is reached.
    for(;;)
    {
        // Check search success (destination area reached). This includes the start area being the destination.
        if (highLevel.dest_node != nullptr)
            break;

        path_find_high_level::node* nextNode = nullptr;
        ui32 lowestTotalCost = (ui32)(~0);
        for (ui16 nodeIndex = 0; nodeIndex < highLevel.node_count; nodeIndex++)
        {
            if (highLevel.nodes_buff[nodeIndex].state != path_find_high_level::OPEN) continue;

            ui32 totalCost = highLevel.nodes_buff[nodeIndex].path_cost
                + highLevel.nodes_buff[nodeIndex].heuristic_cost;

            if (totalCost < lowestTotalCost || nextNode == nullptr)
            {
                nextNode = highLevel.nodes_buff + nodeIndex;
                lowestTotalCost = totalCost;
            }
        }

        // Check search failure (no open node remaining).
        if (nextNode == nullptr)
            break;

        // Process open node then continue.
        highLevel.process_open_node(*world.path_store->areas, nextNode);
    }

    // Part 2: Low level path finding from start location to up to 2 areas forward, or destination.
    
    // Unreachable destinations are rejected before the search, so it always finds a route.
    ASSERT(highLevel.dest_node != nullptr);

    // The route is the chain of nodes leading from the destination node back to the start node.
    // Get its length, then store it in order, from start to destination.
    ui16 routeLength = 0;
    for (path_find_high_level::node* routeNode = highLevel.dest_node; routeNode != nullptr; routeNode = routeNode->origin)
    {
        routeLength++;
    }

    path_find_high_level::node** route = scratch.alloc<path_find_high_level::node*>(routeLength);
    ASSERT(route != nullptr);

    ui16 routeIndex = routeLength;
    for (path_find_high_level::node* routeNode = highLevel.dest_node; routeNode != nullptr; routeNode = routeNode->origin)
    {
        route[--routeIndex] = routeNode;
    }

    path_find_low_level lowLevel = {};
    lowLevel.nodes_buff = scratch.alloc<path_find_low_level::node>(path_find_low_level::MAX_NODE_COUNT);
    ASSERT(lowLevel.nodes_buff != nullptr);

    // The low level search only covers the first few areas of the route.
    ui8 highLevelNodeCount = ia_min(routeLength, path_find_low_level::HIGH_LEVEL_NODE_MAX_COUNT);
    bool isComplete = highLevelNodeCount == routeLength;
    for (ui8 highLevelNodeIndex = 0; highLevelNodeIndex < highLevelNodeCount; highLevelNodeIndex++)
    {
        lowLevel.high_level_nodes[highLevelNodeIndex] = route[highLevelNodeIndex];
    }
    lowLevel.high_level_node_count = highLevelNodeCount;

    lowLevel.path_params = params;

    // Target either the true destination, or the portal tile of the last area of the low level search that leads
    // to the next area of the route. A portal is always a tile of its connection's origin area, so it can be reached.
    // For now we rely on the fact pathing requests are repeated so entities never actually reach the end of the low
    // level path unless it's complete.
    lowLevel.path_params.end = params.end;
    if (!isComplete)
    {
        const path_area& lastArea = world.path_store->areas->areas[route[highLevelNodeCount - 1]->area_id];
        for (ui16 connectionIndex = 0; connectionIndex < lastArea.connection_count; connectionIndex++)
        {
            if (lastArea.connections[connectionIndex].dest_area == route[highLevelNodeCount]->area_id)
            {
                lowLevel.path_params.end = lastArea.connections[connectionIndex].portal_tile;
                break;
            }
        }
    }

    lowLevel.update_search_target(world);

    // Search from the start tile to the target: the destination, or the portal out of the last area of the search.
    lowLevel.try_open_node(params.start, 0, nullptr, 0); // The start tile is in the first area of the route.

    for (;;)
    {
        path_find_low_level::node* nextNode = nullptr;
        ui32 lowestTotalCost = (ui32)(~0);
        for (ui16 nodeIndex = 0; nodeIndex < path_find_low_level::MAX_NODE_COUNT; nodeIndex++)
        {
            if (lowLevel.nodes_buff[nodeIndex].state != path_find_low_level::OPEN) continue;

            ui32 totalCost = lowLevel.nodes_buff[nodeIndex].path_cost
                + lowLevel.nodes_buff[nodeIndex].heuristic_cost;

            if (totalCost < lowestTotalCost || nextNode == nullptr)
            {
                nextNode = lowLevel.nodes_buff + nodeIndex;
                lowestTotalCost = totalCost;
            }
        }

        // The target is always reachable within the searched areas, so there is always an open node left.
        ASSERT(nextNode != nullptr);

        // Check search success (target reached).
        if (nextNode->location == lowLevel.path_params.end)
        {
            lowLevel.end_node = nextNode;
            break;
        }

        lowLevel.process_open_node(world, nextNode);
    }

    // Part 3: Final path points. The low level path becomes straight segments, followed by the rest of the route
    // (high level only) as segments between area centers, ending at the destination.

    // Low level path: get its tiles, from start to end, then turn them into segments.
    ui16 tileCount = 0;
    for (path_find_low_level::node* tileNode = lowLevel.end_node; tileNode != nullptr; tileNode = tileNode->origin)
    {
        tileCount++;
    }

    world_location* tiles = scratch.alloc<world_location>(tileCount);
    ASSERT(tiles != nullptr);

    ui16 tileIndex = tileCount;
    for (path_find_low_level::node* tileNode = lowLevel.end_node; tileNode != nullptr; tileNode = tileNode->origin)
    {
        tiles[--tileIndex] = tileNode->location;
    }

    // @TEMP(Marc): Every tile of the low level path is a point (the start tile is not added), instead of building
    // straight segments with world_path_add_segments.
    for (ui16 tile = 1; tile < tileCount; tile++)
    {
        ASSERT(pointCount < pointCapacity);
        points[pointCount++] = tiles[tile];
    }

    // High level only path: past the range of the low level search, the path links the centers of the remaining
    // areas of the route, then the destination.
    if (!isComplete)
    {
        for (ui16 remainingIndex = highLevelNodeCount; remainingIndex < routeLength; remainingIndex++)
        {
            ASSERT(pointCount < pointCapacity);
            points[pointCount++] = world.path_store->areas->areas[route[remainingIndex]->area_id].center_location;
        }

        ASSERT(pointCount < pointCapacity);
        points[pointCount++] = params.end;
    }

    // The low level costs are weighted by step length. Bring them back to a sum of tile move costs.
    out_path.cost = lowLevel.end_node->path_cost / TRAVEL_DIST_WEIGHT_ORTHOGONAL;
    if (!isComplete)
    {
        out_path.cost += highLevel.dest_node->path_cost - route[highLevelNodeCount - 1]->path_cost;
    }

    // @TODO(Marc): Should be the true length of the segments added together. For now, the sum of their Manhattan lengths.
    ui32 length = 0;
    world_location previousPoint = params.start;
    for (ui16 pointIndex = 0; pointIndex < pointCount; pointIndex++)
    {
        length += ia_abs((i32)points[pointIndex].x - (i32)previousPoint.x) + ia_abs((i32)points[pointIndex].y - (i32)previousPoint.y);
        previousPoint = points[pointIndex];
    }

    out_path.length = (ui16)ia_min(length, (ui32)0xFFFF);
    out_path.point_count = pointCount;
}
