#pragma once
#include "xtd/StdHeaders.h"

#include "xtd/containers/StringView.h"
#include "xtd/containers/String.h"
#include "xtd/containers/Span.h"
#include "xtd/containers/Pair.h"
#include "xtd/debug/Checks.h"
#include "xtd/math/Traits.h"
#include "xtd/math/Utilities.h"
#include "xtd/utility/Functions.h"
#include "xtd/utility/IntString.h"

// Intrinsic like helpers
namespace xtd::math {
	template<char... Cs>
	constexpr size_t overestimateByteSize() {
		// count significant digits (skip leading zeros and ' separators)
		// hex: 4 bits/digit, binary: 1, octal: 3
		// decimal: digits * xtd::utility::log2(10.0) + 1
		// then round up to a multiple of limb size

        if constexpr(sizeof...(Cs) <= 2) return sizeof(LimbType);
        else {
        char chars[] = { Cs... };
        size_t digits = 0;
        size_t i = 0;
        size_t base = 10;

        if(chars[0] == '0') {
            i = 2;
            if(chars[1] == 'b' || chars[1] == 'B') base = 2;
            else if(chars[1] == 'x' || chars[1] == 'X') base = 16;
            else if(chars[1] == 'o' || chars[1] == 'O') base = 8;
            else if(chars[1] == 'd' || chars[1] == 'D') base = 10;
            else { base = 8; i = 1; }
        }

        for(; i < (sizeof...(Cs)); ++i) {
            if(chars[i] == '\'') continue; // separator
            if(chars[i] != '0') break;
        }
        for(; i < (sizeof...(Cs)); ++i) {
            if(chars[i] == '\'') continue; // separator
            if(xtd::utility::getCharDigit<uint64_t>(chars[i]) >= base) break;
            ++digits;
        }
        if(digits == 0) return 1;

        // Always add a bit in case its signed
        const size_t bits = base == 16 ? digits * 4 + 1
                        : base == 8 ? digits * 3 + 1
                        : base == 2 ? digits + 1
                        : static_cast<size_t>(static_cast<double>(digits) * xtd::utility::log2(10.0)) + 1;

        return (bits - 1) / CHAR_BIT + 1;
        }
	};

    template<xtd::math::Integral Res, char... Cs>
    constexpr Res fromLiteralChars() {
        Res res;
        char chars[] = { Cs... };
        size_t size = sizeof...(Cs);
        size_t i = 0;
        uint64_t base = 10;
        
        if constexpr(xtd::utility::Numeric<Res>::sign()) {
            if(chars[i] == '-') {
                ++i; if(i >= size) return res;
                if(chars[i] == '0') {
                    ++i; if(i >= size) return res;
                    if(chars[i] == 'b' || chars[i] == 'B') { ++i; base = 2;  }
                    else if(chars[i] == 'o' || chars[i] == 'O') { ++i; base = 8;  }
                    else if(chars[i] == 'x' || chars[i] == 'X') { ++i; base = 16; }
                    else if(chars[i] == 'd' || chars[i] == 'D') { ++i; base = 10; }
                    else base = 8;
                    if(i >= size) return res;
                }
                while(i != size && (chars[i] == '0' || chars[i] == '\'')) ++i; // leading zeroes
                for(; i < size; ++i) {
                    if(chars[i] == '\'') continue;
                    auto d = xtd::utility::getCharDigit<Res>(chars[i]);
                    if(d >= base) return res;
                    res *= base;
                    res -= d;
                }
                return res;
            }
        }
        if(chars[i] == '+') { ++i; if(i >= size) return res; }
        if(chars[i] == '0') {
            ++i; if(i >= size) return res;
            if(chars[i] == 'b' || chars[i] == 'B') { ++i; base = 2;  }
            else if(chars[i] == 'o' || chars[i] == 'O') { ++i; base = 8;  }
            else if(chars[i] == 'x' || chars[i] == 'X') { ++i; base = 16; }
            else if(chars[i] == 'd' || chars[i] == 'D') { ++i; base = 10; }
            else base = 8;
            if(i >= size) return res;
        }
        while(i != size && (chars[i] == '0' || chars[i] == '\'')) ++i; // leading zeroes
        for(; i < size; ++i) {
            if(chars[i] == '\'') continue;
            auto d = xtd::utility::getCharDigit<Res>(chars[i]);
            if(d >= base) return res;
            res *= base;
            res += d;
        }
        return res;
    }

