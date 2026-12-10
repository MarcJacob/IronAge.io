// Declaration file for the logging core program service.

#ifndef CORE_SERVICE_LOGGING_INCLUDED
#define CORE_SERVICE_LOGGING_INCLUDED

#include "../std_types.h"

struct ia_string_view;

// @TODO(Marc): Transfer a bunch of messaging features like message categories here.
extern struct CORE_SERVICE_LOGGING
{
    // Longest message the service is expected to support. Implementations should size their buffers accordingly.
    static constexpr ui32 MESSAGE_MAX_SIZE = 1024;

    // Message function. Receives a finished message: formatting is done by the caller.
    void (*LOG_FUNC)(CORE_SERVICE_LOGGING& service, LOG_TYPE type, const ia_string_view& msg);

} *_CORE_SERVICE_LOGGING_PTR;  // Globally-declared pointer to handler for logging per-module.
                            // Must be assigned for logs to work.

#define LOG(type, msg)                              \
{                                                   \
    if (_CORE_SERVICE_LOGGING_PTR != nullptr && _CORE_SERVICE_LOGGING_PTR->LOG_FUNC != nullptr) \
    {                                               \
        _CORE_SERVICE_LOGGING_PTR->LOG_FUNC(*_CORE_SERVICE_LOGGING_PTR, type, msg);    \
    }                                               \
}

// Takes at least one argument (use LOG otherwise). Needs string.h where it is used.
#define LOGF(type, format, ...)                                         \
{                                                                       \
    static_mem_arena<CORE_SERVICE_LOGGING::MESSAGE_MAX_SIZE> logFormatMem; \
    LOG(type, ia_string_format(format, &logFormatMem, __VA_ARGS__));    \
}

#endif // CORE_SERVICE_LOGGING_INCLUDED
