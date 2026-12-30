#pragma once
#include "xtd/StdHeaders.h"

namespace xtd::debug {
    struct CheckFailure {
        const char* kind;
        const char* expression;
        const char* message;
        std::source_location location;
    };

    template<typename E>
    struct RequireFailure {
        using ErrorType = E;
        const char* kind;
        const char* expression;
        const char* message;
        std::source_location location;
    };
}