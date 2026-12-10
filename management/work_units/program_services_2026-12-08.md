# Program services

Started: 2026-12-08. Multi-file architecture change.

## Goal

Quick development feedback and measurements (logging incl. web client, assertions, performance, memory, client visualizations) through formalized "services": the one exception to the "no global state" rule.

Service format: `include/core/services/services.imprint.md`. Related backlog: `server_file_logging`.

## Decisions

- "Origin" is defined per service, if at all:
  - Assert: none.
  - Logging: statically declared category (a name for now).
  - Scratch: usage is anonymous; providers (buffers) have an identifier, for per-buffer stats.
  - Performance: static zones, stack-based hierarchy.
- Assert is independent of logging.
- Plain global pointer for assert and logging.
- Scratch:
  - Service content is a mem arena pointer, no function pointers. Current allocation pointer is per-thread.
  - Arenas are set and restored manually (rare; possibly one big arena until usage stats are wanted).
  - `ptr = SCRATCH_ALLOC(size)`, `SCRATCH_FREE(ptr)`. No RAII. Caps-named inline functions, not macros.
  - Allocation record is a header in the arena, before the returned memory. Free asserts `ptr` is the latest allocation (all builds).
  - Default alignment 16, second function for other values. Header is 32 bytes on x64 and wasm32.
  - World init uses the caller's current scratch arena.
  - `SCRATCH_PUSH`: grows an allocation step by step.
  - Arena size: large enough for all expected cases, or computed from parameters (e.g. world size for world init). Current sizes are for testing.

## Tasks

- [DONE] Service format and imprint.
- [DONE] Assert service (Win32 exe, server DLL, web client).
- [DONE] Logging service, same programs, with own typed formatter. Web client prints to the browser console.
- Logging categories and filtering. Component names are part of the message text until then.
- [WIP] Scratch memory: implemented and reviewed, awaiting build / test.
- Performance counters.
- Later, when needed: memory tracking, client view modes.

## Next step

Build and hand-test the scratch review fixes (large-map world init on server and web client).
