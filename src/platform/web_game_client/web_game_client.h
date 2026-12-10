// Common symbols shared across the WASM Web Client platform / frontend.

#ifndef WASM_CLIENT_INCLUDED
#define WASM_CLIENT_INCLUDED

#include "core.h"
#include "core/program_services.h"
#include "game_common/match/world/world_state.h"

// Only functions marked WASM_EXPORT are exported (build uses -fvisibility=hidden).
#define WASM_EXPORT extern "C" __attribute__((visibility("default")))
#define WASM_IMPORT(name) extern "C" __attribute__((import_module("env"), import_name(name)))

class game_client;

// No default member initializers here on purpose: they'd make this struct's default constructor non-trivial,
// and this -Wl,--no-entry build re-runs non-trivial global constructors on every exported call (no single entry
// point to run them exactly once) - silently resetting WEB_CLIENT.backend to null on every call after the first.
// web_client_start() explicitly zeroes this via `WEB_CLIENT = {};` instead.
struct web_client_state
{
    CORE_SERVICE_ASSERTION assertion_service;
    CORE_SERVICE_LOGGING logging_service;
    CORE_SERVICE_SCRATCH_MEMORY scratch_memory_service;

	mem_arena backend_memory;
    mem_arena scratch_memory;
	game_client* backend;
};

#pragma pack(push, 1)

// Data about an entity currently being inspected on the frontend, with a data layout / contents depending on entity type.
struct entity_inspection_context
{
    entity_guid inspected_entity_guid;

    ui32 extra_data_offset; // Offset at which inspected entity GDO ends and extra data (constituted per entity type if needed) begins.

    static constexpr ui32 BUFFER_SIZE = 4096;
    ui8 inspection_buffer[BUFFER_SIZE];
};

#pragma pack(pop)

extern web_client_state WEB_CLIENT;

#endif // WASM_CLIENT_INCLUDED
