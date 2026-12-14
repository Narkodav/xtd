#pragma once
#include "xtd/StdHeaders.h"

#include "xtd/math/Traits.h"
#include "xtd/math/Utilities.h"
#include "xtd/math/Operations.h"
#include "xtd/containers/Array.h"
#include "xtd/utility/Functions.h"
#include <climits>
#include <concepts>
#include <cstddef>

namespace xtd::math {
    template<size_t limbCount>
	class Uint : public containers::SpanFunctionsFull<Uint<limbCount>, LimbType, size_t, LimbType*, const LimbType*, UintTag>  {
	public:
        using ValueType = LimbType;
        using SizeType = size_t;
        using PointerType = ValueType*;
        using IteratorType = typename xtd::containers::Array<ValueType, limbCount>::IteratorType;
        using ConstIteratorType = typename xtd::containers::Array<ValueType, limbCount>::ConstIteratorType;

        using Self = Uint<limbCount>;
        using Base = xtd::containers::SpanFunctionsFull<Self, ValueType, SizeType, IteratorType, ConstIteratorType, UintTag>;

		static inline const SizeType byteCount = limbCount * sizeof(ValueType);
		static inline const SizeType bitCount = byteCount * 8;

	private:
		xtd::containers::Array<ValueType, limbCount> _limbs;

	public:
		constexpr Uint() noexcept = default;
		constexpr ~Uint() noexcept = default;

		constexpr Uint(const Uint&) noexcept = default;
		constexpr Uint(Uint&&) noexcept = default;

		constexpr Uint& operator=(const Uint&) noexcept = default;
		constexpr Uint& operator=(Uint&&) noexcept = default;

        template<std::integral T> constexpr operator T() const { return front(); }
        template<std::integral T> constexpr Uint(T val) noexcept { _limbs.front() = static_cast<ValueType>(val); };
        template<std::integral T> constexpr Uint& operator=(size_t val) noexcept { _limbs.front() = static_cast<ValueType>(val); return *this; };

		constexpr Uint(const xtd::containers::Span<ValueType>& other) noexcept {
            fromOther(other.begin(), other.end());
        }
		constexpr Uint(xtd::containers::Span<ValueType>&& other) noexcept {
            fromOther(other.begin(), other.end());
        }
		constexpr Uint& operator=(const xtd::containers::Span<ValueType>& other) noexcept {
            fromOther(other.begin(), other.end());
            return *this;
        }
		constexpr Uint& operator=(xtd::containers::Span<ValueType>&& other) noexcept {
            fromOther(other.begin(), other.end());
            return *this;
        }

		inline constexpr ValueType& operator[](size_t index) noexcept { return _limbs[index]; };
		inline constexpr const ValueType& operator[](size_t index) const noexcept { return _limbs[index]; };

		inline constexpr bool isOdd() const noexcept { return _limbs.front() & 1; }
		inline constexpr bool isEven() const noexcept { return !isOdd(); }

        static inline constexpr SizeType size() noexcept { return limbCount; };

		static inline constexpr SizeType limbByteSize() { return sizeof(ValueType); }
		static inline constexpr SizeType limbBitSize() { return limbByteSize() * 8; }

		static inline constexpr SizeType byteSize() { return limbByteSize() * size(); }
		static inline constexpr SizeType bitSize() { return limbBitSize() * size(); }

		inline constexpr decltype(auto) data() noexcept { return _limbs.data(); };
		inline constexpr decltype(auto) data() const noexcept { return _limbs.data(); };

        constexpr inline IteratorType begin() noexcept { return _limbs.begin(); }
        constexpr inline IteratorType end() noexcept { return _limbs.end(); }
        constexpr inline ConstIteratorType begin() const noexcept { return _limbs.begin(); }
        constexpr inline ConstIteratorType end() const noexcept { return _limbs.end(); }
        constexpr inline ConstIteratorType cbegin() const noexcept { return begin(); }
        constexpr inline ConstIteratorType cend() const noexcept { return end(); }

        constexpr ValueType& back() { return _limbs.back(); }
        constexpr const ValueType& back() const { return _limbs.back(); }

        constexpr ValueType& front() { return _limbs.front(); }
        constexpr const ValueType& front() const { return _limbs.front(); }

        static constexpr Uint min() { return Uint(); }
        static constexpr Uint max() { 
            Uint v;
            xtd::utility::memset(v.begin(), v.end(), ~ValueType());
            return v;
        }

