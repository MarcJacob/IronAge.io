// Declarations for symbols used across the game server.

#ifndef GAME_SERVER_INCLUDED
#define GAME_SERVER_INCLUDED

#include "core.h"
#include "game_server/game_server_init_params.h"
#include "game_server/game_server_resources.h"

// Main symbols file for the game server implementation.
// Defines the actual game server structure and internals.

struct game_server_platform;

// Forward-declare game server components.
struct web_server;
struct match_slot;
struct game_server_clients_table;

struct game_server
{
	game_server_platform* platform; // Host platform functionality this server is running on.

	game_server_init_params init_params;
	mem_arena main_memory; // Main memory allocator for the server.

	game_server_resource_path* resource_files;
	ui16 resource_file_count;
	bool reload_resources; // Set on server program hot reload. Resources get rediscovered and reloaded on next tick, then this is cleared.

	bool shutdown_triggered; // Should the server shutdown as soon as possible ?
	ui64 tick_count; // How many ticks this server has gone through in total.

	time_ms uptime_ms; // Last recorded time from tick.
	time_ms delta_ms; // Delta between current and previous uptime.

	game_server_clients_table* client_table;

	match_slot* match_slots; // Match slots management structures.
	time_ms lobby_list_next_send_ms; // Server uptime at which the lobby list is next sent to authenticated clients outside of any lobby.

	web_server* web; // Serves the web client bundle over http, and manages websocket connections.
};

#endif // GAME_SERVER_INCLUDED