    template<typename Limb, size_t sizeDst, size_t sizeSrc>
    constexpr bool increment(xtd::containers::Span<Limb, sizeDst> dst, xtd::containers::Span<const Limb, sizeSrc> src, bool carry = 0) {
        size_t i = 0;
        if constexpr (sizeDst < sizeSrc) {
            for(; i < sizeDst; ++i) xtd::containers::tie(dst[i], carry) = xtd::math::addWithCarry(src[i], 0u, carry);
        } else {
            for(; i < sizeSrc; ++i) xtd::containers::tie(dst[i], carry) = xtd::math::addWithCarry(src[i], 0u, carry);
            for(; i < sizeDst; ++i) xtd::containers::tie(dst[i], carry) = xtd::math::addWithCarry(0u, 0u, carry);
        }
        return carry;
    }
    template<typename Limb, size_t sizeDst, size_t sizeSrc>
    constexpr bool decrement(xtd::containers::Span<Limb, sizeDst> dst, xtd::containers::Span<const Limb, sizeSrc> src, bool borrow = 0) {
        size_t i = 0;
        if constexpr (sizeDst < sizeSrc) {
            for(; i < sizeDst; ++i) xtd::containers::tie(dst[i], borrow) = xtd::math::subWithBorrow(src[i], 0u, borrow);
        } else {
            for(; i < sizeSrc; ++i) xtd::containers::tie(dst[i], borrow) = xtd::math::subWithBorrow(src[i], 0u, borrow);
            for(; i < sizeDst; ++i) xtd::containers::tie(dst[i], borrow) = xtd::math::subWithBorrow(0u, 0u, borrow);
        }
        return borrow;
    }

    // Performs the negation of the source limb array, the exact operation is -x=~x+1
    template<typename Limb, size_t sizeDst, size_t sizeSrc>
    constexpr void negate(xtd::containers::Span<Limb, sizeDst> dst, xtd::containers::Span<const Limb, sizeSrc> src) {
        bool carry = 1;
        for(size_t i = 0; i < sizeSrc; ++i) {
            xtd::containers::tie(dst[i], carry) = xtd::math::addWithCarry<Limb>(~src[i], 0u, carry);
        }
    }

    template<typename Limb, size_t sizeDst>
    constexpr bool isNegative(xtd::containers::Span<Limb, sizeDst> s) {
        constexpr Limb mask = Limb(1) << (sizeof(Limb) * CHAR_BIT - 1);
        return s.back() & mask;
    }

    // Precondition: shift < min(sizeDst, sizeSrc) * bits per limb.
    // dst and src may start at the same address.
    // Like a built-in shift, this shifts at the width of src: bits pushed past its top are dropped, even if dst is wider.
    template<typename Limb, size_t sizeDst, size_t sizeSrc>
    constexpr void longShiftLeft(xtd::containers::Span<Limb, sizeDst> dst, xtd::containers::Span<const Limb, sizeSrc> src, uint64_t shift) {
        constexpr uint64_t limbBits = sizeof(Limb) * CHAR_BIT;
        const size_t limbs = shift / limbBits;
        const auto bits = shift % limbBits;
        size_t i = sizeDst; // one past the next limb to write

        // Zero-extend into a wider dst. These limbs lie outside src, so this is safe in place
        while(i > sizeSrc) dst[--i] = Limb();
        // Write from high to low, so an in-place shift reads each limb before overwriting it
        if(bits == 0) {
            while(i > limbs) { --i; dst[i] = src[i - limbs]; }
        } else {
            while(i > limbs + 1) { --i; dst[i] = xtd::math::shiftLeft(src[i - limbs], src[i - limbs - 1], static_cast<uint8_t>(bits)); }
            --i; dst[i] = src[0] << bits;
        }

        while(i > 0) dst[--i] = Limb();
    }

    // Precondition: shift < sizeDst * bits per limb, and sizeSrc > 0.
    // dst and src may start at the same address.
    // src is zero-extended or truncated to the width of dst before shifting: bits are only dropped past the top of dst.
    template<typename Limb, size_t sizeDst, size_t sizeSrc>
    constexpr void longShiftLeftExtend(xtd::containers::Span<Limb, sizeDst> dst, xtd::containers::Span<const Limb, sizeSrc> src, uint64_t shift) {
        constexpr uint64_t limbBits = sizeof(Limb) * CHAR_BIT;
        const size_t limbs = shift / limbBits;
        const auto bits = shift % limbBits;
        const size_t srcEnd = sizeSrc + limbs; // one past the top limb of src after the whole-limb shift
        size_t i = sizeDst; // one past the next limb to write

        // Clear the limbs src cannot reach. They lie outside src, so this is safe in place
        const size_t resultEnd = srcEnd + (bits != 0);
        while(i > resultEnd) dst[--i] = Limb();

        // Write from high to low, so an in-place shift reads each limb before overwriting it
        if(bits == 0) {
            while(i > limbs) { --i; dst[i] = src[i - limbs]; }
        } else {
            // Bits carried out of the top of src, if dst has room for them
            if(i > srcEnd) { --i; dst[i] = src[sizeSrc - 1] >> (limbBits - bits); }
            while(i > limbs + 1) { --i; dst[i] = xtd::math::shiftLeft(src[i - limbs], src[i - limbs - 1], static_cast<uint8_t>(bits)); }
            --i; dst[i] = src[0] << bits;
        }

        while(i > 0) dst[--i] = Limb();
    }

