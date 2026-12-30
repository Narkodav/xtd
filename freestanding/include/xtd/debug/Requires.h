#pragma once
#include "xtd/StdHeaders.h"
#include "xtd/Macros.h"
#include "xtd/debug/Traits.h"

// Require has its own header because it's includes depend on verification

#if __has_include(<xtd/config/Require.h>)
    #include <xtd/config/Require.h>
#elif __has_include(<xtd/config/Require.hpp>)
    #include <xtd/config/Require.hpp>
#else
    // Just copy verify behaviour on freestanding builds
namespace xtd::debug {
    template<typename ErrorType>
    constexpr void failRequire(RequireFailure<ErrorType> f) {
        fail({f.kind, f.expression, f.message, f.location});
    }
}
#endif

namespace xtd::debug {

    template<typename ErrorType>
    constexpr void require(bool expression, const char* exprString, const char* message, std::source_location loc = std::source_location::current()) {
        if(expression) return;

        failRequire<ErrorType>({"Requirement", exprString, message, loc});

        // // Hand rolled formatting since the Formatter depends on this

        // char buffer[4096]; // 4 KiB can fit even on a small kernel stacks, user process stacks are usually megabytes big

        // char* it = buffer;
        // char* end = buffer + 4096;

        // it = xtd::utility::copyStr(it, end, "Requirement \"");
        // it = xtd::utility::copyStr(it, end, exprString);
        // it = xtd::utility::copyStr(it, end, "\" not met at ");
        // it = xtd::utility::copyStr(it, end, loc.file_name());
        // it = xtd::utility::copyStr(it, end, ":");
        // it = xtd::utility::toChars<false>(it, end, loc.line());
        // it = xtd::utility::copyStr(it, end, " in ");
        // it = xtd::utility::copyStr(it, end, loc.function_name());
        // it = xtd::utility::copyStr(it, end, ", \"");
        // it = xtd::utility::copyStr(it, end, message);
        // it = xtd::utility::copyStr(it, end, "\"");
        // if(it == end) {
        //     *it = 0;
        //     *(it-1) = '.';
        //     *(it-2) = '.';
        //     *(it-3) = '.';
        // } else {
        //     *it = 0;
        // }

        // throw ErrorType(buffer);
    }
}

#define XTD_DEBUG_REQUIRE(expr, msg, err)       (::xtd::debug::require<err>((expr), #expr, "" msg, std::source_location::current()))

