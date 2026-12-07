# WEB CLIENT FRONT: TYPESCRIPT ARCHITECTURE

How the TypeScript of the web client is organized. See *../front.imprint.md* for how it gets built.

## Layers

- *backend.ts* is the only file that knows about the wasm backend (exports, memory layouts). Everything else sees plain JS values.
  Structures read at fixed offsets mirror the C++ ones by hand: keep both in sync.

- *main.ts* owns the lifecycle of the app: start-up order, the websocket, backend match start / end, canvas visibility.
  It hands every server message to the backend. It does not decide what the player sees or can do.

- *core.ts* holds the shared basics: frame loop, match joined / ended callbacks, message sending, and the Mode system (below).
- *modes/* decides what the player sees and can do at any moment. See below.
- *render.ts* draws the match from the backend's render state and a configuration object. It never decides what to show.
  It orchestrates the entity modules: loops, visibility, hit-testing, army grouping and draw order stay in it.
- *entities/* holds one leaf module per entity type (settlement, army, caravan, worker, engagement). Each gives a *<TYPE>_RENDER_CONFIG* where it has tunables,
  a *<type>_screen_size* and a *draw_<type>* for ONE entity, from the shared *EntityRenderEnv* (*entities/entity_render_env.ts*).
  They never import *render.ts* at runtime (types only), and they never loop over entities: *render.ts* decides what to draw and when.
- *ui/* holds the interface, one module per major element (*ui_element_<name>.ts*). Static markup lives in *web/index.html* (one page for the whole flow: login, lobby list, lobby, match).
  A module is the bridge between its own static DOM elements, found once when it initializes, and the logic of the modes. Nothing is generic or data-driven:
  every field is a static element the module shows, hides and fills. Only genuine lists are built in code, from a template element.
  A module initializes itself when imported, so it exists only if something imports it (normally its owning mode). It exports a state type (plain facts: the module writes the texts and colors),
  *submit(state | null)* (null hides the whole module; hiding a single element is part of the state), and typed events (*on(event, callback)*, *ui_events.ts*) for the user's actions.
  Modules never send input commands or switch modes: the mode that owns a module subscribes to its events on entry, unsubscribes on exit, builds the state from the backend and submits it,
  and hides the module on exit. A child mode may take over a module by submitting its own state; the parent submits its own again on resume.
  Hotkeys are handled by the modes in their own *on_key_down*, not by the modules. Keys typed in an input field never reach the modes.
  The bottom of the match screen is the bottom section, a three part grid: player state (left), the entity frame (center), action bar (right).
  The entity frame (title and owner) holds one panel module per entity type, and the panel to show is chosen in one place, in *ui/inspection/inspect_entity.ts*. See *ui/inspection/*.
  Entity data reaches the interface only through *query_entity* (*gdo.ts*): the entity's properties, plus *extra* for data the web layer builds for the UI.

- *input.ts* is a library plus the DOM listener registration. It forwards clicks, keys and Escape to the modes
  and holds input state (selection, held keys, camera input) and the generic command functions (*send_command*, *is_command_valid*).
  It knows no command by name: modes build and send their commands themselves, by command name and property name (see Game Data Objects in the C++ web client sources).
- *camera.ts* is the frontend camera.

## Modes

A mode is an object of a class extending *Mode* (*core.ts*), parameterized through its constructor. Modes live in a stack in *core.ts*.
The bottom one is the base mode, which cannot be escaped out of. *start_mode_stack* replaces the whole stack with a new base,
*push_mode(mode, parent)* enters a child mode, *pop_mode* returns to the previous one (Escape does this by default), *replace_top_mode* swaps the top.
*push_mode* takes the mode that is starting the new one as parent: every mode above the parent is popped first (one at a time, through the normal exit path,
without Escape handling), then the new mode is pushed directly on the parent. A mode therefore never stacks on top of a sibling.

### Events

Modes override what they need on *Mode*: entry, exit, suspended (a child was pushed above), resumed (the child above was popped),
frame update, click, context menu, key down, escape.
Modes never see network messages: they read the resulting match state from the backend, so that singleplayer and multiplayer share the same flow.
- Input events (click, context menu, key down, escape) are offered to the modes **from the top of the stack down**. A handler returns true if it handled the event,
  which stops the dispatch. The default handlers return false, so the event falls through to the mode below (Escape defaults to popping the mode and returns true).
  A mode handles only the inputs it owns (its exit key, its clicks) and returns false for the rest: to switch to a sibling mode, the key falls through to the parent,
  which pushes the other mode.
- Frame updates go to **every mode of the stack, bottom first**.
  Parents keep running while a child is on top. They know their children, so they adapt using *is_top* (kept by the stack, read-only for modes)
  and the suspended / resumed events.
- Because frame updates run bottom first, a child's frame update has the last word on shared state (e.g. render config).

### Rules for writing modes

- A mode sets up what it needs in entry (or resumed) and undoes it in exit (or suspended). Whatever it shows, it hides.
- A mode drives the screen only through: the render config in *render.ts*, the *ui/* functions, and *input.ts* senders.
  It does not touch the DOM or canvas directly.
- Entering and leaving modes follows state when it can. A parent pushes its child when the state says so
  (e.g. a settlement is selected), and the child pops itself when the state stops saying so, rather than relying on every click path.
- Behavior shared by several modes (e.g. left click selection) lives in the lowest mode that owns it (Main play) and reaches the others by fallthrough.
  General helpers several modes need (e.g. ownership checks in *main.ts*) live outside *modes/*, not copied.
- A mode sends the commands for the orders it owns itself (e.g. Army selected sends move and attack on right click).
- A mode that must not be left (base modes, and the modes right above them) overrides Escape to do nothing.
- Hotkeys must stay clear of the camera keys (WASD, arrows, numpad + and -). A hotkey that enters a mode is also passed to it so it can leave with it.
- To know if a command would be accepted before sending it, ask the backend (it reuses the server's validity checks)
  instead of re-implementing the rules in TypeScript.

## Render configuration

*RENDER_CONFIG* in *render.ts* is a plain object modes mutate: which layers and entity types are drawn, ownership tint,
the outlined entity, the path preview, overlay dots. Defaults draw the full game view. Add a field there when a mode needs a new way to
change the picture, instead of letting *render.ts* read mode or input state.
Per-type defaults live in each *entities/* module and are spread into *RENDER_CONFIG*.

## Practical notes

- The web server preloads every file under the web root into memory and only reloads them on a server hot reload.
  It has a maximum file count: adding TypeScript files adds served files. The deployment copy never deletes files, so stale ones pile up.
- The browser may serve cached modules after a redeploy: hard reload when changes seem to have no effect.