    // Precondition: shift < min(sizeDst, sizeSrc) * bits per limb.
    // dst and src may start at the same address.
    template<typename Limb, size_t sizeDst, size_t sizeSrc>
    constexpr void longShiftRight(xtd::containers::Span<Limb, sizeDst> dst, xtd::containers::Span<const Limb, sizeSrc> src, uint64_t shift) {
        constexpr uint64_t limbBits = sizeof(Limb) * CHAR_BIT;
        const size_t limbs = shift / limbBits;
        const auto bits = shift % limbBits;
        size_t i = 0;

        if constexpr(sizeSrc > sizeDst) {
            if (sizeDst < sizeSrc - limbs) { // if shrinking we must have this check, 
                if(bits == 0) {
                    for(; i < sizeDst; ++i) dst[i] = src[i + limbs];
                } else {
                    for(; i < sizeDst - 1; ++i) {
                        dst[i] = xtd::math::shiftRight(src[i + limbs + 1], src[i + limbs], static_cast<uint8_t>(bits));
                    }
                    dst[i] = src[i + limbs] >> bits;
                }
                return;
            }
        }

        // common path for non shrinking and sizeDst >= sizeSrc - limbs cases
        if(bits == 0) {
            for(; i < sizeSrc - limbs; ++i) dst[i] = src[i + limbs];
        } else {
            for(; i < sizeSrc - limbs - 1; ++i) {
                dst[i] = xtd::math::shiftRight(src[i + limbs + 1], src[i + limbs], static_cast<uint8_t>(bits));
            }
            dst[i] = src[i + limbs] >> bits; ++i;
        }
        for(; i < sizeDst; ++i) dst[i] = Limb();
    }

    enum class CompareResult {
        Less = -1, Equal = 0, Greater = 1
    };

    // Dynamic version
    template<typename Limb>
    constexpr CompareResult longCompareUnsignedDynamic(xtd::containers::Span<const Limb> l, xtd::containers::Span<const Limb> r) {
        static_assert(std::is_unsigned_v<Limb>, "limbs must be unsigned (two's complement, little-endian)");
        if (r.size() > l.size()) {
            return static_cast<CompareResult>(-static_cast<int>(longCompareUnsignedDynamic(r, l)));
        }
        else {
            size_t i = l.size() - 1;
            for(; i >= r.size(); --i) {
                if(l[i] != Limb()) return CompareResult::Greater;
            }
            for(; i != std::numeric_limits<size_t>::max(); --i) {
                if(l[i] != r[i]) return static_cast<CompareResult>((int(l[i] > r[i]) << 1) - 1);
            }
            return CompareResult::Equal;
        }
    }

    template<typename Limb, size_t sizeL, size_t sizeR>
    constexpr CompareResult longCompareUnsigned(xtd::containers::Span<const Limb, sizeL> l, xtd::containers::Span<const Limb, sizeR> r) {
        static_assert(std::is_unsigned_v<Limb>, "limbs must be unsigned (two's complement, little-endian)");
        static_assert(sizeL > 0 && sizeR > 0, "needs at least one limb for the operation to make sense");
        if constexpr(sizeR > sizeL) {
            return static_cast<CompareResult>(-static_cast<int>(longCompareUnsigned(r, l)));
        }
        else {
            size_t i = sizeL - 1;
            for(; i >= sizeR; --i) {
                if(l[i] != Limb()) return CompareResult::Greater;
            }
            for(; i != std::numeric_limits<size_t>::max(); --i) {
                if(l[i] != r[i]) return static_cast<CompareResult>((int(l[i] > r[i]) << 1) - 1);
            }
            return CompareResult::Equal;
        }
    }

