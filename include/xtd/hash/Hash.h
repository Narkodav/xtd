#pragma once
#include "xtd/containers/StringView.h"
#include "xtd/containers/Traits.h"
#include "xtd/containers/Pair.h"
#include "xtd/containers/Tuple.h"
#include "xtd/debug/Checks.h"
#include "xtd/Macros.h"
#include "xtd/Concepts.h"

#include <cstddef>
#include <type_traits>

namespace xtd::hash {

    // ---------------------------------------------------------------------------
    // Primitives
    // ---------------------------------------------------------------------------
namespace detail {
    inline constexpr uint64_t kGolden = 0x9e3779b97f4a7c15ull;  // 2^64 / phi
    inline constexpr uint64_t k0 = 0xa0761d6478bd642full;
    inline constexpr uint64_t k1 = 0xe7037ed1a0b428dbull;
    inline constexpr uint64_t k2 = 0x8ebc6af09c88c6e3ull;
    inline constexpr uint64_t k3 = 0x589965cc75374cc3ull;
    
    // 64x64 -> 128 multiply, folded to 64 bits (hi ^ lo). The workhorse of fast hashes.
    inline uint64_t mum(uint64_t a, uint64_t b) noexcept {
    #if defined(__SIZEOF_INT128__)
        const __uint128_t r = static_cast<__uint128_t>(a) * b;
        return static_cast<uint64_t>(r) ^ static_cast<uint64_t>(r >> 64);
    #elif defined(XTD_COMPILER_MSVC) && !defined(XTD_COMPILER_CLANG)
        uint64_t hi;
        const uint64_t lo = _umul128(a, b, &hi);
        return lo ^ hi;
    #else
        const uint64_t aLo = static_cast<uint32_t>(a), aHi = a >> 32;
        const uint64_t bLo = static_cast<uint32_t>(b), bHi = b >> 32;
        const uint64_t loLo = aLo * bLo, hiLo = aHi * bLo, loHi = aLo * bHi, hiHi = aHi * bHi;
        const uint64_t cross = (loLo >> 32) + static_cast<uint32_t>(hiLo) + loHi;
        const uint64_t hi = (hiLo >> 32) + (cross >> 32) + hiHi;
        const uint64_t lo = (cross << 32) | static_cast<uint32_t>(loLo);
        return lo ^ hi;
    #endif
    }
    inline uint64_t read64(const unsigned char* p) noexcept { uint64_t v; std::memcpy(&v, p, 8); return v; }
    inline uint64_t read32(const unsigned char* p) noexcept { uint32_t v; std::memcpy(&v, p, 4); return v; }
}

    // Full-avalanche 64-bit finalizer (splitmix64). Every input bit affects every output bit.
    constexpr uint64_t mix64(uint64_t x) noexcept {
        x ^= x >> 30; x *= 0xbf58476d1ce4e5b9ull;
        x ^= x >> 27; x *= 0x94d049bb133111ebull;
        x ^= x >> 31;
        return x;
    }
    
    // One multiply + fold. Cheaper than mix64; good for "mostly random" or sequential integers.
    constexpr uint64_t fibonacci(uint64_t x) noexcept {
        const uint64_t h = x * detail::kGolden;
        return h ^ (h >> 32);  // low bits get the good high bits; top bits are already good
    }
    
    // Order-dependent combine of an accumulated hash with a new one.
    inline uint64_t combine(uint64_t seed, uint64_t h) noexcept {
        return detail::mum(seed ^ detail::k1, h ^ detail::k2) + detail::kGolden;
    }
    
    // Hash arbitrary bytes, 8 bytes per step. Fast for short and medium strings.
    inline uint64_t hashBytes(const void* data, size_t n, uint64_t seed = 0) noexcept {
        using namespace detail;
        const auto* p = static_cast<const unsigned char*>(data);
        const size_t len = n;
        uint64_t h = seed ^ k0;
    
        while (n > 8) {
            h = mum(read64(p) ^ k1, h ^ k2);
            p += 8;
            n -= 8;
        }
    
        uint64_t w = 0;  // tail: 0..8 bytes, read with overlapping loads (no branches on exact length)
        if (n >= 4)      w = (read32(p) << 32) | read32(p + n - 4);
        else if (n > 0)  w = (uint64_t(p[0]) << 16) | (uint64_t(p[n >> 1]) << 8) | p[n - 1];
    
        return mum(k3 ^ len, mum(w ^ k1, h ^ k2));
    }
    
    // Constexpr FNV-1a followed by a finalizer. Slower on long inputs, but usable at compile time
    // (e.g. switch over string literals, static registries).
    constexpr uint64_t fnv1a(xtd::containers::StringView s) noexcept {
        uint64_t h = 0xcbf29ce484222325ull;
        for (const char c : s) {
            h ^= static_cast<unsigned char>(c);
            h *= 0x100000001b3ull;
        }
        return mix64(h);
    }
    
    // ---------------------------------------------------------------------------
    // Strategies
    // ---------------------------------------------------------------------------
    
