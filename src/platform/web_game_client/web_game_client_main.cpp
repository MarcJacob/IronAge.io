// Entry point for the Web WASM client compilation and execution.
// Owns everything WASM-specific: the WASM_EXPORT macro, the exported wrapper functions that marshal calls into
// the client backend, and the static memory block the backend lives in. The backend itself (src/client_web/)
// knows nothing about WASM.

#include "core.h"

#include "core/program_services.h"
#include "game_client/game_client_backend.h"
#include "game_common/match/world/world.h"
#include "web_game_client.h"

// Unity-compile the client backend.
#include "../../game_client/game_client_main.cpp"

// Unity-compile components of the WASM platform code.
#include "web_game_client_input.cpp"
#include "web_game_client_input_commands.cpp"
#include "web_game_client_query.cpp"
#include "web_game_client_state.cpp"

web_client_state WEB_CLIENT;

static constexpr ui64 CLIENT_MEMORY_SIZE = MiB(256); // @TEMP(Marc): Generous amount of memory.
ui8 CLIENT_MEMORY_BLOCK[CLIENT_MEMORY_SIZE];

alignas(CORE_SERVICE_SCRATCH_MEMORY::DEFAULT_ALIGN) ui8 SCRATCH_MEMORY_BLOCK[CORE_SERVICE_SCRATCH_MEMORY::DEFAULT_PROVIDER_SIZE];

// CORE PROGRAM SERVICES IMPLEMENTATION

WASM_IMPORT("web_log") void web_log(const char* text, ui32 length);
WASM_IMPORT("web_log_warning") void web_log_warning(const char* text, ui32 length);
WASM_IMPORT("web_log_error") void web_log_error(const char* text, ui32 length);

CORE_SERVICE_ASSERTION* _CORE_SERVICE_ASSERTION_PTR;
CORE_SERVICE_LOGGING* _CORE_SERVICE_LOGGING_PTR;
thread_local CORE_SERVICE_SCRATCH_MEMORY* _CORE_SERVICE_SCRATCH_MEMORY_PTR;

static void web_assert_msg(CORE_SERVICE_ASSERTION& service, const char* msg, const char* filename, ui32 line)
{
    static_mem_arena<512> locationMem;
    ia_string_builder location(&locationMem);
    location.push_back_format("FILE: %s, LINE %u", filename, line);

    ia_string_view message(msg);
    web_log_error(message.view_str, message.length);
    web_log_error(location.string._str, location.string.length);
}

static void web_assert_exit(CORE_SERVICE_ASSERTION& service) { _assert_break(); }

static void web_log_message(CORE_SERVICE_LOGGING& service, LOG_TYPE type, const ia_string_view& msg)
{
    switch (type)
    {
    case LOG_ERROR:   web_log_error(msg.view_str, msg.length); break;
    case LOG_WARNING: web_log_warning(msg.view_str, msg.length); break;
    default:          web_log(msg.view_str, msg.length); break;
    }
}

WASM_EXPORT bool web_client_start()
{
    WEB_CLIENT = {};

    // Bind the core program services. Wasm memory persists across exported calls, so once is enough.
    WEB_CLIENT.assertion_service = { web_assert_exit, web_assert_msg };
    _CORE_SERVICE_ASSERTION_PTR = &WEB_CLIENT.assertion_service;

    WEB_CLIENT.logging_service = { web_log_message };
    _CORE_SERVICE_LOGGING_PTR = &WEB_CLIENT.logging_service;

    WEB_CLIENT.scratch_memory = mem_arena_create(SCRATCH_MEMORY_BLOCK, sizeof(SCRATCH_MEMORY_BLOCK));
    WEB_CLIENT.scratch_memory_service = {};
    _CORE_SERVICE_SCRATCH_MEMORY_PTR = &WEB_CLIENT.scratch_memory_service;
    SCRATCH_SET_MEM(&WEB_CLIENT.scratch_memory);

    ASSERT(CORE_SERVICES_INITIALIZED());

	// Initialize backend.
	WEB_CLIENT.backend_memory = mem_arena_create(CLIENT_MEMORY_BLOCK, CLIENT_MEMORY_SIZE);
	WEB_CLIENT.backend = game_client_init(WEB_CLIENT.backend_memory);
	
	return WEB_CLIENT.backend != nullptr;
}

// Begins a singleplayer local match with test parameters.
WASM_EXPORT void web_client_start_sp_match()
{
    ASSERT(WEB_CLIENT.backend != nullptr);
    game_client_begin_singleplayer(*WEB_CLIENT.backend);
}

WASM_EXPORT void web_client_tick(float delta_time)
{
	ASSERT(WEB_CLIENT.backend != nullptr);
	game_client_tick(*WEB_CLIENT.backend, delta_time);
}

// Drops the local match and frees its resources.
WASM_EXPORT void web_client_end_match()
{
	ASSERT(WEB_CLIENT.backend != nullptr);
	game_client_end_local_match(*WEB_CLIENT.backend);
}

WASM_EXPORT world_dimensions* web_client_get_world_size()
{
	ASSERT(WEB_CLIENT.backend != nullptr);
	return &game_client_get_render_state(*WEB_CLIENT.backend)->world_size;
}

WASM_EXPORT match_player_id web_client_get_controlled_player_index()
{
    ASSERT(WEB_CLIENT.backend != nullptr);
    return WEB_CLIENT.backend->controlled_player_id;
}

// Render state reading

