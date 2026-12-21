#include <gtest/gtest.h>
#include <array>
#include <cctype>
#include <cstdint>
#include <initializer_list>
#include <limits>
#include <random>
#include <string>
#include <string_view>
#include <type_traits>

#include "xtd/math/Int.h"

using namespace xtd::utility;        // for toChars / fromChars
using namespace xtd::math;

namespace {

    using U128 = Uint<2>;
    using U256 = Uint<4>;
    using U512 = Uint<8>;
    using I128 = Int<2>;
    using I256 = Int<4>;

    constexpr uint64_t MAX = std::numeric_limits<uint64_t>::max();
    constexpr uint64_t HIGH = uint64_t{1} << 63; // only the top bit set

    // Construct a big integer from its limbs.
    template<size_t N>
    Uint<N> makeUint(const uint64_t (&limbs)[N])
    {
        Uint<N> result;

        for (size_t i = 0; i < N; ++i) result[i] = limbs[i];

        return result;
    }

    template<size_t N>
    Int<N> makeInt(const uint64_t (&limbs)[N])
    {
        Int<N> result;

        for (size_t i = 0; i < N; ++i)
            result[i] = limbs[i];

        return result;
    }

    // A big integer whose low limb is `value` and whose other limbs are zero.
    template<typename T>
    constexpr T fromU64(uint64_t value)
    {
        T result{};

        for (size_t i = 0; i < T::size(); ++i) result[i] = 0;
        result[0] = value;

        return result;
    }

    // Sign-extended 128-bit value.
    I128 i128(int64_t value)
    {
        return makeInt<2>({static_cast<uint64_t>(value), value < 0 ? MAX : 0});
    }

    // Compare integers limb by limb.
    template<typename T>
    void expectEqual(const T& actual, const T& expected)
    {
        for (size_t i = 0; i < T::size(); ++i)
            EXPECT_EQ(actual[i], expected[i]) << "Mismatch at limb " << i;
    }

    // Width-independent value check, for literals with a deduced size.
    // `limbs` are the low limbs, every limb above them must equal `fill`
    // (0 for non-negative values, MAX for negative ones).
    template<typename T>
    void expectLimbs(const T& actual, std::initializer_list<uint64_t> limbs, uint64_t fill = 0)
    {
        ASSERT_GE(T::size(), limbs.size()) << "Type is too narrow for the value";

        size_t i = 0;

        for (const uint64_t limb : limbs)
        {
            EXPECT_EQ(actual[i], limb) << "Mismatch at limb " << i;
            ++i;
        }

        for (; i < T::size(); ++i)
            EXPECT_EQ(actual[i], fill) << "Mismatch at limb " << i;
    }

    template<typename Expected, typename Actual>
    constexpr bool hasType(const Actual&)
    {
        return std::is_same_v<Expected, std::remove_cv_t<Actual>>;
    }

    template<typename T>
    size_t limbCount(const T&)
    {
        return T::size();
    }

    // ------------------------------------------------------------
    // Parser adapters. If toChars / fromChars have a different
    // namespace or header, these are the main place to adjust.
    // ------------------------------------------------------------

    template<bool Plus = false, typename T>
    std::string toText(const T& value, size_t base = 10)
    {
        std::string buffer(T::size() * 64 + 2, '\0'); // base 2 + sign fits

        char* const first = buffer.data();
        char* const last = first + buffer.size();
        char* const end = toChars<Plus>(first, last, value, base);

        if (end < first || end > last)
        {
            ADD_FAILURE() << "toChars returned a pointer outside the buffer";
            return {};
        }

        return std::string(first, end);
    }

    // Runs fromChars on `text`; `consumed` receives how far the parser got.
    template<typename T>
    T parseSome(std::string text, size_t& consumed, size_t base = 10)
    {
        T result = fromU64<T>(0);

        char* const first = text.data();
        char* const last = first + text.size();

        // Base 10 goes through the default argument on purpose.
        const char* const end = base == 10
            ? fromChars(first, last, result)
            : fromChars(first, last, result, fromU64<T>(base));

        consumed = static_cast<size_t>(end - first);

        return result;
    }

    // Like parseSome, but the whole string must be consumed.
    template<typename T>
    T parse(const std::string& text, size_t base = 10)
    {
        size_t consumed = 0;
        const T result = parseSome<T>(text, consumed, base);

        EXPECT_EQ(consumed, text.size()) << "fromChars did not consume all of \"" << text << '"';

        return result;
    }

    std::string lower(std::string text)
    {
        for (char& c : text) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));

        return text;
    }

    // ------------------------------------------------------------
    // Helpers for randomized tests (fixed seeds, so reproducible)
    // ------------------------------------------------------------

    // Biased towards the values that break carry / borrow / division logic.
    uint64_t interestingLimb(std::mt19937_64& rng)
    {
        switch (rng() % 8)
        {
            case 0: return 0;
            case 1: return 1;
            case 2: return MAX;
            case 3: return MAX - 1;
            case 4: return HIGH;
            case 5: return rng() & 0xFFFF;
            default: return rng();
        }
    }

    // Random number of significant limbs, so divisor lengths vary.
    template<typename T>
    T randomValue(std::mt19937_64& rng)
    {
        T result = fromU64<T>(0);
        const size_t used = 1 + rng() % T::size();

        for (size_t i = 0; i < used; ++i) result[i] = interestingLimb(rng);

        return result;
    }

    template<typename T>
    bool isZero(const T& value)
    {
        for (size_t i = 0; i < T::size(); ++i)
            if (value[i] != 0) return false;

        return true;
    }

    template<typename T>
    bool unsignedLess(const T& a, const T& b)
    {
        for (size_t i = T::size(); i-- > 0;)
            if (a[i] != b[i]) return a[i] < b[i];

        return false;
    }

