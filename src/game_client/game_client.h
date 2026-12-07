// Public interface for the web client's backend: match lifecycle, render state, net message handling.
// Pure C++ logic, no WASM-specific concerns - a host (currently the wasm platform, src/platform/wasm_client_main.cpp)
// drives it by calling these functions with a game_client the host owns the memory for.

#ifndef game_client_INCLUDED
#define game_client_INCLUDED

#include "core.h"

// Include public backend interface / types.
#include "game_client/game_client_backend.h"

#include "game_common/match/match.h"
#include "game_common/match/commands.h"

#include "game_common/game_messages.h"

struct game_client;

// BEGIN CLIENT INPUT

// Sets current viewport control input state.
void game_client_set_viewport_input(game_client& backend, vec2f view_rect_min, vec2f view_rect_max);

// Applies current viewport input state onto the render viewport.
void game_client_apply_viewport_input(game_client& backend, float delta_time);

// Current state of input on the client. Contains both "latent state" properties like the viewport controls, and queued input events to be sent
// away to the server on the next opportunity.
struct game_client_input_state
{
	struct viewport
	{
		vec2f view_rect_min; // Min rectangle corner of the world area the frontend wants to view, in world tiles.
		vec2f view_rect_max; // Max rectangle corner of the world area the frontend wants to view, in world tiles.
	} viewport_control;

	// Queue of match commands built by game_client_input_push_match_command, drained into the next
	// CLIENT_TICK message by game_client_output_client_tick_message. command_queue_builder wraps command_queue and
	// always has a sequence ready to push commands into - reset (re-init'd) right after each drain.
	mem_arena command_queue;
	command_sequence_builder command_queue_builder;
};

// END CLIENT INPUT

// BEGIN CLIENT RENDER

// Rebuilds Render State from the local match's current state and viewport. controlled_player_id and the
// match's world size are copied into render_state as-is (see client_render_state).
void game_client_rebuild_render_state(client_render_state& render_state, const game_match& match);

// END CLIENT RENDER

// BEGIN LOCAL MATCH CONTROL FUNCTIONS

// Creates a local match state using the provided start parameters.
bool game_client_begin_match_with_params(game_client& backend, game_match_start_params& params);

// Moves the client to singleplayer mode, prompting it to immediately begin simulating the match locally without
// relying on a server, and immediately applying queued input commands to the match.
void game_client_begin_singleplayer(game_client& backend);

// Drops the local match and everything allocated for it (match memory, render state, queued input / output).
// Safe to call with no match running.
void game_client_end_local_match(game_client& backend);

// END LOCAL MATCH CONTROL FUNCTIONS

// BEGIN GAME MESSAGE FUNCTIONS

// Parses and applies the buffered game message bytes currently in backend. Returns the handled message type,
// or GAME_MESSAGE_TYPE::INVALID if the message could not be processed.
GAME_MESSAGE_TYPE game_client_process_game_message(game_client& backend, ui32 message_size);

// Fills in the client net output buffer with a message containing outstanding inputs to the sent to the server.
void game_client_output_client_tick_message(game_client& backend);

// END NET MESSAGE FUNCTIONS

// Placement picks of the current match, at most one per player. Read by the web client at fixed offsets (backend.ts).
struct game_client_placement_picks
{
	ui16 count;
	game_message_payload_placement_pick picks[LOBBY_MAX_PLAYER_COUNT];
};

// Main state structure of the game client backend.
// Implements the backend interface structure for use by the platform / frontend.
struct game_client
{
	mem_arena* memory; // All memory the client has to work with, provided by platform. 
	mem_arena local_match_mem; // Memory used for running the local match simulation.
	mem_arena render_tiles_mem; // Backing memory of the render state's per-tile arrays. Cleared on every match begin / end.
	mem_arena path_scratch; // Search memory for path queries. Cleared by every query.

	game_match* local_match; // Pointer to local match simulation if any.
	match_player_id controlled_player_id; // ID of controlled player in active match.
                                          
    double match_time_ms; // Locally-measured elapsed time in current match. Fractional: frames are not whole milliseconds.
    double match_last_tick_time_ms; // match_time_ms value when the match was last ticked.

	game_client_input_state input; // State of input on the client, impacted by input calls from the frontend.

	client_render_state render_state; // Screen render state / memory.

	game_client_placement_picks placement_picks; // Emptied on every match begin.

	static constexpr ui32 NET_MSG_BUFFER_SIZE = KiB(4);
	ui8 net_msg_buffer[NET_MSG_BUFFER_SIZE]; // Filled by the host with a received message's bytes before processing.

	static constexpr ui32 NET_OUTPUT_BUFFER_SIZE = KiB(1);
	ui8 net_output_buffer[NET_OUTPUT_BUFFER_SIZE]; // Holds at most one outgoing CLIENT_TICK message.
	ui32 net_output_msg_size; // 0 = nothing pending. Reset at the start of every game_client_process_game_message call.

	static constexpr ui32 NET_REQUEST_BUFFER_SIZE = 64;
	ui8 net_request_buffer[NET_REQUEST_BUFFER_SIZE]; // Holds the last client state request built (see game_client_request_*), for the host to send right away.

	// Client state (see CLIENT_STATE) and the data that comes with it. Zero is "connecting, nothing received yet".
	struct
	{
		CLIENT_STATE current;

		player_name own_name; // Name kept by the server, from AUTHENTICATED.

		game_message_payload_server_lobby_list lobby_list; // Last lobby list received.
		game_message_payload_join_lobby_response join_response; // Last join response received.
		game_lobby_state lobby_state; // Last state received of the lobby the client is in.

		player_name match_player_names[LOBBY_MAX_PLAYER_COUNT]; // Names of the current match's players by player ID, from MATCH_STARTED.
		ui16 match_player_name_count; // Valid entries in match_player_names (0 until a match starts).

		bool kicked; // Set by LOBBY_CLIENT_KICKED, cleared by the next join request.
		LOBBY_KICK_REASON kick_reason; // Valid when kicked.
	} state;
};

#endif // game_client_INCLUDED
