#pragma once
#include "xtd/StdHeaders.h"
#include "xtd/debug/Checks.h"
#include "xtd/utility/Functions.h"
#include "xtd/utility/IntString.h"

namespace xtd::debug {
    template<typename ErrorType>
    constexpr void failRequire(RequireFailure<ErrorType> f) {
        // Hand rolled formatting since the Formatter depends on this

        char buffer[4096]; // 4 KiB can fit even on a small kernel stacks, user process stacks are usually megabytes big

        char* it = buffer;
        char* end = buffer + 4096;

        it = xtd::utility::copyStr(it, end, f.kind);
        it = xtd::utility::copyStr(it, end, " \"");
        it = xtd::utility::copyStr(it, end, f.expression);
        it = xtd::utility::copyStr(it, end, "\" not met at ");
        it = xtd::utility::copyStr(it, end, f.location.file_name());
        it = xtd::utility::copyStr(it, end, ":");
        it = xtd::utility::toChars<false>(it, end, f.location.line());
        it = xtd::utility::copyStr(it, end, " in ");
        it = xtd::utility::copyStr(it, end, f.location.function_name());
        it = xtd::utility::copyStr(it, end, ", \"");
        it = xtd::utility::copyStr(it, end, f.message);
        it = xtd::utility::copyStr(it, end, "\"");
        if(it == end) {
            *it = 0;
            *(it-1) = '.';
            *(it-2) = '.';
            *(it-3) = '.';
        } else {
            *it = 0;
        }

        throw ErrorType(buffer);
    }
}