    template<typename Limb, size_t sizeL, size_t sizeR>
    constexpr CompareResult longCompareSigned(xtd::containers::Span<const Limb, sizeL> l, xtd::containers::Span<const Limb, sizeR> r) {
        static_assert(std::is_unsigned_v<Limb>, "limbs must be unsigned (two's complement, little-endian)");
        static_assert(sizeL > 0 && sizeR > 0, "a signed value needs at least one limb to hold its sign");

        if constexpr(sizeR > sizeL) {
            return static_cast<CompareResult>(-static_cast<int>(longCompareSigned(r, l)));
        } else {
            constexpr int signShift = std::numeric_limits<Limb>::digits - 1;
            const bool negL = (l[sizeL - 1] >> signShift) != 0;
            const bool negR = (r[sizeR - 1] >> signShift) != 0;

            // Different signs: the negative one is always smaller.
            if(negL != negR) return negL ? CompareResult::Less : CompareResult::Greater;

            // Same sign: after sign-extending r to sizeL limbs, the unsigned limb-wise
            // ordering equals the signed ordering (e.g. -1 = 0xFF > -2 = 0xFE).
            if(negL) {
                // Limbs of l that have no counterpart in r are compared against the extension.
                for(size_t i = sizeL - 1; i >= sizeR; --i) if(l[i] != ~Limb()) return CompareResult::Less;

                // Overlapping limbs, most significant first.
                for(size_t i = sizeR; i-- > 0;) {
                    if(l[i] != r[i]) return static_cast<CompareResult>((int(l[i] > r[i]) << 1) - 1);
                }
            } else return longCompareUnsigned(l, r);
            return CompareResult::Equal;
        }
    }

    template<typename Limb, size_t sizeRes, size_t sizeL, size_t sizeR, typename F>
    constexpr bool longAddSubBase(xtd::containers::Span<Limb, sizeRes> dst, xtd::containers::Span<const Limb, sizeL> l, xtd::containers::Span<const Limb, sizeR> r, bool carry, F&& f) {
		auto itL = l.begin();
		auto itR = r.begin();
		auto itDst = dst.begin();

		if constexpr (sizeL > sizeR) {
            if constexpr (sizeRes > sizeL) {
                for (; itR < r.end(); itL++, itR++, itDst++) xtd::containers::tie(*itDst, carry) = f(*itL, *itR, carry);
                for (; itL < l.end(); itL++, itDst++) xtd::containers::tie(*itDst, carry) = f(*itL, Limb(0), carry);
                for (; carry && itDst < dst.end(); itDst++) xtd::containers::tie(*itDst, carry) = f(Limb(0), Limb(0), carry);
            } else if constexpr (sizeRes > sizeR) {
                for (; itR < r.end(); itL++, itR++, itDst++) xtd::containers::tie(*itDst, carry) = f(*itL, *itR, carry);
                for (; itDst < dst.end(); itL++, itDst++) xtd::containers::tie(*itDst, carry) = f(*itL, Limb(0), carry);
            } else {
                for (; itDst < dst.end(); itL++, itR++, itDst++) xtd::containers::tie(*itDst, carry) = f(*itL, *itR, carry);
            }
		}
		else if constexpr (sizeL < sizeR) {
            if constexpr (sizeRes > sizeR) {
                for (; itL < l.end(); itL++, itR++, itDst++) xtd::containers::tie(*itDst, carry) = f(*itL, *itR, carry);
                for (; itR < r.end(); itR++, itDst++) xtd::containers::tie(*itDst, carry) = f(Limb(0),*itR,  carry);
                for (; carry && itDst < dst.end(); itDst++) xtd::containers::tie(*itDst, carry) = f(Limb(0), Limb(0), carry);
            } else if constexpr (sizeRes > sizeL) {
                for (; itL < l.end(); itL++, itR++, itDst++) xtd::containers::tie(*itDst, carry) = f(*itL, *itR, carry);
                for (; itDst < dst.end(); itL++, itDst++) xtd::containers::tie(*itDst, carry) = f(Limb(0),*itR,  carry);
            } else {
                for (; itDst < dst.end(); itL++, itR++, itDst++) xtd::containers::tie(*itDst, carry) = f(*itL, *itR, carry);
            }
		}
		else {
            if constexpr (sizeRes >= sizeL) {
                for (; itL < l.end(); itL++, itR++, itDst++) xtd::containers::tie(*itDst, carry) = f(*itL, *itR, carry);
                for (; carry && itDst < dst.end(); itDst++) xtd::containers::tie(*itDst, carry) = f(Limb(0), Limb(0), carry);
            } else {
                for (; itDst < dst.end(); itL++, itR++, itDst++) xtd::containers::tie(*itDst, carry) = f(*itL, *itR, carry);
            }
		}
        for(; itDst < dst.end(); ++itDst) *itDst = Limb();
		return carry;
    }