        static constexpr bool negative() { return false; }
        static constexpr bool positive() { return true; }
        static constexpr bool sign() { return false; }
    private:
        constexpr void fromOther(const ValueType* begin, const ValueType* end) {
            const auto size = xtd::utility::min(static_cast<size_t>(end - begin), limbCount);
            xtd::utility::memcpy(begin, begin + size, _limbs.begin());
        }
	};

    template<size_t limbCount>
	class Int : public containers::SpanFunctionsFull<Int<limbCount>, LimbType, size_t, LimbType*, const LimbType*, IntTag>  {
	public:
        using ValueType = LimbType;
        using SizeType = size_t;
        using PointerType = ValueType*;
        using IteratorType = typename xtd::containers::Array<ValueType, limbCount>::IteratorType;
        using ConstIteratorType = typename xtd::containers::Array<ValueType, limbCount>::ConstIteratorType;

        using Self = Uint<limbCount>;
        using Base = xtd::containers::SpanFunctionsFull<Self, ValueType, SizeType, IteratorType, ConstIteratorType, IntTag>;

		static inline const SizeType byteCount = limbCount * sizeof(ValueType);
		static inline const SizeType bitCount = byteCount * 8;

	private:
		xtd::containers::Array<ValueType, limbCount> _limbs;

	public:
		constexpr Int() noexcept = default;
		constexpr ~Int() noexcept = default;

		constexpr Int(const Int&) noexcept = default;
		constexpr Int(Int&&) noexcept = default;

		constexpr Int& operator=(const Int&) noexcept = default;
		constexpr Int& operator=(Int&&) noexcept = default;

        template<std::unsigned_integral T> constexpr operator T() const { return front(); }
        template<std::unsigned_integral T> constexpr Int(T val) noexcept { _limbs.front() = static_cast<ValueType>(val); };
        template<std::unsigned_integral T> constexpr Int& operator=(size_t val) noexcept { _limbs.front() = static_cast<ValueType>(val); return *this; };

        template<std::signed_integral T> constexpr operator T() const { return front(); }
        template<std::signed_integral T> constexpr Int(T val) noexcept { 
            _limbs.front() = static_cast<ValueType>(val);
            if(val < 0) xtd::utility::memset(_limbs.begin() + 1, _limbs.end(), ~ValueType());
        };
        template<std::signed_integral T> constexpr Int& operator=(size_t val) noexcept {
            _limbs.front() = static_cast<ValueType>(val);
            if(val < 0) xtd::utility::memset(_limbs.begin() + 1, _limbs.end(), ~ValueType());
            return *this; 
        };

        template<size_t limbsOther>
		constexpr Int(const Uint<limbsOther>& other) noexcept {
            fromOther(other.begin(), other.end());
        }
        template<size_t limbsOther>
		constexpr Int(Uint<limbsOther>&& other) noexcept {
            fromOther(other.begin(), other.end());
        }

        template<size_t limbsOther>
		constexpr Int& operator=(const Uint<limbsOther>& other) noexcept {
            fromOther(other.begin(), other.end());
            return *this;
        }
        template<size_t limbsOther>
		constexpr Int& operator=(Uint<limbsOther>&& other) noexcept {
            fromOther(other.begin(), other.end());
            return *this;
        }

		constexpr Int(const xtd::containers::Span<ValueType>& other) noexcept {
            fromOther(other.begin(), other.end());
        }
		constexpr Int(xtd::containers::Span<ValueType>&& other) noexcept {
            fromOther(other.begin(), other.end());
        }
		constexpr Int& operator=(const xtd::containers::Span<ValueType>& other) noexcept {
            fromOther(other.begin(), other.end());
            return *this;
        }
		constexpr Int& operator=(xtd::containers::Span<ValueType>&& other) noexcept {
            fromOther(other.begin(), other.end());
            return *this;
        }

		inline constexpr ValueType& operator[](size_t index) noexcept { return _limbs[index]; };
		inline constexpr const ValueType& operator[](size_t index) const noexcept { return _limbs[index]; };

		inline constexpr bool isOdd() const noexcept {
			return !(_limbs.front() & 1);
		}

		inline constexpr bool isEven() const noexcept {
			return _limbs.front() & 1;
		}

        static inline constexpr SizeType size() noexcept { return limbCount; };

		static inline constexpr SizeType limbByteSize() { return sizeof(ValueType); }
		static inline constexpr SizeType limbBitSize() { return limbByteSize() * 8; }

		static inline constexpr SizeType byteSize() { return limbByteSize() * size(); }
		static inline constexpr SizeType bitSize() { return limbBitSize() * size(); }