#ifdef __SIZEOF_INT128__
    // The compiler's native 128-bit integers serve as an independent reference.
    __extension__ typedef unsigned __int128 Native;
    __extension__ typedef __int128 NativeSigned;

    template<typename T>
    Native toNative(const T& value)
    {
        return (static_cast<Native>(value[1]) << 64) | value[0];
    }

    template<typename T>
    void expectNative(const T& actual, Native expected, const char* operation)
    {
        EXPECT_EQ(actual[0], static_cast<uint64_t>(expected)) << operation << ", limb 0";
        EXPECT_EQ(actual[1], static_cast<uint64_t>(expected >> 64)) << operation << ", limb 1";
    }

    std::string nativeToText(Native value, unsigned base)
    {
        std::string result;

        do
        {
            result.insert(result.begin(), "0123456789abcdefghijklmnopqrstuvwxyz"[static_cast<unsigned>(value % base)]);
            value /= base;
        } while (value != 0);

        return result;
    }
#endif

    // ------------------------------------------------------------
    // Addition
    // ------------------------------------------------------------

    TEST(BigIntArithmetic, Addition)
    {
        // (2^64 - 1) + 1 = 2^64
        const U128 a = makeUint<2>({MAX, 0});
        const U128 b = makeUint<2>({1, 0});

        const U128 expected = makeUint<2>({0, 1});

        expectEqual(a + b, expected);
    }

    TEST(BigIntArithmetic, AdditionWithCarryPropagation)
    {
        const U128 a = makeUint<2>({MAX, MAX});
        const U128 b = makeUint<2>({1, 0});

        // Overflow beyond the two-limb representation is discarded.
        const U128 expected = makeUint<2>({0, 0});

        expectEqual(a + b, expected);
    }

    TEST(BigIntArithmetic, AdditionCarryRipplesThroughAllLimbs)
    {
        const U256 a = makeUint<4>({MAX, MAX, MAX, 0});
        const U256 b = makeUint<4>({1, 0, 0, 0});

        expectEqual(a + b, makeUint<4>({0, 0, 0, 1}));
        expectEqual(b + a, makeUint<4>({0, 0, 0, 1}));
    }

    TEST(BigIntArithmetic, AdditionWithMaxLimbAndIncomingCarry)
    {
        // Limb 1 is MAX + MAX + carry: the case naive carry detection gets wrong.
        const U256 a = makeUint<4>({MAX, MAX, 0, 0});
        const U256 b = makeUint<4>({MAX, MAX, 0, 0});

        expectEqual(a + b, makeUint<4>({MAX - 1, MAX, 1, 0}));
    }

    TEST(BigIntArithmetic, AdditionWithIndependentCarries)
    {
        const U256 a = makeUint<4>({MAX, 0, MAX, 0});
        const U256 b = makeUint<4>({1, 0, 1, 0});

        expectEqual(a + b, makeUint<4>({0, 1, 0, 1}));
    }

    // ------------------------------------------------------------
    // Subtraction
    // ------------------------------------------------------------

    TEST(BigIntArithmetic, Subtraction)
    {
        // 2^64 - 1
        const U128 a = makeUint<2>({0, 1});
        const U128 b = makeUint<2>({1, 0});

        const U128 expected = makeUint<2>({MAX, 0});

        expectEqual(a - b, expected);
    }

    TEST(BigIntArithmetic, SubtractionWithBorrowPropagation)
    {
        const U128 a = makeUint<2>({0, 0});
        const U128 b = makeUint<2>({1, 0});

        // Unsigned subtraction wraps modulo 2^128.
        const U128 expected = makeUint<2>({MAX, MAX});

        expectEqual(a - b, expected);
    }

    TEST(BigIntArithmetic, SubtractionBorrowRipplesThroughAllLimbs)
    {
        const U256 a = makeUint<4>({0, 0, 0, 1});
        const U256 b = makeUint<4>({1, 0, 0, 0});

        expectEqual(a - b, makeUint<4>({MAX, MAX, MAX, 0}));
    }

    TEST(BigIntArithmetic, SubtractionWithMaxLimbAndIncomingBorrow)
    {
        // Limb 1 is 0 - MAX - borrow.
        const U256 a = makeUint<4>({0, 0, 5, 0});
        const U256 b = makeUint<4>({1, MAX, 0, 0});

        expectEqual(a - b, makeUint<4>({MAX, 0, 4, 0}));
    }

    // ------------------------------------------------------------
    // Multiplication
    // ------------------------------------------------------------

    TEST(BigIntArithmetic, Multiplication)
    {
        // (2^65 - 1) * 2 = 2^66 - 2
        const U128 a = makeUint<2>({MAX, 1});
        const U128 b = makeUint<2>({2, 0});

        const U128 expected = makeUint<2>({MAX - 1, 3});

        expectEqual(a * b, expected);
    }

    TEST(BigIntArithmetic, MultiplicationByZero)
    {
        const U128 a = makeUint<2>({MAX, MAX});
        const U128 b = makeUint<2>({0, 0});

        const U128 expected = makeUint<2>({0, 0});

        expectEqual(a * b, expected);
    }

    TEST(BigIntArithmetic, MultiplicationByOne)
    {
        const U256 a = makeUint<4>({1, 2, 3, 4});
        const U256 one = fromU64<U256>(1);

        expectEqual(a * one, a);
        expectEqual(one * a, a);
    }

    TEST(BigIntArithmetic, MultiplicationOfMaxLimbs)
    {
        // (2^64 - 1)^2 = 2^128 - 2^65 + 1
        const U128 a = makeUint<2>({MAX, 0});

        expectEqual(a * a, makeUint<2>({1, MAX - 1}));
    }

    TEST(BigIntArithmetic, MultiplicationFullWidthCarries)
    {
        // (2^128 - 1)^2 = 2^256 - 2^129 + 1
        const U256 a = makeUint<4>({MAX, MAX, 0, 0});

        expectEqual(a * a, makeUint<4>({1, 0, MAX - 1, MAX}));
    }

    TEST(BigIntArithmetic, MultiplicationTruncates)
    {
        // 2^64 * 2^64 = 2^128, which does not fit.
        const U128 a = makeUint<2>({0, 1});
        expectEqual(a * a, makeUint<2>({0, 0}));

        // (2^128 - 1)^2 = 1 (mod 2^128)
        const U128 b = makeUint<2>({MAX, MAX});
        expectEqual(b * b, makeUint<2>({1, 0}));
    }

    TEST(BigIntArithmetic, Multiplication512)
    {
        const U512 a = makeUint<8>({0x0123456789ABCDEF, 0xFEDCBA9876543210, 0xDEADBEEFCAFEBABE, 0x0F1E2D3C4B5A6978, 0, 0, 0, 0});
        const U512 b = makeUint<8>({0x9E3779B97F4A7C15, 0xC2B2AE3D27D4EB4F, 0x165667B19E3779F9, 0x27D4EB2F165667C5, 0, 0, 0, 0});

        const U512 expected = makeUint<8>({
            0x0C93A7B79AEDA89B, 0x324F0B7059D55626, 0xAD765C1BFD8ADA93, 0xC0706AEF3EA1481D,
            0xBD24B83367652DAE, 0x1A17FE562EC861E6, 0xBEE90AE037912432, 0x025A2BC520CB8655});

        expectEqual(a * b, expected);
        expectEqual(b * a, expected);
    }

    // ------------------------------------------------------------
    // Division
    // ------------------------------------------------------------

    TEST(BigIntArithmetic, Division)
    {
        // (2^65 - 1) / 2 = 2^64 - 1
        const U128 a = makeUint<2>({MAX, 1});
        const U128 b = makeUint<2>({2, 0});

        const U128 expected = makeUint<2>({MAX, 0});

        expectEqual(a / b, expected);
    }

    TEST(BigIntArithmetic, DivisionWithoutRemainder)
    {
        const U128 a = makeUint<2>({100, 0});
        const U128 b = makeUint<2>({10, 0});

        const U128 expected = makeUint<2>({10, 0});

        const U128 res = a / b;

        expectEqual(res, expected);
    }

    TEST(BigIntArithmetic, DivisionByLargerValue)
    {
        const U128 a = makeUint<2>({MAX, 0});
        const U128 b = makeUint<2>({0, 1});

        expectEqual(a / b, makeUint<2>({0, 0}));
        expectEqual(a % b, a);
    }

    TEST(BigIntArithmetic, DivisionByItselfAndByOne)
    {
        const U256 a = makeUint<4>({1, 2, 3, 4});

        expectEqual(a / a, fromU64<U256>(1));
        expectEqual(a % a, fromU64<U256>(0));
        expectEqual(a / fromU64<U256>(1), a);
        expectEqual(a % fromU64<U256>(1), fromU64<U256>(0));
    }

    TEST(BigIntArithmetic, DivisionByPowerOfTwoLimb)
    {
        const U128 a = makeUint<2>({123, 456});
        const U128 b = makeUint<2>({0, 1}); // 2^64

        expectEqual(a / b, makeUint<2>({456, 0}));
        expectEqual(a % b, makeUint<2>({123, 0}));
    }

    TEST(BigIntArithmetic, DivisionWithMultiLimbDivisor)
    {
        // (2^128 - 1) = (2^64 + 1) * (2^64 - 1)
        const U128 a = makeUint<2>({MAX, MAX});
        const U128 b = makeUint<2>({1, 1});

        expectEqual(a / b, makeUint<2>({MAX, 0}));
        expectEqual(a % b, makeUint<2>({0, 0}));
    }

    TEST(BigIntArithmetic, DivisionWithSmallQuotientAndLargeRemainder)
    {
        const U128 a = makeUint<2>({MAX, MAX});
        const U128 b = makeUint<2>({0, HIGH});

        expectEqual(a / b, makeUint<2>({1, 0}));
        expectEqual(a % b, makeUint<2>({MAX, HIGH - 1}));
    }

    TEST(BigIntArithmetic, DivisionUnevenMultiLimb)
    {
        const U256 a = makeUint<4>({0x0123456789ABCDEF, 0xFEDCBA9876543210, 0xDEADBEEFCAFEBABE, 0x0F1E2D3C4B5A6978});
        const U256 b = makeUint<4>({0xF000000000000001, 0x7, 0, 0});

        expectEqual(a / b, makeUint<4>({0x0139A93A320F7734, 0xC5230B5A88F96FDD, 0x01E794D12BC2D2D4, 0}));
        expectEqual(a % b, makeUint<4>({0x3FE99C2D579C56BB, 0x6, 0, 0}));
    }

    // The next three stress the quotient-digit estimate and its correction
    // steps in long division (Knuth algorithm D and similar).
    TEST(BigIntArithmetic, DivisionQuotientEstimateCorrection)
    {
        const U256 a = makeUint<4>({3, 0, HIGH, 0});
        const U256 b = makeUint<4>({1, 0, HIGH >> 2, 0});

        expectEqual(a / b, makeUint<4>({3, 0, 0, 0}));
        expectEqual(a % b, makeUint<4>({0, 0, HIGH >> 2, 0}));
    }

    TEST(BigIntArithmetic, DivisionQuotientEstimateAddBack)
    {
        const U256 a = makeUint<4>({0, 0, HIGH, HIGH - 1});
        const U256 b = makeUint<4>({1, 0, HIGH, 0});

        expectEqual(a / b, makeUint<4>({MAX - 1, 0, 0, 0}));
        expectEqual(a % b, makeUint<4>({2, MAX, HIGH - 1, 0}));
    }

    TEST(BigIntArithmetic, DivisionQuotientDigitSaturated)
    {
        const U256 a = makeUint<4>({0, MAX - 1, 0, HIGH});
        const U256 b = makeUint<4>({MAX, 0, HIGH, 0});

        expectEqual(a / b, makeUint<4>({MAX, 0, 0, 0}));
        expectEqual(a % b, makeUint<4>({MAX, MAX, HIGH - 1, 0}));
    }

    // ------------------------------------------------------------
    // Modulo
    // ------------------------------------------------------------

    TEST(BigIntArithmetic, Modulo)
    {
        // (2^65 - 1) % 2 = 1
        const U128 a = makeUint<2>({MAX, 1});
        const U128 b = makeUint<2>({2, 0});

        const U128 expected = makeUint<2>({1, 0});

        expectEqual(a % b, expected);
    }

    TEST(BigIntArithmetic, ModuloWithoutRemainder)
    {
        const U128 a = makeUint<2>({100, 0});
        const U128 b = makeUint<2>({10, 0});

        const U128 expected = makeUint<2>({0, 0});

        expectEqual(a % b, expected);
    }

    // ------------------------------------------------------------
    // Signed arithmetic (two's complement, C++ division semantics)
    // ------------------------------------------------------------

    TEST(BigIntSigned, AdditionAndSubtractionAcrossZero)
    {
        expectEqual(i128(-5) + i128(3), i128(-2));
        expectEqual(i128(3) - i128(5), i128(-2));
        expectEqual(i128(-1) + i128(1), i128(0));
        expectEqual(i128(0) - i128(1), i128(-1));
        expectEqual(i128(-3) - i128(-10), i128(7));
    }

    TEST(BigIntSigned, UnaryNegation)
    {
        expectEqual(-i128(5), i128(-5));
        expectEqual(-i128(-5), i128(5));
        expectEqual(-i128(0), i128(0));
        expectEqual(-makeInt<2>({0, 1}), makeInt<2>({0, MAX}));
    }

    TEST(BigIntSigned, MultiplicationSigns)
    {
        expectEqual(i128(7) * i128(6), i128(42));
        expectEqual(i128(-7) * i128(6), i128(-42));
        expectEqual(i128(7) * i128(-6), i128(-42));
        expectEqual(i128(-7) * i128(-6), i128(42));
        expectEqual(i128(-7) * i128(0), i128(0));
    }

    TEST(BigIntSigned, DivisionTruncatesTowardZero)
    {
        expectEqual(i128(7) / i128(2), i128(3));
        expectEqual(i128(-7) / i128(2), i128(-3));
        expectEqual(i128(7) / i128(-2), i128(-3));
        expectEqual(i128(-7) / i128(-2), i128(3));
    }

    TEST(BigIntSigned, RemainderTakesSignOfDividend)
    {
        expectEqual(i128(7) % i128(2), i128(1));
        expectEqual(i128(-7) % i128(2), i128(-1));
        expectEqual(i128(7) % i128(-2), i128(1));
        expectEqual(i128(-7) % i128(-2), i128(-1));
    }

    TEST(BigIntSigned, ValuesAroundTheLimits)
    {
        const I128 min = makeInt<2>({0, HIGH});
        const I128 max = makeInt<2>({MAX, HIGH - 1});

        expectEqual(min + max, i128(-1));
        expectEqual(min / i128(1), min);
        expectEqual(min % i128(1), i128(0));
        expectEqual(min / i128(2), makeInt<2>({0, 0xC000000000000000}));
        expectEqual(max + i128(1), min); // wraps
    }

    TEST(BigIntSigned, DivisionOfMultiLimbNegative)
    {
        // -(2^64) / 2 = -(2^63)
        const I128 a = makeInt<2>({0, MAX});

        expectEqual(a / i128(2), makeInt<2>({HIGH, MAX}));
        expectEqual(a % i128(2), i128(0));
    }

    // ------------------------------------------------------------
    // Randomized arithmetic
    // ------------------------------------------------------------