    // These should be safe to call if l and r and dst point to the same memory
    template<typename Limb, size_t sizeRes, size_t sizeL, size_t sizeR>
    constexpr bool longAdd(xtd::containers::Span<Limb, sizeRes> dst, xtd::containers::Span<const Limb, sizeL> l, xtd::containers::Span<const Limb, sizeR> r, bool carry = 0) {
		return longAddSubBase(dst, l, r, carry, xtd::math::addWithCarry<Limb>);
    }
    template<typename Limb, size_t sizeRes, size_t sizeL, size_t sizeR>
    constexpr bool longSub(xtd::containers::Span<Limb, sizeRes> dst, xtd::containers::Span<const Limb, sizeL> l, xtd::containers::Span<const Limb, sizeR> r, bool borrow = 0) {
		return longAddSubBase(dst, l, r, borrow, xtd::math::subWithBorrow<Limb>);
    }

    //dynamic version
    template<typename Limb, typename F>
    constexpr bool longAddSubBaseDynamic(xtd::containers::Span<Limb> dst, xtd::containers::Span<const Limb> l, xtd::containers::Span<const Limb> r, bool carry, F&& f) {
        size_t i = 0;
        if(r.size() <= l.size()) {
            if(dst.size() < r.size()) {
                for(; i < dst.size(); ++i) xtd::containers::tie(dst[i], carry) = f(l[i], r[i], carry);
            } else if(dst.size() < l.size()) {
                for(; i < r.size(); ++i) xtd::containers::tie(dst[i], carry) = f(l[i], r[i], carry);
                for(; i < dst.size(); ++i) xtd::containers::tie(dst[i], carry) = f(l[i], Limb(), carry);
            } else {
                for(; i < r.size(); ++i) xtd::containers::tie(dst[i], carry) = f(l[i], r[i], carry);
                for(; i < l.size(); ++i) xtd::containers::tie(dst[i], carry) = f(l[i], Limb(), carry);
                for(; carry && i < dst.size(); ++i) xtd::containers::tie(dst[i], carry) = f(Limb(), Limb(), carry);
            }
        } else {
            if(dst.size() < l.size()) {
                for(; i < dst.size(); ++i) xtd::containers::tie(dst[i], carry) = f(l[i], r[i], carry);
            } else if(dst.size() < r.size()) {
                for(; i < l.size(); ++i) xtd::containers::tie(dst[i], carry) = f(l[i], r[i], carry);
                for(; i < dst.size(); ++i) xtd::containers::tie(dst[i], carry) = f(Limb(), r[i], carry);
            } else {
                for(; i < l.size(); ++i) xtd::containers::tie(dst[i], carry) = f(l[i], r[i], carry);
                for(; i < r.size(); ++i) xtd::containers::tie(dst[i], carry) = f(Limb(), r[i], carry);
                for(; carry && i < dst.size(); ++i) xtd::containers::tie(dst[i], carry) = f(Limb(), Limb(), carry);
            }
        }
        for(; i < dst.size(); ++i) dst[i] = Limb();
        return carry;
    }

    template<typename Limb>
    constexpr bool longAdd(xtd::containers::Span<Limb> dst, xtd::containers::Span<const Limb> l, xtd::containers::Span<const Limb> r, bool carry = 0) {
		return longAddSubBaseDynamic<Limb>(dst, l, r, carry, xtd::math::addWithCarry<Limb>);
    }
    template<typename Limb>
    constexpr bool longSub(xtd::containers::Span<Limb> dst, xtd::containers::Span<const Limb> l, xtd::containers::Span<const Limb> r, bool borrow = 0) {
		return longAddSubBaseDynamic<Limb>(dst, l, r, borrow, xtd::math::subWithBorrow<Limb>);
    }

