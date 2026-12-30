#pragma once
#include "xtd/StdHeaders.h"
#include "xtd/Macros.h"
#include "xtd/debug/Traits.h"

namespace xtd::debug {
    [[noreturn]] inline void fail(const CheckFailure& f) noexcept {
        std::fprintf(stderr, "Runtime verification \"%s\" failed at %s:%d in %s\n, \"%s\"", 
            f.expression, f.location.file_name(), f.location.line(), f.location.function_name(), f.message);
        std::abort();
        XTD_BUILTIN_TRAP();
    }
}