#ifdef __SIZEOF_INT128__
    TEST(BigIntRandom, UnsignedMatchesNative128)
    {
        std::mt19937_64 rng(0x5EED);

        for (int iteration = 0; iteration < 20000; ++iteration)
        {
            const U128 a = randomValue<U128>(rng);
            const U128 b = randomValue<U128>(rng);
            const Native x = toNative(a);
            const Native y = toNative(b);

            SCOPED_TRACE(testing::Message() << "a={" << a[0] << ", " << a[1]
                                            << "} b={" << b[0] << ", " << b[1] << "}");

            expectNative(a + b, x + y, "a + b");
            expectNative(a - b, x - y, "a - b");
            expectNative(a * b, x * y, "a * b");

            if (y != 0)
            {
                expectNative(a / b, x / y, "a / b");
                expectNative(a % b, x % y, "a % b");
            }

            if (HasFailure()) return; // one failing pair is enough
        }
    }

    TEST(BigIntRandom, SignedMatchesNative128)
    {
        std::mt19937_64 rng(0xBEEF);

        for (int iteration = 0; iteration < 20000; ++iteration)
        {
            I128 a = randomValue<I128>(rng);
            I128 b = randomValue<I128>(rng);

            // Sign-extend half of them, to get small negative numbers as well.
            if (rng() % 2) a[1] = (a[0] & HIGH) ? MAX : 0;
            if (rng() % 2) b[1] = (b[0] & HIGH) ? MAX : 0;

            const Native x = toNative(a);
            const Native y = toNative(b);

            SCOPED_TRACE(testing::Message() << "a={" << a[0] << ", " << a[1]
                                            << "} b={" << b[0] << ", " << b[1] << "}");

            // Wrapping results are computed unsigned to avoid UB in the reference.
            expectNative(a + b, x + y, "a + b");
            expectNative(a - b, x - y, "a - b");
            expectNative(a * b, x * y, "a * b");

            const bool overflows = x == (static_cast<Native>(1) << 127) && y == ~static_cast<Native>(0);

            if (y != 0 && !overflows)
            {
                const NativeSigned sx = static_cast<NativeSigned>(x);
                const NativeSigned sy = static_cast<NativeSigned>(y);

                expectNative(a / b, static_cast<Native>(sx / sy), "a / b");
                expectNative(a % b, static_cast<Native>(sx % sy), "a % b");
            }

            if (HasFailure()) return;
        }
    }