    // Not safe for dst, point to memory of l or r, l and r can point to the same memory
    template<typename Limb, size_t sizeRes, size_t sizeL, size_t sizeR>
    constexpr Limb longMult(xtd::containers::Span<Limb, sizeRes> dst, xtd::containers::Span<const Limb, sizeL> l, xtd::containers::Span<const Limb, sizeR> r) {
        // Comba multiplication allows return of correct overflow and no need for sizeR + sizeL dst
        constexpr size_t sizeFull = sizeL + sizeR;
        if constexpr(sizeR >= sizeL) {
            xtd::containers::Array<Limb, 3> carry = { 0 };
            size_t k = 0;
            if constexpr (sizeRes >= sizeL) {
                for (; k < sizeL; ++k) {
                    for(size_t i = 0; i < k + 1; ++i) {
                        auto [hi, lo] = xtd::math::mult(l[i], r[k - i]); bool c = 0;
                        xtd::containers::tie(carry[0], c) = xtd::math::addWithCarry(carry[0], lo, c);
                        xtd::containers::tie(carry[1], c) = xtd::math::addWithCarry(carry[1], hi, c);
                        carry[2] += c;
                    }
                    dst[k] = carry[0];
                    carry[0] = carry[1]; carry[1] = carry[2]; carry[2] = 0; // shift accumulator right one limb
                }
            } else {
                for (; k < sizeRes; ++k) {
                    for(size_t i = 0; i < k + 1; ++i) {
                        auto [hi, lo] = xtd::math::mult(l[i], r[k - i]); bool c = 0;
                        xtd::containers::tie(carry[0], c) = xtd::math::addWithCarry(carry[0], lo, c);
                        xtd::containers::tie(carry[1], c) = xtd::math::addWithCarry(carry[1], hi, c);
                        carry[2] += c;
                    }
                    dst[k] = carry[0];
                    carry[0] = carry[1]; carry[1] = carry[2]; carry[2] = 0; // shift accumulator right one limb
                }
            }
            if constexpr (sizeRes >= sizeR) {
                for (; k < sizeR; ++k) {
                    for(size_t i = 0; i < sizeL; ++i) {
                        auto [hi, lo] = xtd::math::mult(l[i], r[k - i]); bool c = 0;
                        xtd::containers::tie(carry[0], c) = xtd::math::addWithCarry(carry[0], lo, c);
                        xtd::containers::tie(carry[1], c) = xtd::math::addWithCarry(carry[1], hi, c);
                        carry[2] += c;
                    }
                    dst[k] = carry[0];
                    carry[0] = carry[1]; carry[1] = carry[2]; carry[2] = 0; // shift accumulator right one limb
                }
            } else {
                for (; k < sizeRes; ++k) {
                    for(size_t i = 0; i < sizeL; ++i) {
                        auto [hi, lo] = xtd::math::mult(l[i], r[k - i]); bool c = 0;
                        xtd::containers::tie(carry[0], c) = xtd::math::addWithCarry(carry[0], lo, c);
                        xtd::containers::tie(carry[1], c) = xtd::math::addWithCarry(carry[1], hi, c);
                        carry[2] += c;
                    }
                    dst[k] = carry[0];
                    carry[0] = carry[1]; carry[1] = carry[2]; carry[2] = 0; // shift accumulator right one limb
                }
            }
            if constexpr (sizeRes >= sizeFull) {
                for (; k < sizeFull; ++k) {
                    for(size_t i = k - sizeR + 1; i < sizeL; ++i) {
                        auto [hi, lo] = xtd::math::mult(l[i], r[k - i]); bool c = 0;
                        xtd::containers::tie(carry[0], c) = xtd::math::addWithCarry(carry[0], lo, c);
                        xtd::containers::tie(carry[1], c) = xtd::math::addWithCarry(carry[1], hi, c);
                        carry[2] += c;
                    }
                    dst[k] = carry[0];
                    carry[0] = carry[1]; carry[1] = carry[2]; carry[2] = 0; // shift accumulator right one limb
                }
            } else {
                for (; k < sizeRes; ++k) {
                    for(size_t i = k - sizeR + 1; i < sizeL; ++i) {
                        auto [hi, lo] = xtd::math::mult(l[i], r[k - i]); bool c = 0;
                        xtd::containers::tie(carry[0], c) = xtd::math::addWithCarry(carry[0], lo, c);
                        xtd::containers::tie(carry[1], c) = xtd::math::addWithCarry(carry[1], hi, c);
                        carry[2] += c;
                    }
                    dst[k] = carry[0];
                    carry[0] = carry[1]; carry[1] = carry[2]; carry[2] = 0; // shift accumulator right one limb
                }
            }
            if constexpr(sizeRes > sizeFull) {
                xtd::utility::memset(dst.begin() + sizeFull, dst.end(), 0);
            }
            return carry[0];
        } else {
            return longMult<Limb, sizeRes, sizeR, sizeL>(dst, r, l);
        }
    }

    template<typename Limb, size_t s>
    constexpr size_t limbLen(xtd::containers::Span<Limb, s> v) {
        size_t i = s - 1;
        for(; i != std::numeric_limits<size_t>::max(); --i) if(v[i] != Limb(0)) break;
        return i + 1; // returns the count, not index
    }