		inline constexpr decltype(auto) data() noexcept { return _limbs.data(); };
		inline constexpr decltype(auto) data() const noexcept { return _limbs.data(); };

        constexpr inline IteratorType begin() noexcept { return _limbs.begin(); }
        constexpr inline IteratorType end() noexcept { return _limbs.end(); }
        constexpr inline ConstIteratorType begin() const noexcept { return _limbs.begin(); }
        constexpr inline ConstIteratorType end() const noexcept { return _limbs.end(); }
        constexpr inline ConstIteratorType cbegin() const noexcept { return begin(); }
        constexpr inline ConstIteratorType cend() const noexcept { return end(); }

        constexpr ValueType& back() { return _limbs.back(); }
        constexpr const ValueType& back() const { return _limbs.back(); }

        constexpr ValueType& front() { return _limbs.front(); }
        constexpr const ValueType& front() const { return _limbs.front(); }

        static constexpr Int min() {
            Int v;
            v.back() = ValueType(1) << (sizeof(ValueType) * CHAR_BIT - 1);
            return v;
        }
        static constexpr Int max() { 
            Int v;
            xtd::utility::memset(v.begin(), v.end(), ~ValueType());
            v.back() &= ~(ValueType(1) << (sizeof(ValueType) * CHAR_BIT - 1));
            return v;
        }

        constexpr bool negative() const { return back() >> (sizeof(ValueType) * CHAR_BIT - 1); }
        constexpr bool positive() const { return !negative(); }

        static constexpr bool sign() { return true; }
    private:
        constexpr void fromOther(const ValueType* begin, const ValueType* end) {
            const auto size = xtd::utility::min(static_cast<size_t>(end - begin), limbCount);
            xtd::utility::memcpy(begin, begin + size, _limbs.begin());
        }
	};

    template<Integral T> constexpr auto integralToConstSpan(const T& n) {
        if constexpr(std::is_base_of_v<UintTag, T> || std::is_base_of_v<IntTag, T>) {
            return xtd::containers::Span<const typename T::ValueType, T::size()>(n.data());
        } else {
            return xtd::containers::Array<LimbType, 1>{static_cast<LimbType>(n)}; // promote any integer to one limb, C++ does the same thing, arithmetic operations are 64 bits
        }
    }

    template<Integral T> constexpr auto integralToSpan(T& n) {
        if constexpr(std::is_base_of_v<UintTag, T> || std::is_base_of_v<IntTag, T>) {
            return xtd::containers::Span<typename T::ValueType, T::size()>(n.data());
        } else {
            return xtd::containers::Array<LimbType, 1>{static_cast<LimbType>(n)};
        }
    }

    template<Integral T> consteval size_t integralLimbCount() {
        if constexpr(std::is_base_of_v<UintTag, T> || std::is_base_of_v<IntTag, T>) {
            return static_cast<size_t>(T::size());
        } else {
            return size_t(1);
        }
    }

	template<Integral L, Integral R> requires(BigIntegral<L> || BigIntegral<R>)
	constexpr auto addWithCarry(const L& l, const R& r, bool carry = 0) { 
        auto lS = integralToConstSpan(l);
        auto rS = integralToConstSpan(r);
        using Result = std::conditional_t<UnsignedIntegral<L> || UnsignedIntegral<R>, 
            Uint<xtd::utility::max(integralLimbCount<L>(), integralLimbCount<R>())>,
            Int<xtd::utility::max(integralLimbCount<L>(), integralLimbCount<R>())>
        >;
        Result res;
        carry = xtd::math::longAdd<typename Result::ValueType, decltype(res)::size(), decltype(lS)::size(), decltype(rS)::size()>(res, lS, rS, carry);
        return xtd::containers::Pair<Result, bool>{res, carry};
    }
	template<Integral L, Integral R> requires(BigIntegral<L> || BigIntegral<R>)
	constexpr auto subWithBurrow(const L& l, const R& r, bool carry = 0) { 
        auto lS = integralToConstSpan(l);
        auto rS = integralToConstSpan(r);
        using Result = std::conditional_t<UnsignedIntegral<L> || UnsignedIntegral<R>, 
            Uint<xtd::utility::max(integralLimbCount<L>(), integralLimbCount<R>())>,
            Int<xtd::utility::max(integralLimbCount<L>(), integralLimbCount<R>())>
        >;
        Result res;
        carry = xtd::math::longSub<typename Result::ValueType, decltype(res)::size(), decltype(lS)::size(), decltype(rS)::size()>(res, lS, rS, carry);
        return xtd::containers::Pair<Result, bool>{res, carry};
    }

