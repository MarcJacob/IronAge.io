// Declaration file for the logging core program service.

#ifndef CORE_SERVICE_LOGGING_INCLUDED
#define CORE_SERVICE_LOGGING_INCLUDED

struct ia_string_view;

// @TODO(Marc): Transfer a bunch of messaging features like message categories here.
extern struct CORE_SERVICE_LOGGING
{
    // Standard debug message function.
    void (*DEBUG_MSG_FUNC)(CORE_SERVICE_LOGGING& service, const ia_string_view& msg);

    // Formatted debug message function.
    void (*DEBUG_MSGF_FUNC)(CORE_SERVICE_LOGGING& service, const ia_string_view& msg, ...);

} *_CORE_SERVICE_LOGGING_PTR;  // Globally-declared pointer to handler for debug logging per-module.
                            // Must be assigned for logs to work.

#define DEBUG_LOG(msg)                              \
{                                                   \
    if (_CORE_SERVICE_LOGGING_PTR != nullptr && _CORE_SERVICE_LOGGING_PTR->DEBUG_MSG_FUNC != nullptr) \
    {                                               \
        _CORE_SERVICE_LOGGING_PTR->DEBUG_MSG_FUNC(*_CORE_SERVICE_LOGGING_PTR, msg);    \
    }                                               \
}

#define DEBUG_LOGF(format, ...)                                         \
{                                                                       \
    if (_CORE_SERVICE_LOGGING_PTR != nullptr && _CORE_SERVICE_LOGGING_PTR->DEBUG_MSGF_FUNC != nullptr) \
    {                                                                   \
        _CORE_SERVICE_LOGGING_PTR->DEBUG_MSGF_FUNC(*_CORE_SERVICE_LOGGING_PTR, format, __VA_ARGS__);   \
    }                                                                   \
}

#endif // CORE_SERVICE_LOGGING_INCLUDED
