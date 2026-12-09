// Declaration file for the assertions core program service.

#ifndef CORE_SERVICE_ASSERTION_INCLUDED
#define CORE_SERVICE_ASSERTION_INCLUDED

#include "../std_types.h"

// Each function receives the bound struct, so a program can derive from it to carry the state its functions need.
extern struct CORE_SERVICE_ASSERTION
{
    // Exit function used by ASSERT macro.
    void (*ASSERT_EXIT_FUNC)(CORE_SERVICE_ASSERTION& service);
    // Message & Exit function used by ASSERT_MSG macro.
    void (*ASSERT_MSG_FUNC)(CORE_SERVICE_ASSERTION& service, const char* assertMsg, const char* filename, ui32 line, ...);

} *_CORE_SERVICE_ASSERTION_PTR;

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
        if (_CORE_SERVICE_ASSERTION_PTR != nullptr && _CORE_SERVICE_ASSERTION_PTR->ASSERT_MSG_FUNC != nullptr) \
            _CORE_SERVICE_ASSERTION_PTR->ASSERT_MSG_FUNC(*_CORE_SERVICE_ASSERTION_PTR, #exp,__FILE_NAME__, __LINE__); \
        if (_CORE_SERVICE_ASSERTION_PTR != nullptr && _CORE_SERVICE_ASSERTION_PTR->ASSERT_EXIT_FUNC != nullptr) \
            _CORE_SERVICE_ASSERTION_PTR->ASSERT_EXIT_FUNC(*_CORE_SERVICE_ASSERTION_PTR); \
        else \
            _assert_break(); \
    }

#define ASSERT_MSG(exp, fail_msg, ...) \
    if (!(exp)) \
    {			\
        if (_CORE_SERVICE_ASSERTION_PTR != nullptr && _CORE_SERVICE_ASSERTION_PTR->ASSERT_MSG_FUNC != nullptr) \
            _CORE_SERVICE_ASSERTION_PTR->ASSERT_MSG_FUNC(*_CORE_SERVICE_ASSERTION_PTR, fail_msg,__FILE_NAME__, __LINE__); \
        if (_CORE_SERVICE_ASSERTION_PTR != nullptr && _CORE_SERVICE_ASSERTION_PTR->ASSERT_EXIT_FUNC != nullptr) \
            _CORE_SERVICE_ASSERTION_PTR->ASSERT_EXIT_FUNC(*_CORE_SERVICE_ASSERTION_PTR); \
        else \
            _assert_break_verbose(fail_msg); \
    }

#endif // CORE_SERVICE_ASSERTION_INCLUDED