	template<Integral L, Integral R> requires(BigIntegral<L> || BigIntegral<R>)
	constexpr decltype(auto) operator+(const L& l, const R& r) { return addWithCarry(l, r).first; }
	template<Integral L, Integral R> requires(BigIntegral<L> || BigIntegral<R>)
	constexpr decltype(auto) operator-(const L& l, const R& r) { return subWithBurrow(l, r).first; }

    // The convention is result width is equal to the widest operand and unless both operands are signed, the result is unsigned

	template<Integral L, Integral R> requires(BigIntegral<L> || BigIntegral<R>)
	constexpr decltype(auto) operator*(const L& l, const R& r) { 
        auto lS = integralToConstSpan(l);
        auto rS = integralToConstSpan(r);
        using Result = std::conditional_t<UnsignedIntegral<L> || UnsignedIntegral<R>, 
            Uint<xtd::utility::max(integralLimbCount<L>(), integralLimbCount<R>())>,
            Int<xtd::utility::max(integralLimbCount<L>(), integralLimbCount<R>())>
        >;
        Result res;
        xtd::math::longMult<typename Result::ValueType, decltype(res)::size(), decltype(lS)::size(), decltype(rS)::size()>(res, lS, rS);
        return res;
    }

    // use this if you need both quotient and remainder
	template<Integral L, Integral R> requires(BigIntegral<L> || BigIntegral<R>)
	constexpr decltype(auto) divMod(const L& l, const R& r) {
        auto lS = integralToConstSpan(l);
        auto rS = integralToConstSpan(r);
        using Result = std::conditional_t<UnsignedIntegral<L> || UnsignedIntegral<R>, 
            Uint<xtd::utility::max(integralLimbCount<L>(), integralLimbCount<R>())>,
            Int<xtd::utility::max(integralLimbCount<L>(), integralLimbCount<R>())>
        >;
        Result quo, rem;
        if constexpr (SignedIntegral<L> && SignedIntegral<R>) {
            const bool lNeg = xtd::math::isNegative(lS);
            const bool rNeg = xtd::math::isNegative(rS);
            // Keep the a = (a / b) * b + (a % b) invariant, remainder has same sign as divident quotient has same sign rules as multiplication
            if(lNeg && rNeg) {
                xtd::containers::Array<typename Result::ValueType, decltype(lS)::size()> lCopy;
                xtd::containers::Array<typename Result::ValueType, decltype(rS)::size()> rCopy;
                xtd::math::negate<typename Result::ValueType, decltype(lCopy)::size(), decltype(lS)::size()>(lCopy, lS);
                xtd::math::negate<typename Result::ValueType, decltype(rCopy)::size(), decltype(rS)::size()>(rCopy, rS);
                longDivModUnsigned<typename Result::ValueType, decltype(quo)::size(), decltype(rem)::size(), 
                    decltype(lS)::size(), decltype(rS)::size()>(
                    quo, rem, lCopy, rCopy);
                xtd::math::negate<typename Result::ValueType, decltype(rem)::size(), decltype(rem)::size()>(rem, rem);
                return xtd::containers::Pair{quo, rem};
            } else if(lNeg) {
                xtd::containers::Array<typename Result::ValueType, decltype(lS)::size()> lCopy;
                xtd::math::negate<typename Result::ValueType, decltype(lCopy)::size(), decltype(lS)::size()>(lCopy, lS);
                longDivModUnsigned<typename Result::ValueType, decltype(quo)::size(), decltype(rem)::size(), 
                    decltype(lS)::size(), decltype(rS)::size()>(quo, rem, lCopy, rS);
                xtd::math::negate<typename Result::ValueType, decltype(quo)::size(), decltype(quo)::size()>(quo, quo);
                xtd::math::negate<typename Result::ValueType, decltype(rem)::size(), decltype(rem)::size()>(rem, rem);
                return xtd::containers::Pair{quo, rem};
            } else if(rNeg) {
                xtd::containers::Array<typename Result::ValueType, decltype(rS)::size()> rCopy;
                xtd::math::negate<typename Result::ValueType, decltype(rCopy)::size(), decltype(rS)::size()>(rCopy, rS);
                longDivModUnsigned<typename Result::ValueType, decltype(quo)::size(), decltype(rem)::size(), 
                    decltype(lS)::size(), decltype(rS)::size()>(quo, rem, lS, rCopy);
                xtd::math::negate<typename Result::ValueType, decltype(quo)::size(), decltype(quo)::size()>(quo, quo);
                return xtd::containers::Pair{quo, rem};
            }
        }
        longDivModUnsigned<typename Result::ValueType, decltype(quo)::size(), decltype(rem)::size(), 
            decltype(lS)::size(), decltype(rS)::size()>(quo, rem, lS, rS);
        return xtd::containers::Pair{quo, rem};
    }

