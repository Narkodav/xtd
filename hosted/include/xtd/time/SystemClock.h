#pragma once
#include "xtd/StdHeaders.h"

#include "xtd/time/Duration.h"
#include "xtd/time/TimePoint.h"
#include "xtd/time/Detail.h"

namespace xtd::time {

    // Models POSIX/Unix time: clock_gettime(CLOCK_REALTIME) / equivalent.
    // Always 86400 seconds/day by definition — leap seconds are absorbed by
    // repeating or smearing, never counted. This is NOT a linear count of
    // real elapsed seconds across a leap-second boundary.
    struct SystemClock {
        using ValueType     = int64_t;
        using Period        = xtd::time::Nano;
        using Duration      = xtd::time::Duration<ValueType, Period>;
        using TimePoint     = xtd::time::TimePointBase<SystemClock, Duration>;
        static constexpr bool isSteady = false;

        static TimePoint now() noexcept {
            return TimePoint(Duration(detail::osRealtimeNs()));
        }

        
    };
}