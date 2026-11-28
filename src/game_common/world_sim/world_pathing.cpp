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
            next_area_id++;

            // Reinit floodfill buffer. Open origin tile.
            ia_memzero(floodfillBuffer, sizeof(floodfillBuffer));
            floodfillBuffer[tileY * 16 + tileX] = OPEN;

            // Begin flood-filling.
            ui16 openTileCount = 1;
            ui16 areaSize = 1;

            for (;openTileCount > 0;)
            {
                for (ui16 floodTileIndex = 0; floodTileIndex < 256; floodTileIndex++)
                {
                    if (floodfillBuffer[floodTileIndex] != OPEN) continue;

                    floodfillBuffer[floodTileIndex] = CLOSED;
                    openTileCount--;

                    world_location tileLoc = { grid_x * 16 + floodTileIndex % 16,
                            grid_y * 16 + floodTileIndex / 16 };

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

            DEBUG_LOGF("New path area created: %d. Grid %d, %d, Size = %d", next_area_id - 1, grid_x, grid_y, areaSize);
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

    // Store the current tip of the memory arena we're about to allocate & store new connections in.
    areas.connections = (path_area_connection*)(mem.mem_start + mem.allocated_count);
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
// In TRAVEL_DIST_WEIGHT units (an orthogonal step costs TRAVEL_DIST_WEIGHT_ORTHOGONAL * the move cost of the tile left).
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

            for (i32 offsetY = -1; offsetY <= 1; offsetY++)
            {
                for (i32 offsetX = -1; offsetX <= 1; offsetX++)
                {
                    const i32 x = tile % 16 + offsetX;
                    const i32 y = tile / 16 + offsetY;
                    if (x < 0 || x > 15 || y < 0 || y > 15) continue;

                    const ui16 neighbour = (ui16)(y * 16 + x);
                    if (moveCost[neighbour] == 0) continue;

                    // @TODO: No squeezing through corners: a diagonal step should require both tiles beside it to be
                    // in the area. Until then, areas with particularly strange shapes may get slightly low costs.
                    const ui16 weight = (offsetX != 0 && offsetY != 0) ? TRAVEL_DIST_WEIGHT_DIAGONAL : TRAVEL_DIST_WEIGHT_ORTHOGONAL;
                    // Travel goes neighbour -> tile, so the neighbour is the tile being left.
                    const ui16 newDistance = (ui16)(distance[tile] + weight * moveCost[neighbour]);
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

    DEBUG_LOGF("Created %d path components.", componentCount);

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

    DEBUG_LOGF("Created %d path areas.", nextAreaID - 1);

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


world_path_store::path_handle world_path_store_get_path(match_world_state& world, const path_params& parameters)
{
    // @TODO(Marc): Lookup path in cache that fits the passed parameters.
    return INVALID_PATH_HANDLE;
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

// General-purpose path finder. Has a read-only relationship with the path store.
void world_path_find(const match_world_state& world, const path_params& params, mem_arena& scratch, path& out_path)
{
    out_path.points = nullptr;
    out_path.point_count = 0;

    out_path.length = 0;
    out_path.cost = 0;

    // @TODO(Marc): Determine start and end areas. Then, three parts:
    // - Cache check. If an existing path exists between start and end areas, use it.
    // - If cache miss, perform high level path finding through areas.
    // - Perform low level path finding from start location and first portal tile.
}

bool world_path_store_move_entity(match_world_state& world, world_location& location, world_entity_movement& entity_movement)
{
    // @TODO(Marc): Get path stored within entity_movement structure and check its validity. If not,
    // return false and let the entity get a new one.
    // Use valid path and current entity location to determine next location given its travel speed.
    return false;
}

world_location world_path_store_next_tile(match_world_state& world, world_path_store::path_handle path_handle, world_location location, world_location destination)
{
    // @TODO(Marc): Determine path handle validity. Return false if not valid, and let the caller get a new path.
    // Use valid path and current location to get next location along the path.
    return location;
}
