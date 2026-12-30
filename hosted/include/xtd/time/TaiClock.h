#pragma once
#include "xtd/StdHeaders.h"

#include "xtd/time/Duration.h"
#include "xtd/time/TimePoint.h"
#include "xtd/time/UtcClock.h"

namespace xtd::time {
    
    struct TaiClock {
        using ValueType     = int64_t;
        using Period        = xtd::time::Nano;
        using Duration      = xtd::time::Duration<ValueType, Period>;
        using TimePoint     = xtd::time::TimePointBase<TaiClock, Duration>;
        static constexpr bool isSteady = false;
        static constexpr int64_t taiEpochAdjustS = 378'691'210;

        static TimePoint now() noexcept { return fromUtc(UtcClock::now()); }

        static UtcClock::TimePoint toUtc(const TimePoint& tp) noexcept {
            return UtcClock::TimePoint(UtcClock::Duration(
                tp.timeSinceEpoch().count() - taiEpochAdjustS * 1'000'000'000));
        }
        static TimePoint fromUtc(const UtcClock::TimePoint& tp) noexcept {
            return TimePoint(Duration(
                tp.timeSinceEpoch().count() + taiEpochAdjustS * 1'000'000'000));
        }
    };
}