#endif

    TEST(BigIntRegression, DivisionSixLimbByFourLimbNoShift)
    {
        const U512 a = makeUint<8>({
            0ULL,
            18446744073709551614ULL,
            10830873257951525823ULL,
            2276369299049814670ULL,
            5838213141413340570ULL,
            18446744073709551615ULL,
            0ULL, 0ULL});

        const U512 b = makeUint<8>({
            0ULL,
            18446744073709551615ULL,
            17023943840771489539ULL,
            17993869660345557062ULL,
            0ULL, 0ULL, 0ULL, 0ULL});

        const U512 expectedQ = makeUint<8>({
            13326304658000057856ULL,
            464272474934472968ULL,
            1ULL,
            0ULL, 0ULL, 0ULL, 0ULL, 0ULL});

        const U512 expectedR = makeUint<8>({
            0ULL,
            13326304658000057854ULL,
            5866273327695140040ULL,
            1875394400002493753ULL,
            0ULL, 0ULL, 0ULL, 0ULL});

        {
            SCOPED_TRACE("quotient");
            expectEqual(a / b, expectedQ);
        }
        {
            SCOPED_TRACE("remainder");
            expectEqual(a % b, expectedR);
        }
    }

    // Too wide for a native reference, so check identities instead.
    TEST(BigIntRandom, DivisionIdentity512)
    {
        std::mt19937_64 rng(0xD1CE);

        for (int iteration = 0; iteration < 5000; ++iteration)
        {
            const U512 a = randomValue<U512>(rng);
            const U512 b = randomValue<U512>(rng);

            if (isZero(b)) continue;

            const U512 q = a / b;
            const U512 r = a % b;

            SCOPED_TRACE(testing::Message() << "iteration " << iteration);

            expectEqual(q * b + r, a);
            EXPECT_TRUE(unsignedLess(r, b)) << "remainder is not smaller than the divisor";

            if (HasFailure()) return;
        }
    }

    TEST(BigIntRandom, AddSubtractRoundTrip512)
    {
        std::mt19937_64 rng(0xCAFE);

        for (int iteration = 0; iteration < 5000; ++iteration)
        {
            const U512 a = randomValue<U512>(rng);
            const U512 b = randomValue<U512>(rng);

            SCOPED_TRACE(testing::Message() << "iteration " << iteration);

            expectEqual((a + b) - b, a);
            expectEqual((a - b) + b, a);
            expectEqual(a + b, b + a);
            expectEqual(a * b, b * a);

            if (HasFailure()) return;
        }
    }

    // ------------------------------------------------------------
    // Literals
    // ------------------------------------------------------------

    TEST(BigIntLiterals, ExplicitWidthsHaveExactTypes)
    {
        EXPECT_TRUE(hasType<U128>(1_u128));
        EXPECT_TRUE(hasType<U256>(1_u256));
        EXPECT_TRUE(hasType<U512>(1_u512));
    }

    TEST(BigIntLiterals, ExplicitWidthsZeroFillUpperLimbs)
    {
        expectLimbs(0_u128, {0, 0});
        expectLimbs(1_u256, {1, 0, 0, 0});
        expectLimbs(42_u512, {42, 0, 0, 0, 0, 0, 0, 0});
    }

    TEST(BigIntLiterals, DecimalAcrossLimbBoundaries)
    {
        expectLimbs(18446744073709551615_u128, {MAX, 0});
        expectLimbs(18446744073709551616_u128, {0, 1});
        expectLimbs(340282366920938463463374607431768211455_u128, {MAX, MAX});
    }

    TEST(BigIntLiterals, DecimalWideValues)
    {
        expectLimbs(6838010344810368174784620857671442331010845347296399899193213229014153154031_u256,
                    {0x0123456789ABCDEF, 0xFEDCBA9876543210, 0xDEADBEEFCAFEBABE, 0x0F1E2D3C4B5A6978});

        expectLimbs(115792089237316195423570985008687907853269984665640564039457584007913129639935_u256,
                    {MAX, MAX, MAX, MAX});

        expectLimbs(13407807929942597099574024998205846127479365820592393377723561443721764030073546976801874298166903427690031858186486050853753882811946569946433649006084095_u512,
                    {MAX, MAX, MAX, MAX, MAX, MAX, MAX, MAX});
    }

    TEST(BigIntLiterals, Hexadecimal)
    {
        expectLimbs(0x0123456789ABCDEFfedcba9876543210_u128, {0xFEDCBA9876543210, 0x0123456789ABCDEF});
        expectLimbs(0XaBcDeF_u128, {0xABCDEF, 0});
        expectLimbs(0x10000000000000000_u128, {0, 1});
    }

    TEST(BigIntLiterals, BinaryAndOctal)
    {
        expectLimbs(0b101_u128, {5, 0});
        expectLimbs(0B10000000000000000000000000000000000000000000000000000000000000000_u128, {0, 1});
        expectLimbs(017_u128, {15, 0});
        expectLimbs(02000000000000000000000_u128, {0, 1}); // 2^64 in octal
    }

    TEST(BigIntLiterals, DigitSeparators)
    {
        expectLimbs(1'000'000_u128, {1000000, 0});
        expectLimbs(0xFFFF'FFFF'FFFF'FFFF'0000'0000'0000'0001_u128, {1, MAX});
        expectLimbs(18'446'744'073'709'551'616_u, {0, 1});
    }

    TEST(BigIntLiterals, LeadingZerosDoNotChangeTheValue)
    {
        expectLimbs(0x00000000000000000000000000000001_u128, {1, 0});
        expectLimbs(0x0000000000000000'0000000000000001_u, {1});
    }

    TEST(BigIntLiterals, DeducedWidthHoldsUnsignedValue)
    {
        expectLimbs(0_u, {0});
        expectLimbs(100_u, {100});
        expectLimbs(18446744073709551615_u, {MAX});
        expectLimbs(18446744073709551616_u, {0, 1});
        expectLimbs(340282366920938463463374607431768211455_u, {MAX, MAX});
        expectLimbs(340282366920938463463374607431768211456_u, {0, 0, 1});
    }

    TEST(BigIntLiterals, DeducedWidthHoldsSignedValue)
    {
        expectLimbs(0_i, {0});
        expectLimbs(5_i, {5});
        expectLimbs(9223372036854775807_i, {HIGH - 1});

        // Needs a second limb, otherwise the top bit would be read as the sign.
        expectLimbs(9223372036854775808_i, {HIGH, 0});
        expectLimbs(18446744073709551615_i, {MAX, 0});

        expectLimbs(170141183460469231731687303715884105727_i, {MAX, HIGH - 1});
    }

    TEST(BigIntLiterals, NegatedSignedLiterals)
    {
        expectLimbs(-1_i, {MAX}, MAX);
        expectLimbs(-5_i, {MAX - 4}, MAX);
        expectLimbs(-9223372036854775808_i, {HIGH}, MAX);
        expectLimbs(-170141183460469231731687303715884105727_i, {1, HIGH}, MAX);
    }

    // Assumes _u / _i pick the fewest 64-bit limbs that hold the value.
    TEST(BigIntLiterals, DeducedWidthIsMinimal)
    {
        EXPECT_EQ(limbCount(0_u), 1u);
        EXPECT_EQ(limbCount(18446744073709551615_u), 1u);
        EXPECT_EQ(limbCount(18446744073709551616_u), 2u);
        EXPECT_EQ(limbCount(340282366920938463463374607431768211455_u), 2u);
        EXPECT_EQ(limbCount(340282366920938463463374607431768211456_u), 3u);

        EXPECT_EQ(limbCount(5_i), 1u);
        EXPECT_EQ(limbCount(9223372036854775807_i), 1u);
        EXPECT_EQ(limbCount(9223372036854775808_i), 2u);
    }

    TEST(BigIntLiterals, UsableInArithmetic)
    {
        expectLimbs(18446744073709551615_u128 + 1_u128, {0, 1});
        expectLimbs(12345678901234567890_u256 * 98765432109876543210_u256,
                    {0x127989C1A6DF3FF4, 0x9551B49BF4F8A3A2, 0x0000000000000003, 0x0000000000000000});
    }

    // ------------------------------------------------------------
    // fromChars
    // ------------------------------------------------------------

    TEST(BigIntFromChars, Zero)
    {
        expectEqual(parse<U128>("0"), fromU64<U128>(0));
        expectEqual(parse<I128>("0"), i128(0));
        expectEqual(parse<I128>("-0"), i128(0));
    }

    TEST(BigIntFromChars, DecimalAcrossLimbBoundaries)
    {
        expectEqual(parse<U128>("18446744073709551615"), makeUint<2>({MAX, 0}));
        expectEqual(parse<U128>("18446744073709551616"), makeUint<2>({0, 1}));
        expectEqual(parse<U128>("340282366920938463463374607431768211455"), makeUint<2>({MAX, MAX}));
    }

    TEST(BigIntFromChars, DecimalWideValues)
    {
        expectEqual(parse<U256>("6838010344810368174784620857671442331010845347296399899193213229014153154031"),
                    makeUint<4>({0x0123456789ABCDEF, 0xFEDCBA9876543210, 0xDEADBEEFCAFEBABE, 0x0F1E2D3C4B5A6978}));

        expectEqual(parse<U256>("115792089237316195423570985008687907853269984665640564039457584007913129639935"),
                    makeUint<4>({MAX, MAX, MAX, MAX}));
    }

    TEST(BigIntFromChars, OtherBases)
    {
        expectEqual(parse<U128>(std::string(128, '1'), 2), makeUint<2>({MAX, MAX}));
        expectEqual(parse<U128>("2000000000000000000000", 8), makeUint<2>({0, 1}));
        expectEqual(parse<U128>("123456789ABCDEFfedcba987654321", 16),
                    makeUint<2>({0xFFEDCBA987654321, 0x00123456789ABCDE}));
        expectEqual(parse<U256>("0F1E2D3C4B5A6978DEADBEEFCAFEBABEFEDCBA98765432100123456789ABCDEF", 16),
                    makeUint<4>({0x0123456789ABCDEF, 0xFEDCBA9876543210, 0xDEADBEEFCAFEBABE, 0x0F1E2D3C4B5A6978}));
        expectEqual(parse<U128>("zz", 36), fromU64<U128>(1295));
        expectEqual(parse<U128>("ZZ", 36), fromU64<U128>(1295));
    }

    TEST(BigIntFromChars, LeadingZerosBeyondTheTypeWidth)
    {
        expectEqual(parse<U128>(std::string(100, '0') + "42"), fromU64<U128>(42));
    }

    TEST(BigIntFromChars, SignedValuesAndLimits)
    {
        expectEqual(parse<I128>("-1"), i128(-1));
        expectEqual(parse<I128>("-42"), i128(-42));
        expectEqual(parse<I128>("170141183460469231731687303715884105727"), makeInt<2>({MAX, HIGH - 1}));
        expectEqual(parse<I128>("-170141183460469231731687303715884105728"), makeInt<2>({0, HIGH}));
        expectEqual(parse<I128>("-ff", 16), i128(-255));
    }

    TEST(BigIntFromChars, OverwritesPreviousValue)
    {
        U128 value = makeUint<2>({MAX, MAX});
        std::string text = "7";

        fromChars(text.data(), text.data() + text.size(), value);

        expectEqual(value, fromU64<U128>(7));
    }

    // Return value and error handling below follow std::from_chars.

    TEST(BigIntFromChars, StopsAtFirstInvalidCharacter)
    {
        size_t consumed = 0;

        expectEqual(parseSome<U128>("123abc", consumed), fromU64<U128>(123));
        EXPECT_EQ(consumed, 3u);

        expectEqual(parseSome<U128>("1012", consumed, 2), fromU64<U128>(5));
        EXPECT_EQ(consumed, 3u);

        expectEqual(parseSome<U128>("19", consumed, 8), fromU64<U128>(1));
        EXPECT_EQ(consumed, 1u);

        expectEqual(parseSome<U128>("fg", consumed, 16), fromU64<U128>(15));
        EXPECT_EQ(consumed, 1u);

        expectEqual(parseSome<I128>("-12-3", consumed), i128(-12));
        EXPECT_EQ(consumed, 3u);
    }

    TEST(BigIntFromChars, RespectsEndPointer)
    {
        std::string text = "123456";
        U128 value = fromU64<U128>(0);

        const char* const end = fromChars(text.data(), text.data() + 3, value);

        EXPECT_EQ(end, text.data() + 3);
        expectEqual(value, fromU64<U128>(123));
    }

    TEST(BigIntFromChars, NoDigitsConsumesNothing)
    {
        for (const char* text : {"", "xyz", " 1"})
        {
            size_t consumed = 99;
            parseSome<U128>(text, consumed);

            EXPECT_EQ(consumed, 0u) << "input: \"" << text << '"';
        }

        for (const char* text : {"", "-", "-x"})
        {
            size_t consumed = 99;
            parseSome<I128>(text, consumed);

            EXPECT_EQ(consumed, 0u) << "input: \"" << text << '"';
        }
    }

    TEST(BigIntFromChars, UnsignedRejectsMinusSign)
    {
        size_t consumed = 99;
        parseSome<U128>("-1", consumed);

        EXPECT_EQ(consumed, 0u);
    }

    // ------------------------------------------------------------
    // toChars
    // ------------------------------------------------------------

    TEST(BigIntToChars, Zero)
    {
        EXPECT_EQ(toText(fromU64<U128>(0)), "0");
        EXPECT_EQ(toText(fromU64<U512>(0), 2), "0");
        EXPECT_EQ(toText(i128(0)), "0");
    }

    TEST(BigIntToChars, DecimalAcrossLimbBoundaries)
    {
        EXPECT_EQ(toText(makeUint<2>({MAX, 0})), "18446744073709551615");
        EXPECT_EQ(toText(makeUint<2>({0, 1})), "18446744073709551616");
        EXPECT_EQ(toText(makeUint<2>({MAX, MAX})), "340282366920938463463374607431768211455");
    }

    // Catches missing zero padding when digits are produced in chunks (10^19).
    TEST(BigIntToChars, KeepsInteriorZeros)
    {
        EXPECT_EQ(toText(makeUint<2>({0x8AC7230489E80000, 0})), "1" + std::string(19, '0'));
        EXPECT_EQ(toText(makeUint<2>({0x098A224000000007, 0x4B3B4CA85A86C47A})), "1" + std::string(37, '0') + "7");
        EXPECT_EQ(toText(makeUint<4>({0x4A00000000000000, 0xEBFDCB54864ADA83, 0x28C87CB5C89A2571, 0})),
                  "1" + std::string(57, '0'));
    }

    TEST(BigIntToChars, WideValues)
    {
        const U256 p = makeUint<4>({0x0123456789ABCDEF, 0xFEDCBA9876543210, 0xDEADBEEFCAFEBABE, 0x0F1E2D3C4B5A6978});

        EXPECT_EQ(toText(p), "6838010344810368174784620857671442331010845347296399899193213229014153154031");

        EXPECT_EQ(toText(makeUint<8>({MAX, MAX, MAX, MAX, MAX, MAX, MAX, MAX})),
                  "13407807929942597099574024998205846127479365820592393377723561443721764030073546976801874298166903427690031858186486050853753882811946569946433649006084095");
    }

    TEST(BigIntToChars, OtherBases)
    {
        const U256 p = makeUint<4>({0x0123456789ABCDEF, 0xFEDCBA9876543210, 0xDEADBEEFCAFEBABE, 0x0F1E2D3C4B5A6978});

        // Letter case is not asserted.
        EXPECT_EQ(lower(toText(p, 16)), "f1e2d3c4b5a6978deadbeefcafebabefedcba98765432100123456789abcdef");
        EXPECT_EQ(toText(p, 8), "743613236113264645706752667673745376565373766713523035452062040004432126361152746757");
        EXPECT_EQ(lower(toText(p, 36)), "dkbty5hi4lqctnhcodz5nytfh6mi7xiihbz0u82t85hdfjab3");
        EXPECT_EQ(toText(makeUint<2>({MAX, MAX}), 2), std::string(128, '1'));
    }

    TEST(BigIntToChars, SignedValuesAndLimits)
    {
        EXPECT_EQ(toText(i128(-1)), "-1");
        EXPECT_EQ(toText(i128(-42)), "-42");
        EXPECT_EQ(lower(toText(i128(-255), 16)), "-ff");
        EXPECT_EQ(toText(makeInt<2>({MAX, HIGH - 1})), "170141183460469231731687303715884105727");
        EXPECT_EQ(toText(makeInt<2>({0, HIGH})), "-170141183460469231731687303715884105728");
        EXPECT_EQ(toText(makeInt<4>({0, 0, 0, HIGH})),
                  "-57896044618658097711785492504343953926634992332820282019728792003956564819968");
    }

    TEST(BigIntToChars, PlusSign)
    {
        EXPECT_EQ(toText<true>(fromU64<U128>(42)), "+42");
        EXPECT_EQ(toText<true>(i128(42)), "+42");
        EXPECT_EQ(toText<true>(i128(-42)), "-42");

        // Either convention is accepted for zero.
        const std::string zero = toText<true>(i128(0));
        EXPECT_TRUE(zero == "0" || zero == "+0") << zero;
    }

    // Runs toChars on a window of `capacity` chars inside a guarded array
    // and checks that nothing outside the window was touched.
    template<bool Plus, typename T>
    std::string formatGuarded(const T& value, size_t capacity)
    {
        constexpr size_t Guard = 8;
        std::string memory(capacity + 2 * Guard, '#');

        char* const first = memory.data() + Guard;
        char* const end = toChars<Plus>(first, first + capacity, value);

        EXPECT_EQ(memory.substr(0, Guard), std::string(Guard, '#')) << "wrote before begin, capacity " << capacity;
        EXPECT_EQ(memory.substr(Guard + capacity), std::string(Guard, '#')) << "wrote past end, capacity " << capacity;

        // The return value for a short buffer is unspecified here.
        if (end < first || end > first + capacity) return {};

        return std::string(first, end);
    }

    TEST(BigIntToChars, ExactSizeBuffer)
    {
        EXPECT_EQ((formatGuarded<false>(fromU64<U128>(12345), 5)), "12345");
        EXPECT_EQ((formatGuarded<false>(i128(-12345), 6)), "-12345");
        EXPECT_EQ((formatGuarded<true>(i128(12345), 6)), "+12345");
        EXPECT_EQ((formatGuarded<false>(makeUint<2>({MAX, MAX}), 39)), "340282366920938463463374607431768211455");
    }

    TEST(BigIntToChars, ShortBufferIsNeverOverrun)
    {
        for (size_t capacity = 0; capacity < 39; ++capacity)
            formatGuarded<false>(makeUint<2>({MAX, MAX}), capacity);

        for (size_t capacity = 0; capacity < 6; ++capacity)
        {
            formatGuarded<false>(i128(-12345), capacity);
            formatGuarded<true>(i128(12345), capacity);
        }
    }

    // ------------------------------------------------------------
    // Parser round trips
    // ------------------------------------------------------------

    template<typename T>
    void checkRoundTrips(uint64_t seed)
    {
        std::mt19937_64 rng(seed);

        for (int iteration = 0; iteration < 300; ++iteration)
        {
            const T value = randomValue<T>(rng);

            for (size_t base = 2; base <= 16; ++base)
            {
                const std::string text = toText(value, base);

                SCOPED_TRACE(testing::Message() << "base " << base << ", text " << text);

                expectEqual(parse<T>(text, base), value);

                if (::testing::Test::HasFailure()) return;
            }
        }
    }

    TEST(BigIntRoundTrip, Uint128) { checkRoundTrips<U128>(1); }
    TEST(BigIntRoundTrip, Uint256) { checkRoundTrips<U256>(2); }
    // TEST(BigIntRoundTrip, Uint512) { checkRoundTrips<U512>(3); } disabled because it takes 6 secs to complete
    TEST(BigIntRoundTrip, Int128) { checkRoundTrips<I128>(4); }
    TEST(BigIntRoundTrip, Int256) { checkRoundTrips<I256>(5); }

    // Assumes fromChars accepts the '+' that toChars can produce.
    TEST(BigIntRoundTrip, PlusSignOutputParsesBack)
    {
        expectEqual(parse<U128>(toText<true>(fromU64<U128>(42))), fromU64<U128>(42));
        expectEqual(parse<I128>(toText<true>(i128(42))), i128(42));
    }

#ifdef __SIZEOF_INT128__
    // Round trips alone cannot catch a mistake made in both directions.
    TEST(BigIntRoundTrip, ToCharsMatchesNativeReference)
    {
        std::mt19937_64 rng(6);

        for (int iteration = 0; iteration < 500; ++iteration)
        {
            const U128 value = randomValue<U128>(rng);

            for (unsigned base = 2; base <= 36; ++base)
            {
                ASSERT_EQ(lower(toText(value, base)), nativeToText(toNative(value), base)) << "base " << base;
            }
        }
    }
#endif

    // ------------------------------------------------------------
    // Compile-time evaluation
    // Define XTD_TEST_SKIP_CONSTEXPR if this section does not compile.
    // ------------------------------------------------------------

#ifndef XTD_TEST_SKIP_CONSTEXPR
    constexpr bool parsesAtCompileTime()
    {
        char text[] = "18446744073709551616";
        U128 value = fromU64<U128>(0);

        const char* const end = fromChars(text, text + sizeof(text) - 1, value);

        if (end != text + sizeof(text) - 1) throw "wrong end pointer";
        if (value[0] != 0) throw "wrong low limb";
        if (value[1] != 1) throw "wrong high limb";
        return true;
    }

    constexpr bool formatsAtCompileTime()
    {
        char buffer[8]{};

        char* const end = toChars<false>(buffer, buffer + 8, fromU64<U128>(1234));

        return end == buffer + 4 && buffer[0] == '1' && buffer[1] == '2'
                                 && buffer[2] == '3' && buffer[3] == '4';
    }

    TEST(BigIntConstexpr, LiteralsAndParsers)
    {
        static_assert((18446744073709551616_u128)[1] == 1);
        static_assert(parsesAtCompileTime());
        static_assert(formatsAtCompileTime());
    }

    // The same compile time checks at runtime to see what broke
    TEST(BigIntConstexpr, LiteralsAndParsersRuntime)
    {
        char text[] = "18446744073709551616";
        U128 value = fromU64<U128>(0);
        const char* const end = fromChars(text, text + sizeof(text) - 1, value);

        EXPECT_EQ(end - text, 20);
        EXPECT_EQ(value[0], 0u);
        EXPECT_EQ(value[1], 1u);
    }
#endif

    // ------------------------------------------------------------
    // Compile smoke tests
    // ------------------------------------------------------------

    TEST(BigIntCompile, UintOperations)
    {
        U128 a = makeUint<2>({100, 1});
        U128 b = makeUint<2>({10, 0});

        auto add = a + b;
        auto sub = a - b;
        auto mul = a * b;
        auto div = a / b;
        auto mod = a % b;

        (void)add;
        (void)sub;
        (void)mul;
        (void)div;
        (void)mod;
    }

    TEST(BigIntCompile, IntOperations)
    {
        I128 a = makeInt<2>({100, 0});
        I128 b = makeInt<2>({10, 0});

        auto add = a + b;
        auto sub = a - b;
        auto mul = a * b;
        auto div = a / b;
        auto mod = a % b;

        (void)add;
        (void)sub;
        (void)mul;
        (void)div;
        (void)mod;
    }

    TEST(BigIntCompile, Iteration)
    {
        U128 value = makeUint<2>({123, 456});

        size_t count = 0;

        for (const auto limb : value)
        {
            (void)limb;
            ++count;
        }

        EXPECT_EQ(count, 2);
    }

    TEST(BigIntCompile, IterationIsLeastSignificantLimbFirst)
    {
        U256 value = makeUint<4>({1, 2, 3, 4});

        uint64_t expected = 1;

        for (const auto limb : value)
            EXPECT_EQ(limb, expected++);

        EXPECT_EQ(expected, 5u);
    }
} // namespace