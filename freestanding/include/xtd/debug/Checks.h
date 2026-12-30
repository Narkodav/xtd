#pragma once
#include "xtd/StdHeaders.h"
#include "xtd/Macros.h"
#include "xtd/debug/Traits.h"

#if __has_include(<xtd/config/Checks.h>)
    #include <xtd/config/Checks.h>
#elif __has_include(<xtd/config/Checks.hpp>)
    #include <xtd/config/Checks.hpp>
#else
    #error "Provide <xtd/config/Checks.h> defining [[noreturn]] void xtd::debug::fail(const CheckFailure& failure) noexcept"
#endif

namespace xtd::debug {
    constexpr void alwaysVerify(bool expression, const char* exprString, const char* message, std::source_location loc = std::source_location::current()) {
        if(expression) return;
        fail({"Mandatory verification", exprString, message, loc});
        XTD_BUILTIN_TRAP();
    }

    constexpr void verify(bool expression, const char* exprString, const char* message, std::source_location loc = std::source_location::current()) {
        if(expression) return;
        // Non need for a constexpr branch because if the expression passes this branch isn't compiled anyway, non constexpr
        fail({"Verification", exprString, message, loc});
        XTD_BUILTIN_TRAP();
    }
}

#define XTD_DEBUG_ALWAYS_VERIFY(expr, msg)      (::xtd::debug::alwaysVerify((expr), #expr, msg, std::source_location::current()))

#ifndef NDEBUG
#define XTD_DEBUG_VERIFY(expr, msg)             (::xtd::debug::verify((expr), #expr, msg, std::source_location::current()))
#else
#define XTD_DEBUG_VERIFY(expr, msg)             ((void)0)
#endif

