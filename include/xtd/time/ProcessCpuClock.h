#pragma once
#include "xtd/StdHeaders.h"

#include "xtd/time/Duration.h"
#include "xtd/time/TimePoint.h"
#include "xtd/time/Detail.h"

namespace xtd::time {

    struct ProcessCpuClock {
        using ValueType     = int64_t;
        using Period        = Nano;
        using Duration      = Duration<ValueType, Period>;
        using TimePoint    = TimePointBase<ProcessCpuClock, Duration>;
        static constexpr bool isSteady = true;

        static TimePoint now() noexcept {
            return TimePoint(Duration(detail::osProcessCpuNs()));
        }
    };
}