    // 1. Identity: ONLY for keys that are already uniformly random (hashes, UUIDs, random IDs).
    //    Fastest possible, but sequential or aligned keys will cluster badly.
    struct IdentityHash {
        template<std::integral T>
        constexpr uint64_t operator()(T v) const noexcept { return static_cast<uint64_t>(v); }
    };
    
    // 2. Fibonacci: sequential / strided integers, small-key sets where speed matters most.
    //    One multiply. Weaker than mix64 against adversarial or heavily structured keys.
    struct FibonacciHash {
        template<typename T> requires (std::integral<T> || std::is_enum_v<T>)
        constexpr uint64_t operator()(T v) const noexcept { return fibonacci(static_cast<uint64_t>(v)); }
    };
    
    // 3. Full mix: default for integers and enums. Robust against any key pattern.
    struct Mix64Hash {
        template<typename T> requires (std::integral<T> || std::is_enum_v<T>)
        constexpr uint64_t operator()(T v) const noexcept { return mix64(static_cast<uint64_t>(v)); }
    };
    
    // 4. Pointers: low bits are always zero from alignment, so drop them, then one multiply.
    template<size_t alignment = 3, typename FurtherHash = FibonacciHash>
    struct PointerHash {
        XTD_NO_UNIQUE_ADDRESS FurtherHash _hash;
        uint64_t operator()(const volatile void* p) const noexcept {
            return _hash(reinterpret_cast<uintptr_t>(p) >> alignment);
        }
    };
    
    // 5. Floating point: +0.0 == -0.0 must hash equal, and all NaNs get one fixed hash.
    struct FloatHash {
        template<xtd::concepts::FloatingPoint F>
        uint64_t operator()(F v) const noexcept {
            static_assert(sizeof(F) <= 8, "long double is not supported");
            if (v == F(0)) v = F(0);                           // folds -0.0 into +0.0
            if (std::isnan(v)) return mix64(0x7ff8000000000000ull);
            if constexpr (sizeof(F) == 4) return mix64(std::bit_cast<uint32_t>(v));
            else                          return mix64(std::bit_cast<uint64_t>(v));
        }
    };
    
    // 6. Strings / byte ranges: transparent, so std::string and std::string_view hash identically
    //    and heterogeneous lookup works.
    struct StringHash {
        uint64_t operator()(xtd::containers::StringView s) const noexcept { return hashBytes(s.data(), s.size()); }
    };
    
    // 7. Compile-time capable string hash (see fnv1a).
    struct FnvStringHash {
        constexpr uint64_t operator()(xtd::containers::StringView s) const noexcept { return fnv1a(s); }
    };
    
    // 8. Adapter: fixes weak hashers (std::hash<int> is the identity on libstdc++ and MSVC)
    //    by running their output through the finalizer.
    template<typename Inner>
    struct Avalanche {
        XTD_NO_UNIQUE_ADDRESS Inner inner{};
        template<typename T>
        uint64_t operator()(const T& v) const noexcept(noexcept(inner(v))) {
            return mix64(static_cast<uint64_t>(inner(v)));
        }
    };
    
    // 9. Seeded: per-table random seed against hash flooding. Not cryptographic.
    template<typename Inner>
    struct Seeded {
        XTD_NO_UNIQUE_ADDRESS Inner inner{};
        uint64_t seed = 0;
        Seeded() = default;
        explicit Seeded(uint64_t s) : seed(s) {}
        template<typename T>
        uint64_t operator()(const T& v) const noexcept(noexcept(inner(v))) {
            return mix64(static_cast<uint64_t>(inner(v)) ^ seed);
        }
    };
    
    // 10. Default hash
    template<typename T>
    struct Hash;

    template<xtd::concepts::Integral T>
    struct Hash<T> : public Mix64Hash {};

    template<xtd::concepts::FloatingPoint T>
    struct Hash<T> : public FloatHash {};

    template<xtd::concepts::Pointer T>
    struct Hash<T> : public PointerHash<> {};

    template<typename T>
    requires xtd::concepts::Convertible<const T&, xtd::containers::StringView>
    struct Hash<T> : public StringHash {};

    template<typename A, typename B>
    struct Hash<xtd::containers::Pair<A, B>> {
        XTD_NO_UNIQUE_ADDRESS Hash<A> a;
        XTD_NO_UNIQUE_ADDRESS Hash<B> b;
        uint64_t operator()(const xtd::containers::Pair<A, B>& p) const noexcept {
            return combine(combine(detail::kGolden, a(p.first)), b(p.second));
        }
    };

    template<typename... Ts>
    struct Hash<xtd::containers::Tuple<Ts...>> {
        XTD_NO_UNIQUE_ADDRESS  xtd::containers::Tuple<Hash<Ts>...> hashes;
        uint64_t operator()(const xtd::containers::Tuple<Ts...>& t) const noexcept {
            uint64_t hash = detail::kGolden;
            t.apply([&]<size_t>(auto&& value){ hash = combine(hash, value); });
            return hash;
        }
    };
}