    // Step D3. Guesses one quotient limb from the top three limbs of the current
    // window and the top two limbs of the normalized divisor.
    // The result is either correct or exactly one too large.
    // This can be optimized
    template<typename Limb>
    inline Limb estimateQuotientDigit(Limb windowFirst, Limb windowSecond, Limb windowThird, Limb divisorFirst, Limb divisorSecond) {
        // This looks ridiculous, but the idea is that trialDigit is always too big
        // We follow this function from Knuth - trialDigit * divisorSecond > trialRemainder * base + windowThird
        // We subtract qhat until the comparison is not true anymore
        Limb trialDigit;
        Limb trialRemainder;

        XTD_DEBUG_VERIFY(windowFirst <= divisorFirst, "windowFirst must be smaller or exactly equal divisorFirst in Knuth's algorithm D");

        // 50 / 5 = 10, digit is bigger than one limb
        if (windowFirst == divisorFirst) {
            trialDigit = std::numeric_limits<Limb>::max();
            trialRemainder = windowSecond + divisorFirst; // 59 - 9 * 5 = 14, estimate the remainder of the division by the biggest limb
            // If the remainder no longer fits in a limb, the test trialDigit * divisorSecond  >  trialRemainder * base + windowThird cannot fail
            if (trialRemainder < divisorFirst) return trialDigit;
        } else {
            xtd::containers::tie(trialDigit, trialRemainder) = xtd::math::divMod(windowFirst, windowSecond, divisorFirst);
        }

        // Refine using the second divisor limb. Runs at most twice.
        while (true) {
            const auto [checkHi, checkLo] = xtd::math::mult(trialDigit, divisorSecond);
            // trialDigit * divisorSecond  >  trialRemainder * base + windowThird
            // Compare either high digits checkHi > trialRemainder or low digits in case high digits match checkHi == trialRemainder && checkLo > windowThird
            const bool tooLarge = checkHi > trialRemainder || (checkHi == trialRemainder && checkLo > windowThird);

            //loop until the condition no longer true
            if (!tooLarge) break;

            --trialDigit;
            trialRemainder += divisorFirst;
            if (trialRemainder < divisorFirst) break;  // overflowed
        }
        return trialDigit;
    }

    // Step D4. window -= divisor * digit, where window is one limb longer than
    // divisor. Returns true if the result went negative.
    template<typename Limb>
    inline bool subtractMultiple(xtd::containers::Span<Limb> window, xtd::containers::Span<const Limb> divisor, Limb digit) {
        XTD_DEBUG_VERIFY(window.size() == divisor.size() + 1, "Windows size must be exactly divisor size plus 1");
        Limb carry = 0;
        bool borrow = 0;
        for (size_t i = 0; i < divisor.size(); ++i) {
            // The idea is to both multiply divisor * digit and subtract from window in one pass, 
            // this is possible because digit is one limb, so multiplication is N operations, exactly the same as subtraction
            auto [hi, lo] = xtd::math::mult(divisor[i], digit);

            xtd::containers::tie(lo, carry) = addWithCarry(lo, carry, 0); // carry now can only be 0 or 1
            hi += carry; // No overflow: the high word of limb * limb is at most max - 1, and carry is 0 or 1
            xtd::containers::tie(window[i], borrow) = xtd::math::subWithBorrow(window[i], lo, borrow); // Sub the lower word, window[i] -= (divisor * digit)[index]
            carry = hi; // hi is now new carry
        }
        xtd::containers::tie(window[divisor.size()], borrow) = xtd::math::subWithBorrow(window[divisor.size()], carry, borrow);
        return borrow;
    }