    // avoid this like the plague
	template<Integral L, Integral R> requires(BigIntegral<L> || BigIntegral<R>)
	constexpr decltype(auto) operator/(const L& l, const R& r) { 
        return divMod(l, r).first;
    }
	template<Integral L, Integral R> requires(BigIntegral<L> || BigIntegral<R>)
	constexpr decltype(auto) operator%(const L& l, const R& r) { 
        return divMod(l, r).second;
    }

	template<BigIntegral T>
	constexpr T operator-(const T& v) {
        T res;
        xtd::math::negate<typename T::ValueType, T::size(), T::size()>(res, v);
        return res;
    }

	template<BigIntegral T>
	constexpr T operator++(T& v, int) {
        T copy = v;
        xtd::math::increment<typename T::ValueType, T::size(), T::size()>(v);
        return copy;
    }
	template<BigIntegral T>
	constexpr T operator--(T& v, int) {
        T copy = v;
        xtd::math::decrement<typename T::ValueType, T::size(), T::size()>(v);
        return copy;
    }

	template<BigIntegral T>
	constexpr T& operator++(T& v) {
        xtd::math::increment<typename T::ValueType, T::size(), T::size()>(v);
        return v; 
    }
	template<BigIntegral T>
	constexpr T& operator--(T& v) {
        xtd::math::decrement<typename T::ValueType, T::size(), T::size()>(v);
        return v; 
    }

	template<BigIntegral T>
	constexpr decltype(auto) operator<<(const T& v, uint64_t shift) {
        T res;
        xtd::math::longShiftLeft<typename T::ValueType, T::size(), T::size()>(res, v, shift);
        return res;
    }
	template<BigIntegral T>
	constexpr decltype(auto) operator>>(const T& v, uint64_t shift) {
        T res;
        xtd::math::longShiftRight<typename T::ValueType, T::size(), T::size()>(res, v, shift);
        return res;
    }

	template<BigIntegral T>
	constexpr decltype(auto) pow(const T& base, uint64_t e) {
        T res;
        xtd::math::pow<typename T::ValueType, T::size(), T::size()>(res, base, e);
        return res;
    }

	template<BigIntegral T>
	constexpr decltype(auto) pow2(uint64_t e) {
        T res;
        xtd::math::pow2<typename T::ValueType, T::size()>(res, e);
        return res;
    }

	template<Integral L, Integral R> requires(BigIntegral<L> || BigIntegral<R>)
	constexpr L& operator-=(L& l, const R& r) { 
        auto lS = integralToSpan(l);
        auto rS = integralToConstSpan(r);
        xtd::math::longSub<typename decltype(lS)::ValueType, decltype(lS)::size(), decltype(lS)::size(), decltype(rS)::size()>(lS, lS, rS);
        return l;
    }

	template<Integral L, Integral R> requires(BigIntegral<L> || BigIntegral<R>)
	constexpr L& operator+=(L& l, const R& r) { 
        auto lS = integralToSpan(l);
        auto rS = integralToConstSpan(r);
        xtd::math::longAdd<typename decltype(lS)::ValueType, decltype(lS)::size(), decltype(lS)::size(), decltype(rS)::size()>(lS, lS, rS);
        return l;
    }

	template<Integral L, Integral R> requires(BigIntegral<L> || BigIntegral<R>)
	constexpr L& operator*=(L& l, const R& r) {
        return l = l * r; // Cannot avoid copy here, underlying multiply cannot work with dst and src being the same memory
    }

	template<Integral L, Integral R> requires(BigIntegral<L> || BigIntegral<R>)
	constexpr L& operator/=(L& l, const R& r) {
        return l = l / r; // Cannot avoid copy here, underlying multiply cannot work with dst and src being the same memory
    }

	template<Integral L, Integral R> requires(BigIntegral<L> || BigIntegral<R>)
	constexpr L& operator%=(L& l, const R& r) {
        return l = l % r; // Cannot avoid copy here, underlying multiply cannot work with dst and src being the same memory
    }

