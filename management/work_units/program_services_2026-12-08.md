# Program services

Started: 2026-12-08. Multi-file architecture change.

## Goal

Quick development feedback and measurements (logging incl. web client, assertions, performance, memory, client visualizations) through formalized "services": the one exception to the "no global state" rule.

Related backlog: `logging_string_view_format`, `server_file_logging`, `wasm_client_log_to_frontend`.

## Decisions

- One global access point per service, no single program super structure.
- Each program (core, common, server, client) provides services in the same format.
- Services sit above the platform layer: platforms only provide resources.
- "Origin" is defined per service, if at all:
  - Assert: none.
  - Logging: statically declared category (a name for now).
  - Scratch: usage is anonymous; providers (buffers) have an identifier, for per-buffer stats.
  - Performance: static zones, stack-based hierarchy.

- Assert is independent of logging (some duplicated code is fine).
- Platforms drop their assert / debug message handlers and only expose functions (existing logging, break, abort) that server / client host code binds to services.

## Tasks

1. [WIP] Design the service format.
2. [DONE] Survey: `src/.ai_imprint/program_services_survey.md`.
   - Logging work must cover wasm: no JS imports yet, and string formatting is empty outside `_WIN32`.
   - Server threads (3 net, console handler) need their own binding.
3. Implement services one by one: assert, logging, scratch memory, performance counters, then memory tracking and client view modes when needed.
4. Describe the services system in a top-level imprint, from the code.

## Next step

Implement the assert service, as the first instance of the format.
