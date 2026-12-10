// Declaration file for core program services that exist across any IronAge codebase.
// Each service MUST be implemented & initialized appropriately and is assumed to be available anywhere in the codebase.

// A "Service" is defined as not only a set of usable functionality, but functionality that has to tie into some specific resource or endpoint
// defined by the program.
// Anytime a service is used, the user must ensure that, based on expectable behavior by the service, the end result will be the same when it
// comes to program execution / output. This is particularly important in the common parts of the codebase which must be deterministic.

#ifndef CORE_SERVICES_INCLUDED
#define CORE_SERVICES_INCLUDED

#include "services/assertions.h"
#include "services/logging.h"

#include "services/scratch_memory.h"

// Checks whether the core services have been initialized.
static inline bool CORE_SERVICES_INITIALIZED()
{
    bool assertionsInitialized = _CORE_SERVICE_ASSERTION_PTR != nullptr
        && _CORE_SERVICE_ASSERTION_PTR->ASSERT_MSG_FUNC != nullptr
        && _CORE_SERVICE_ASSERTION_PTR->ASSERT_EXIT_FUNC != nullptr;

    bool loggingInitialized = _CORE_SERVICE_LOGGING_PTR != nullptr
        && _CORE_SERVICE_LOGGING_PTR->LOG_FUNC != nullptr;

    bool scratchMemoryInitialized = _CORE_SERVICE_SCRATCH_MEMORY_PTR != nullptr
        && _CORE_SERVICE_SCRATCH_MEMORY_PTR->provider != nullptr;

    // ... Expand with new services as needed.

    return assertionsInitialized 
        && loggingInitialized
        && scratchMemoryInitialized;
}

#endif // CORE_SERVICES_INCLUDED