    // Not safe for dst, point to memory of l or r, l and r can point to the same memory
    // Knuth's algorithm D, division by zero is UB and not accounted for
    // Avoid division and modulo like the plague
    template<typename Limb, size_t sizeQuo, size_t sizeRem, size_t sizeL, size_t sizeR>
    constexpr void longDivModUnsigned(xtd::containers::Span<Limb, sizeQuo> quotient, xtd::containers::Span<Limb, sizeRem> remainder, 
        xtd::containers::Span<const Limb, sizeL> l, xtd::containers::Span<const Limb, sizeR> r) {

        xtd::utility::memset(quotient.begin(), quotient.end(), Limb());
        xtd::utility::memset(remainder.begin(), remainder.end(), Limb());

        auto lenL = limbLen(l);
        auto lenR = limbLen(r);
        if(lenL == 0 || lenR == 0) return; // division by zero or zero divident

        // Knuth's algorithm D requires l > r
        if(lenL == lenR) {
            auto comp = longCompareUnsignedDynamic(xtd::containers::Span<const Limb>(l.data(), lenL), xtd::containers::Span<const Limb>(r.data(), lenR));
            if(comp == CompareResult::Equal) {
                quotient[0] = Limb(1);
                return;
            } else if(comp == CompareResult::Less) {
                xtd::utility::memcpy(l.begin(), l.end(), remainder.begin());
                return;
            } else {
                auto leadL = xtd::math::countLeadingZeroes(l[lenL - 1]);
                auto leadR = xtd::math::countLeadingZeroes(r[lenR - 1]);
                if(leadL == leadR) { // if bit lengths match exactly and divident is bigger, the only possible solution is 1 and remainder is divident - divisor
                    quotient[0] = Limb(1);
                    longSub(remainder, l, r);
                    return;
                }
            }
        } else if(lenR > lenL) {
            xtd::utility::memcpy(l.begin(), l.end(), remainder.begin());
            return;
        }

        // Handle one limb divisor case
        if(lenR == 1) {
            Limb quo, rem = 0;
            size_t i = sizeL - 1;
            for(; i >= sizeQuo; --i) {
                XTD_DEBUG_VERIFY(rem < r[0], "Hardware 128 div requires hi < divisor to not overflow quotient");
                xtd::containers::tie(quo, rem) = xtd::math::divMod(rem, l[i], r[0]);
            }
            for(; i != std::numeric_limits<size_t>::max(); --i) {
                XTD_DEBUG_VERIFY(rem < r[0], "Hardware 128 div requires hi < divisor to not overflow quotient");
                xtd::containers::tie(quo, rem) = xtd::math::divMod(rem, l[i], r[0]);
                quotient[i] = quo;
            }
            remainder[0] = rem;
            return;
        }

        // Normalize the digits
        // We cannot avoid the copy because source memory is immutable
        auto shift = xtd::math::countLeadingZeroes(r[lenR - 1]);
        xtd::containers::Array<Limb, sizeL + 1> divident; // Have an additional limb in case overflow happens
        longShiftLeftExtend<Limb, decltype(divident)::size(), decltype(l)::size()>(divident, l, shift);
        xtd::containers::Array<Limb, sizeL> divisor;
        longShiftLeft<Limb, decltype(divisor)::size(), decltype(r)::size()>(divisor, r, shift);
        
        xtd::containers::Span<const Limb> divisorRelevant = divisor.subspan(0, lenR); // Non zero part of divisor

        auto calcDigit = [&](size_t i){
            // ---- D3: guess the quotient digit, then refine the guess ----------
            xtd::containers::Span<Limb> window = divident.subspan(i, lenR + 1);
            
            auto estimate = estimateQuotientDigit(
                window.end()[-1], window.end()[-2], window.end()[-3],
                divisorRelevant.end()[-1], divisorRelevant.end()[-2]
            );
            // D4 to D6. Subtract, and repair the rare overestimate.
            if(subtractMultiple<Limb>(window, divisorRelevant, estimate)) {
                --estimate; longAdd<Limb>(window, window, divisorRelevant);
            }
            return estimate;
        };

        auto i = lenL - lenR;

        // ---- D2/D7: one pass per quotient digit, most significant first --------
        for(; i >= sizeQuo; --i) calcDigit(i); // Discard what doesn't fit
        for(; i != std::numeric_limits<size_t>::max(); --i) quotient[i] = calcDigit(i);

        // D8. Undo the normalization to recover the remainder.
        longShiftRight<Limb, decltype(remainder)::size(), decltype(divident)::size()>(remainder, divident, shift);
    }

    // Multi limb exponents are unsupported 
	template<typename Limb, size_t sizeRes, size_t sizeB>
	inline constexpr void pow(xtd::containers::Span<Limb, sizeRes> dst, xtd::containers::Span<const Limb, sizeB> b, uint64_t e) {
        if(e == 0) {
            xtd::utility::memset(dst.begin(), dst.end(), Limb());
            dst.front() = 1;
            return;
        }

        xtd::containers::Array<Limb, sizeB> base(b);
        xtd::containers::Array<Limb, sizeB> buff;
        xtd::containers::Array<Limb, sizeRes> result;
        xtd::utility::memset(result.begin(), result.end(), Limb());
        result[0] = 1;

        while(e > 1) {
            if(e & 1) {
                xtd::math::longMult<Limb, sizeRes, sizeRes, sizeB>(dst, result, base);
                xtd::utility::memcpy(dst.begin(), dst.end(), result.begin());
            }
            xtd::math::longMult<Limb, sizeB, sizeB, sizeB>(buff, base, base);
            xtd::utility::memcpy(buff.begin(), buff.end(), base.begin());
            e >>= 1;
        }
        xtd::math::longMult<Limb, sizeRes, sizeRes, sizeB>(dst, result, base);
        xtd::utility::memcpy(dst.begin(), dst.end(), result.begin());
	}

    // This just sets the bit e in the int
	template<typename Limb, size_t sizeRes>
	inline constexpr void pow2(xtd::containers::Span<Limb, sizeRes> dst, uint64_t e) {
		xtd::utility::memset(dst.begin(), dst.end(), Limb());
        const size_t limb = e / (sizeof(Limb) * CHAR_BIT);
        const size_t bit = e % (sizeof(Limb) * CHAR_BIT);
        dst[limb] |= (Limb(1) << bit);
	}
}