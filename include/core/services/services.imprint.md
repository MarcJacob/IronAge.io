# PROGRAM SERVICES

A service is functionality that code anywhere can use, but that ties into a resource or endpoint only the running program knows (console, break into debugger...).
Services are the one exception to the "no global state" rule: one global pointer per service, and nothing else.

## Format

- A service is a struct of function pointers, plus the global pointer to it. Constants every implementation must respect live in the struct.
- Each function receives the struct itself, so a program can derive from it to carry the state its functions need.
- Code uses a service through its macros, never through the pointer.

## Definition

Services are implemented at the module level: every executable and every library defines its own services.

## Core services

The services declared in this folder are core services. Core and Common code expect them to work everywhere,
so every program using that code must define them and bind them before first use.

## Rules

- A service must have strictly defined behavior based on inputs and parameters, to ensure determinism between programs and machines.
- Be careful with dependencies from one service to another: a service may be needed while another is failing or not bound yet.

## Adding a core service

Declare it in this folder, include it in *core/program_services.h*, add it to *CORE_SERVICES_INITIALIZED*, then define and bind it in every program.