    template<Integral L, Integral R> requires(BigIntegral<L> || BigIntegral<R>)
    constexpr CompareResult compare(const L& l, const R& r) {
        auto lS = integralToConstSpan(l);
        auto rS = integralToConstSpan(r);
        if constexpr(SignedIntegral<L> && SignedIntegral<R>) {
            return xtd::math::longCompareSigned<typename decltype(lS)::ValueType, decltype(lS)::size(), decltype(rS)::size()>(lS, rS);
        } else {
            return xtd::math::longCompareUnsigned<typename decltype(lS)::ValueType, decltype(lS)::size(), decltype(rS)::size()>(lS, rS);
        }
    }

	template<Integral L, Integral R> requires(BigIntegral<L> || BigIntegral<R>)
	constexpr bool operator==(const L& l, const R& r) { return compare(l, r) == CompareResult::Equal; }
	template<Integral L, Integral R> requires(BigIntegral<L> || BigIntegral<R>)
	constexpr bool operator!=(const L& l, const R& r) { return compare(l, r) != CompareResult::Equal; }
	template<Integral L, Integral R> requires(BigIntegral<L> || BigIntegral<R>)
	constexpr bool operator<(const L& l, const R& r) { return compare(l, r) == CompareResult::Less; }
	template<Integral L, Integral R> requires(BigIntegral<L> || BigIntegral<R>)
	constexpr bool operator>(const L& l, const R& r) { return compare(l, r) == CompareResult::Greater; }
	template<Integral L, Integral R> requires(BigIntegral<L> || BigIntegral<R>)
	constexpr bool operator<=(const L& l, const R& r) { return compare(l, r) != CompareResult::Greater; }
	template<Integral L, Integral R> requires(BigIntegral<L> || BigIntegral<R>)
	constexpr bool operator>=(const L& l, const R& r) { return compare(l, r) != CompareResult::Less; }

	using U128 = Uint<2>;
	using U256 = Uint<4>;
	using U512 = Uint<8>;

	using I128 = Int<2>;
	using I256 = Int<4>;
	using I512 = Int<8>;

	template<template<size_t> typename I, char... Cs>
	constexpr size_t deduceLimbSizeExact() {
        constexpr auto overestimate = overestimateByteSize<Cs...>();
        using IntType = I<(overestimate - 1) / sizeof(LimbType) + 1>;
        using ValueType = typename IntType::ValueType;

        auto val = fromLiteralChars<IntType, Cs...>();
        if constexpr(IntType::sign()) {
            if(val.negative()) val = -val;
        }
        auto len = limbLen<ValueType, IntType::size()>(val.template subspan<IntType::size()>());
        if (len == 0) len = 1;
        else if constexpr(IntType::sign()) {
            //Reserve bit for a sign in case the positive value fills all bits from 0 to len exactly
            if(val[len - 1] & (ValueType(1) << (sizeof(ValueType) * CHAR_BIT - 1))) ++len;
        }
        return len;
    }

	template<char... Cs> constexpr auto operator""_u128() requires (deduceLimbSizeExact<Uint, Cs...>() <= 2)  { return fromLiteralChars<Uint<2>, Cs...>(); };
	template<char... Cs> constexpr auto operator""_u256() requires (deduceLimbSizeExact<Uint, Cs...>() <= 4)  { return fromLiteralChars<Uint<4>, Cs...>(); };
	template<char... Cs> constexpr auto operator""_u512() requires (deduceLimbSizeExact<Uint, Cs...>() <= 8) { return fromLiteralChars<Uint<8>, Cs...>(); };
	template<char... Cs> constexpr auto operator""_u() { return fromLiteralChars<Uint<deduceLimbSizeExact<Uint, Cs...>()>, Cs...>(); };

	template<char... Cs> constexpr auto operator""_i128() requires (deduceLimbSizeExact<Int, Cs...>() <= 2)  { return fromLiteralChars<Int<2>, Cs...>(); };
	template<char... Cs> constexpr auto operator""_i256() requires (deduceLimbSizeExact<Int, Cs...>() <= 4)  { return fromLiteralChars<Int<4>, Cs...>(); };
	template<char... Cs> constexpr auto operator""_i512() requires (deduceLimbSizeExact<Int, Cs...>() <= 8) { return fromLiteralChars<Int<8>, Cs...>(); };
	template<char... Cs> constexpr auto operator""_i() { return fromLiteralChars<Int<deduceLimbSizeExact<Int, Cs...>()>, Cs...>(); };
}