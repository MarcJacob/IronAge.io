// Public pathfinding symbols: the generalist pathfinder over the world's terrain.
// SKELETON: being rewritten from scratch, the functions are stubs (see world_pathing.cpp).

#ifndef MATCH_PATHING_INCLUDED
#define MATCH_PATHING_INCLUDED

#include "world_terrain.h"
#include "entities/world_entity_common.h"

// Bit masks of terrain types, to build terrain checks from (see world_tile_move_cost).
static constexpr ui8 PATH_TERRAIN_LAND = (1 << (ui8)TERRAIN_TILE_TYPE::LAND_PLAINS) | (1 << (ui8)TERRAIN_TILE_TYPE::LAND_HILLS) | (1 << (ui8)TERRAIN_TILE_TYPE::LAND_MOUNTAINS);
static constexpr ui8 PATH_TERRAIN_WATER = (1 << (ui8)TERRAIN_TILE_TYPE::WATER_COAST) | (1 << (ui8)TERRAIN_TILE_TYPE::WATER_SEA);

// What a path may cross and how it travels. Zero = any terrain.
enum PATH_MODE : ui8
{
	PATH_MODE_ANY, // Any terrain.
	PATH_MODE_LAND,
	PATH_MODE_SEA,

	PATH_MODE_COUNT
};

// Request for a path. Zero-initialized members are the neutral default.
struct path_params
{
    // Essential parameters.
	world_location start;
	world_location end;
	PATH_MODE mode;

    // Optional.
	// @TODO(Marc): Not supported yet, the pathfinding and path store functions ignore it.
	entity_guid opt_settlement_territory; // If set to a settlement entity, limits the search to the settlement's territory.
    // ...
};

// Out structure for world_path_find: a computed path as a list of segments delimited by successive world locations.
// Also how paths are stored inside the world path store.
struct path
{
	world_location* points; // Path segment tails. First location is to be reached from wherever the traveller is right now.
	ui16 point_count; // (Input) Size of the points memory, in tiles.

	ui16 length; // Number of traversed tiles.
	ui32 cost; // Total travel cost of the path.
    
    inline world_location get_start() const { return points[0]; }
    inline world_location get_end() const { return points[point_count - 1]; }
};

// Computes a path from params.start to params.end into out_path, whose points and points_capacity must be set by the caller, using the scratch arena for the search.
// Always outputs a path, possibly empty or partial. The scratch arena size is the effective limit of the search. It is not cleared by the function.
// Does not necessarily return the best possible path, but rather the path an entity would take.
void world_path_find(const match_world_state& world, const path_params& params, mem_arena& scratch, path& out_path);

// True if the two tiles (in the world) are in the same land or sea component, IE one can be reached from the other
// without changing between land and sea. Ignores any other path restriction.
bool world_path_reachable(const match_world_state& world, world_location from, world_location to);

// Possible types for a path area.
// For now, binary. Later we may want to break it down into something more granular, in case we want to prevent
// some entities from crossing mountains, or allow others to only navigate on coastlines, and so on.
enum class PATH_AREA_TYPE : ui8
{
    INVALID, // Zero value: marks the reserved area 0 and any zero-initialized area.
    LAND,
    SEA,
};

// Uniquely identifies a single path area, which occupies up to one entire path grid cell.
// Maps to a type and a world path component index. Its connections can be queried using it as well.
using path_area_id = ui16;

// Monodirectional connection between an origin area (infered from connections storage) and a destination area.
// Contains the "portal tile" expressed as a world location.
struct path_area_connection
{
    path_area_id dest_area;
    world_location portal_tile;
    ui16 travel_cost; // Travel cost used when going through this connection in high-level pathfinding.
                      // Average travel cost from the origin area's tiles to the portal tile, as a sum of tile move costs.
};

struct path_area
{
    PATH_AREA_TYPE type;
    ui16 component; // Reachability component, IE the continent / island / sea / lake this area is part of.

    world_location center_location; // Average location of this area's tiles. Used as heuristic for high-level pathfinding.
                                    // NOT guaranteed to be inside the area !

    path_area_connection* connections; // Outgoing connections to other areas.
    ui16 connection_count;
};

// Stores Path Areas which are local pathing components with land or sea types, located in Path Regions
// (init-time grid of 16x16 tiles cells covering the entire world). Areas are stored grid-width-wise, in order of local index.
struct world_path_areas
{
    path_area_id* tile_areas; // X-major, region by region (uses the same world location -> region / tile index as terrain tiles).

    path_area* areas; // Indexed by path_area_id. Slot 0 is the reserved "none" area.
    ui32 area_count; // Including slot 0.

    path_area_connection* connections; // Contains all connections between areas.
    ui32 connection_count;
};

// Internal acceleration structure used by the world, defining a graph of pathing zones / components to quickly
// determine reachability and facilitate the pathfinding process, and cache commonly requested paths / itineraries.
struct world_path_store
{
    // Handle to a stored path.
    union path_handle
    {
        ui32 value;
        struct
        {
            ui16 index; // Index of path in internal storage array.
            ui16 key; // Hash of the request the path was computed for, to tell apart paths using the same index.
        };
    };

    mem_arena search_scratch; // Search memory, used for local pathfinding within an area / "low level" pathfinding, or
                              // for global pathfinding across areas / "high level" pathfinding.

    mem_arena storage; // Storage memory for cached paths, and the world travel acceleration structure.

    world_path_areas* areas; // Stored in Storage. Contains path area data over the entire covered world.

    // @TEMP(Marc): Only the last computed path is stored, at index 0. Any new path request replaces it.
    static constexpr ui16 STORED_POINT_CAPACITY = 4096;
    path stored_path; // Points are in Storage.
    path_params stored_params; // Request the stored path was computed for.
    path_handle stored_handle; // Handle of the stored path. 0 = none.

    inline bool is_valid_handle(const path_handle& handle) const { return handle.value != 0 && handle.value == stored_handle.value; }
};

// Identifies a path kept by the world's path store. 0 = no path.
static constexpr world_path_store::path_handle INVALID_PATH_HANDLE {0};

#endif // MATCH_PATHING_INCLUDED
