#include <atomic>
#include <cstdint>

#include "xtd/platform/Utilities.h"

namespace xtd::threading {
    class Condition {
        std::atomic<uint32_t> seq_{0};
    public:
        template <class Lockable>
        void wait(Lockable& m) { // m is held on entry
            uint32_t s = seq_.load(std::memory_order_relaxed);
            m.unlock();
            xtd::platform::waitOnAddress(seq_, s); // sleeps only if seq_ still == s
            m.lock();
        }

        template <class Lockable, class Pred>
        void wait(Lockable& m, Pred pred) {
            while (!pred()) wait(m);
        }

        void notifyOne() {
            seq_.fetch_add(1, std::memory_order_release);
            xtd::platform::wakeByAddressSingle(seq_);
        }
        void notifyAll() {
            seq_.fetch_add(1, std::memory_order_release);
            xtd::platform::wakeByAddressAll(seq_);
        }
    };
}