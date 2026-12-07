# Pathing rewrite

Started: 2026-10-29. Absorbs `backlog/path_store_cache_2026-10-15.md` (to move here when store work starts). Straight-line movement (speed x50 on roads vs today) is re-created on top of this system. Plan: `src/game_common/world_sim/.ai_imprint/pathing_cleanup_plan.md`.

## Goal

Clean slate, then user (by hand / peer) builds pathing with acceleration structures held by the world's path store: land / sea geo graph, connected components for reachability and higher-level search, road networks, settlement-to-settlement caches.

## Skeleton (decided)

- Generalist pathfinder `world_path_find(terrain, params, scratch, out_path)`: used by the client preview. Stub for now. Low-level: uses the path store but is not part of its interface.
- Path store (world-owned), only these used across the sim: (a) get path A to B -> handle; (b) entity movement: takes the entity movement struct, returns bool (false = movement over / impossible); (c) next tile on path (handle, current tile, destination), used by road crews; (d) `is_valid_handle` (validity is per store).
- One enum of path modes replaces mode + flags (`PATH_MODE`: only ANY, LAND, SEA for now). `path_params {start, end, mode, within_settlement_territory}`; `within_settlement_territory` ignored for now (TODO in code).
- Entities keep: sub-tile location, travel speed, path handle (+ `destination`). Road crews hold the handle in `build_road_data`.
- `require_complete` / canonical direction dropped; may return in another form.

## Architecture

Pathing system must optimize for speed of reachability check and travel cost estimate, not necessarily exact path finding.
Path optimization over long distances is secondary. Roads make it cheap.

- World path store initialization = create acceleration structures.
    - Path areas. Build a grid, identify land and sea components by reachability.
        - Construction: flood fill each 16x16 grid cell into land / sea areas. Area ids are global ui16, stored per tile. No area merging.
        - Vast majority of grid tiles will have one (land / sea) or two (coast) components, sometimes three (straights, lakes...).
        - Determine reachability graph. Each local component can link to neighbouring components of the same time if they both touch a common grid edge.
        - Connections are stored once per direction; cost = average from the area's tiles to the portal. No squeezing through corners. Number of pairs depends on overall complexity of the graph, gets bad if there are a lot of small land / sea areas everywhere.
            - Total size is variable. Max allowable size for world to be validated ?
            - Total connections count for flat world (only land or only sea) of grid dimensions d x d converges to 4^log2(d).
                - For 8 x 8 regions, d = 64 x 64, something close to 4^6 = 4096 connections.
        - Build global land / sea reachability components areas belong to. "Continents" and "Seas".
            - Reachability test = compare components. Extremely fast.
        - Reserve space for caching paths & itineraries (composite paths). Paths go from area to area, path travellers go to start and end points on their own with no caching (path following functions take care of it).
        - Updates to graph: Never in reachability (can't build bridges or canals), can be updated in terms of cost (roads) meaning paths can expire.
        - Store average / lowest cost on area connections ? Allows computing rough travel cost over long distances for much cheaper.

## Tasks

1. [DONE] Teardown to skeleton: stubs in `world_pathing.cpp`, `build_road_data.path_handle` added, client query path synced.
2. Rewrite pathfinder + store internals (user, by hand / peer).
   - 2a. [DONE, compiles and works] Acceleration structure: path areas, weighted connections, area ID per tile, land / sea components, `world_path_reachable`.
   - 2b. [DONE, works] Two-level A* (`world_path_find`): reachability reject, search over areas, then 8-direction tile search over the first 8 areas of the route. Every tile is a path point.
   - 2c. [WIP] Store interface (`get_path`, `move_entity`, `next_tile`, `is_valid_handle`): temporary version, appears to work, entities move. Only the last path is stored.
3. Remaining:
   - [fixed, tested] Long-route assert: low-level search now targets the portal tile toward the next area.
   - Multi-path storage and cache (reference-counted handles, invalidation); cache each entity's progress on its path.
   - Straight-line segments (helpers written, unused), then line walk in `next_tile` and true path length.
   - Moving window for long routes.
   - Performance: paths re-searched often, node selection is a linear scan.
   - Refactor the three movement loops into `entity_move_to_destination`.
   - `PATH_MODE_ANY` across land and sea.
   - Connection cost updates for roads (flag areas for recompute).
   - Later: sub-tile destinations.

## Performance findings (static inspection, not measured)

Main causes, in order:

1. Only one path is stored: with 2+ movers, every mover runs a full two-level search every tick. Fix: one path per handle.
2. A walking road crew costs 2 searches per tick, even alone. Same fix.
3. Low-level node selection scans all 2048 node slots. Fix: binary heap.
4. Minor: road-cost heuristic widens plains searches; high-level selection and node lookup are linear.

Watch when fixing 1:

- A lone mover never re-searches, so routes over 8 areas may get stuck past the portal. Per-handle storage exposes this for everyone: needs the moving window.
- Possible asserts: AI path buffer 256 points, high-level search 1024 nodes.

Left over from 2a:

- Corner-squeeze @TODO in the cost search.
- Only one portal tile per run (the first one).
- Connection pass still asserts on a full arena (no false return).
- Storage is a fixed 4 MiB, not counted in memory sizing (`game_common_main.cpp:38`).

## Next step

On resume: multi-path storage with the moving window, then the heap. Meanwhile test on small maps.
