// Declaration file for the assertions core program service.

#ifndef CORE_SERVICE_ASSERTION_INCLUDED
#define CORE_SERVICE_ASSERTION_INCLUDED

#include "../std_types.h"

// Each function receives the bound struct, so a program can derive from it to carry the state its functions need.
extern struct CORE_SERVICE_ASSERTION
{
    // Longest formatted assert message, terminator included.
    static constexpr ui32 MESSAGE_MAX_SIZE = 1024;

    // Exit function used by ASSERT macro.
    void (*ASSERT_EXIT_FUNC)(CORE_SERVICE_ASSERTION& service);
    // Message function used by the ASSERT macros. Receives the finished message.
    void (*ASSERT_MSG_FUNC)(CORE_SERVICE_ASSERTION& service, const char* assertMsg, const char* filename, ui32 line);

} *_CORE_SERVICE_ASSERTION_PTR;

// A message without arguments is reported as-is, never formatted.
static inline void _assert_report(const char* filename, ui32 line, const char* msg)
{
    if (_CORE_SERVICE_ASSERTION_PTR != nullptr && _CORE_SERVICE_ASSERTION_PTR->ASSERT_MSG_FUNC != nullptr)
        _CORE_SERVICE_ASSERTION_PTR->ASSERT_MSG_FUNC(*_CORE_SERVICE_ASSERTION_PTR, msg, filename, line);
}

// With arguments, the message is formatted first. Defined at the end of string.h, once the formatter exists.
template<typename... args_types>
static void _assert_report(const char* filename, ui32 line, const char* format, const args_types&... args);

#if __clang__
#define _assert_break() __builtin_trap()
#if __has_builtin(__builtin_verbose_trap)
#define _assert_break_verbose(msg) __builtin_verbose_trap("", msg)
#else
#define _assert_break_verbose(msg) __builtin_trap()
#endif

#else
#define _assert_break() *((void*)NULL) = 0
#define _assert_break_verbose(msg) _assert_break()
#endif

#define ASSERT(exp)  \
    if (!(exp)) \
    { \
        _assert_report(__FILE_NAME__, __LINE__, #exp); \
        if (_CORE_SERVICE_ASSERTION_PTR != nullptr && _CORE_SERVICE_ASSERTION_PTR->ASSERT_EXIT_FUNC != nullptr) \
            _CORE_SERVICE_ASSERTION_PTR->ASSERT_EXIT_FUNC(*_CORE_SERVICE_ASSERTION_PTR); \
        else \
            _assert_break(); \
    }

#define ASSERT_MSG(exp, fail_msg, ...) \
    if (!(exp)) \
    {			\
        _assert_report(__FILE_NAME__, __LINE__, fail_msg, ##__VA_ARGS__); \
        if (_CORE_SERVICE_ASSERTION_PTR != nullptr && _CORE_SERVICE_ASSERTION_PTR->ASSERT_EXIT_FUNC != nullptr) \
            _CORE_SERVICE_ASSERTION_PTR->ASSERT_EXIT_FUNC(*_CORE_SERVICE_ASSERTION_PTR); \
        else \
            _assert_break_verbose(fail_msg); \
    }

#endif // CORE_SERVICE_ASSERTION_INCLUDED
