#pragma once
#include "xtd/time/Duration.h"
#include "xtd/time/TimePoint.h"
#include "xtd/time/UtcClock.h"

#include <cstdint>
#include <limits>

namespace xtd::time {
    struct GpsClock {
        using ValueType     = int64_t;
        using Period        = Nano;
        using Duration      = Duration<ValueType, Period>;
        using TimePoint     = TimePointBase<GpsClock, Duration>;
        static constexpr bool isSteady = false;
        static constexpr int64_t gpsEpochAdjustS = -315'964'809;

        static TimePoint now() noexcept { return fromUtc(UtcClock::now()); }

        static UtcClock::TimePoint toUtc(const TimePoint& tp) noexcept {
            return UtcClock::TimePoint(UtcClock::Duration(
                tp.timeSinceEpoch().count() - gpsEpochAdjustS * 1'000'000'000));
        }
        static TimePoint fromUtc(const UtcClock::TimePoint& tp) noexcept {
            return TimePoint(Duration(
                tp.timeSinceEpoch().count() + gpsEpochAdjustS * 1'000'000'000));
        }
    };
}