WASM_EXPORT client_render_state::viewport_state* client_render_state_get_viewport()
{
    ASSERT(WEB_CLIENT.backend != nullptr);
    return &game_client_get_render_state(*WEB_CLIENT.backend)->viewport;   
}

static constexpr ui32 WORKER_SIGNIFICANCE = 1; // Workers have no size worth reporting: the smallest non-zero value.

// Fills the significance of the frame's render entities from the local world (the backend leaves it at 0).
// Settlements: total population. Armies: troop count. Caravans / ships: carried value. Workers: WORKER_SIGNIFICANCE. Others stay 0.
static void fill_render_entities_significance(const client_render_state& renderState, const match_world_state& world)
{
    const world_entity_settlements& settlements = world.entities->settlements;
    const world_entity_armies& armies = world.entities->armies;
    const world_entity_caravans& caravans = world.entities->caravans;

    for (ui32 i = 0; i < renderState.frame.entity_count; i++)
    {
        render_entity& entity = renderState.frame.entity_states[i];
        ui16 index = entity.guid.get_index();
        switch (entity.entity_type)
        {
        case ENTITY_TYPE::SETTLEMENT: entity.significance = settlements.pop_total[index]; break;
        case ENTITY_TYPE::ARMY:
        {
            const army_troop_count& troops = armies.composition[index];
            entity.significance = (ui32)troops.levies + troops.men_at_arms + troops.horsemen + troops.knights + troops.wagons;
            break;
        }
        case ENTITY_TYPE::CARAVAN: entity.significance = caravans.value[index] / 100; break;
        case ENTITY_TYPE::ENGAGEMENT:
        {
            // A siege is as significant as its settlement (the TS sizes it with the settlement formula).
            const world_entity_engagements& engagements = world.entities->engagements;
            if (engagements.kind[index] == ENGAGEMENT_KIND::SIEGE && world_entity_is_valid(world, engagements.main_target[index])) entity.significance = settlements.pop_total[engagements.main_target[index].get_index()];
            break;
        }
        case ENTITY_TYPE::CAMPAIGN: entity.significance = world.entities->campaigns.troop_count[index] / 10; break;
        case ENTITY_TYPE::WORKER: entity.significance = WORKER_SIGNIFICANCE; break;
        default: break;
        }
    }
}

WASM_EXPORT render_entity* client_render_state_get_entities()
{
    ASSERT(WEB_CLIENT.backend != nullptr);
    client_render_state* renderState = game_client_get_render_state(*WEB_CLIENT.backend);
    if (renderState->frame.entity_states != nullptr && WEB_CLIENT.backend->local_match != nullptr)
    {
        fill_render_entities_significance(*renderState, *WEB_CLIENT.backend->local_match->world);
    }
    return renderState->frame.entity_states;
}

WASM_EXPORT ui32 client_render_state_get_entity_count()
{
    ASSERT(WEB_CLIENT.backend != nullptr);
    return game_client_get_render_state(*WEB_CLIENT.backend)->frame.entity_count;
}

WASM_EXPORT ui8* client_render_state_get_terrain_tiles()
{
    ASSERT(WEB_CLIENT.backend != nullptr);
    return (ui8*)game_client_get_render_state(*WEB_CLIENT.backend)->tiles.terrain_tiles;
}

WASM_EXPORT ui16* client_render_state_get_owner_settlement_tiles()
{
    ASSERT(WEB_CLIENT.backend != nullptr);
    return game_client_get_render_state(*WEB_CLIENT.backend)->tiles.owner_settlement_tiles_bitmap;
}

WASM_EXPORT ui8* client_render_state_get_tile_flags()
{
    ASSERT(WEB_CLIENT.backend != nullptr);
    return game_client_get_render_state(*WEB_CLIENT.backend)->tiles.tile_flags_bitmap;
}

// Net message handling. JS writes a received websocket message's bytes into the buffer, then calls client_process_net_message.

WASM_EXPORT ui8* client_get_net_message_buffer_offset()
{
	ASSERT(WEB_CLIENT.backend != nullptr);
	return game_client_get_net_msg_buffer(*WEB_CLIENT.backend);
}

WASM_EXPORT ui32 client_get_net_message_buffer_size()
{
	ASSERT(WEB_CLIENT.backend != nullptr);
	return game_client_get_net_msg_buffer_size(*WEB_CLIENT.backend);
}

// Parses and applies the message currently in the net message buffer. Returns the handled message type,
// or GAME_MESSAGE_TYPE::TYPE_COUNT / INVALID if the message could not be processed.
// May build a CLIENT_TICK message from pending input in response (see client_get_net_output_message_size).
WASM_EXPORT GAME_MESSAGE_TYPE client_process_net_message(ui32 message_size)
{
	ASSERT(WEB_CLIENT.backend != nullptr);
	return game_client_process_game_message(*WEB_CLIENT.backend, message_size);
}

// Outgoing message built by the last client_process_net_message call, if any. JS should check the size and,
// if non-zero, send that many bytes from the buffer over the websocket right after every processed message.
WASM_EXPORT ui8* client_get_net_output_message_buffer_offset()
{
	ASSERT(WEB_CLIENT.backend != nullptr);
	return game_client_get_net_msg_output(*WEB_CLIENT.backend);
}

WASM_EXPORT ui32 client_get_net_output_message_size()
{
	ASSERT(WEB_CLIENT.backend != nullptr);
	return game_client_get_net_msg_output_size(*WEB_CLIENT.backend);
}
