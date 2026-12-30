#pragma once
#include "xtd/StdHeaders.h"

#include "xtd/time/Duration.h"

namespace xtd::time {

    template<typename C, typename Dur = typename C::Duration>
    class TimePointBase {
    public:
        using Clock     = C;
        using Duration  = Dur;
        using ValueType = typename Duration::ValueType;
        using Period    = typename Duration::Period;

    private:
        Duration _sinceEpoch;

    public:
        constexpr TimePointBase() = default;
        constexpr explicit TimePointBase(const Dur& d) : _sinceEpoch(d) {}

        // widening conversion from another TimePointBase of the SAME clock,
        // gated the same way Duration's converting ctor is
        template<typename Dur2>
        requires(std::is_convertible_v<Dur2, Duration>)
        constexpr TimePointBase(const TimePointBase<Clock, Dur2>& other) : _sinceEpoch(other.timeSinceEpoch()) {}

        constexpr Duration timeSinceEpoch() const { return _sinceEpoch; }

        // cast-like unary transform -> member
        template<typename ToTimePoint>
        constexpr ToTimePoint to() const {
            static_assert(std::is_same_v<typename ToTimePoint::Clock, Clock>,
                "to<>() only converts durations within the same clock; use clock_cast for cross-clock conversion");
            return ToTimePoint(_sinceEpoch.template to<typename ToTimePoint::duration>());
        }

        constexpr TimePointBase& operator+=(const Dur& d) { _sinceEpoch += d; return *this; }
        constexpr TimePointBase& operator-=(const Dur& d) { _sinceEpoch -= d; return *this; }

        static constexpr TimePointBase min() { return TimePointBase(Dur::min()); }
        static constexpr TimePointBase max() { return TimePointBase(Dur::max()); }
    };

    template<typename Clock, typename Dur1, typename Dur2>
    constexpr auto operator-(const TimePointBase<Clock, Dur1>& lhs, const TimePointBase<Clock, Dur2>& rhs) {
        return lhs.timeSinceEpoch() - rhs.timeSinceEpoch();
    }

    template<typename Clock, typename Dur, typename Rep2, typename Period2>
    constexpr auto operator+(const TimePointBase<Clock, Dur>& tp, const Duration<Rep2, Period2>& d) {
        return TimePointBase<Clock, Dur>(tp.timeSinceEpoch() + d);
    }

    template<typename Clock, typename Dur, typename Rep2, typename Period2>
    constexpr auto operator+(const Duration<Rep2, Period2>& d, const TimePointBase<Clock, Dur>& tp) {
        return TimePointBase<Clock, Dur>(tp + d);
    }

    template<typename Clock, typename Dur, typename Rep2, typename Period2>
    constexpr auto operator-(const TimePointBase<Clock, Dur>& tp, const Duration<Rep2, Period2>& d) {
        return TimePointBase<Clock, Dur>(tp.timeSinceEpoch() - d);
    }

    template<typename Clock, typename Dur1, typename Dur2>
    constexpr auto operator==(const TimePointBase<Clock, Dur1>& lhs, const TimePointBase<Clock, Dur2>& rhs) {
        return lhs.timeSinceEpoch() == rhs.timeSinceEpoch();
    }
    template<typename Clock, typename Dur1, typename Dur2>
    constexpr auto operator!=(const TimePointBase<Clock, Dur1>& lhs, const TimePointBase<Clock, Dur2>& rhs) {
        return lhs.timeSinceEpoch() != rhs.timeSinceEpoch();
    }
    template<typename Clock, typename Dur1, typename Dur2>
    constexpr auto operator<=(const TimePointBase<Clock, Dur1>& lhs, const TimePointBase<Clock, Dur2>& rhs) {
        return lhs.timeSinceEpoch() <= rhs.timeSinceEpoch();
    }
    template<typename Clock, typename Dur1, typename Dur2>
    constexpr auto operator>=(const TimePointBase<Clock, Dur1>& lhs, const TimePointBase<Clock, Dur2>& rhs) {
        return lhs.timeSinceEpoch() >= rhs.timeSinceEpoch();
    }
    template<typename Clock, typename Dur1, typename Dur2>
    constexpr auto operator<(const TimePointBase<Clock, Dur1>& lhs, const TimePointBase<Clock, Dur2>& rhs) {
        return lhs.timeSinceEpoch() < rhs.timeSinceEpoch();
    }
    template<typename Clock, typename Dur1, typename Dur2>
    constexpr auto operator>(const TimePointBase<Clock, Dur1>& lhs, const TimePointBase<Clock, Dur2>& rhs) {
        return lhs.timeSinceEpoch() > rhs.timeSinceEpoch();
    }
}