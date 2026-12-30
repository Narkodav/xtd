#include <gtest/gtest.h>
#include <cstdint>
#include <limits>
#include <string>
#include <stdexcept>


#include "xtd/utility/Format.h"
#include "xtd/containers/String.h"
#include "xtd/utility/IntString.h"
#include "xtd/utility/FloatString.h"

namespace {

using xtd::containers::StringView;

template <typename... Args>
std::string formatString(StringView fmt, Args&&... args)
{
    auto result = xtd::utility::format(
        fmt, std::forward<Args>(args)...
    );
    xtd::containers::StringBase<char> str;
    xtd::containers::Span<char> s = str;


    return std::string(result.data(), result.size());
}

template <typename CharT, typename... Args>
std::basic_string<CharT> formatStringT(
    xtd::containers::StringViewBase<CharT> fmt,
    Args&&... args)
{
    auto result = xtd::utility::format(
        fmt, std::forward<Args>(args)...
    );

    return std::basic_string<CharT>(
        result.data(), result.size()
    );
}

template <typename... Args>
consteval void formatStringConst(StringView fmt, Args&&... args)
{
    auto result = xtd::utility::format<char>(
        fmt, std::forward<Args>(args)...
    );
}

template <typename CharT, typename... Args>
consteval void formatStringConstT(xtd::containers::StringViewBase<CharT> fmt, Args&&... args)
{
    auto result = xtd::utility::format<char>(
        fmt, std::forward<Args>(args)...
    );
}

// ------------------------------------------------------------
// Basic integer formatting
// ------------------------------------------------------------

TEST(FormatterTests, FormatsPositiveInteger)
{
    EXPECT_EQ(formatString("{}", 123), "123");
    // formatStringConstT<wchar_t>(
    //             L"開始={} | "
    //             L"Decimal={sign=always width=8 align=right} | "
    //             L"Hex={base=hex width=8 align=right} | "
    //             L"Binary={base=bin width=16 align=right} | "
    //             L"終了={}",
    //             1, 42, 48879, 255, 999
    //         );
}

TEST(FormatterTests, FormatsZero)
{
    EXPECT_EQ(formatString("{}", 0), "0");
}

TEST(FormatterTests, FormatsNegativeInteger)
{
    EXPECT_EQ(formatString("{}", -123), "-123");
}

TEST(FormatterTests, FormatsPositiveAndNegativeValues)
{
    EXPECT_EQ(formatString("{} {}", 42, -42), "42 -42");
}

TEST(FormatterTests, FormatsLargeInteger)
{
    EXPECT_EQ(
        formatString("{}", std::numeric_limits<int>::max()),
        std::to_string(std::numeric_limits<int>::max())
    );
}

TEST(FormatterTests, FormatsMinimumSignedInteger)
{
    EXPECT_EQ(
        formatString("{}", std::numeric_limits<int>::min()),
        std::to_string(std::numeric_limits<int>::min())
    );
}

// ------------------------------------------------------------
// Numeric bases
// ------------------------------------------------------------

TEST(FormatterTests, FormatsDecimal)
{
    EXPECT_EQ(formatString("{base=dec}", 255), "255");
}

TEST(FormatterTests, FormatsHexadecimal)
{
    EXPECT_EQ(formatString("{base=hex}", 255), "ff");
}

TEST(FormatterTests, FormatsBinary)
{
    EXPECT_EQ(formatString("{base=bin}", 10), "1010");
}

TEST(FormatterTests, FormatsOctal)
{
    EXPECT_EQ(formatString("{base=oct}", 8), "10");
}

TEST(FormatterTests, FormatsHexadecimalWithLetters)
{
    EXPECT_EQ(formatString("{base=hex}", 48879), "beef");
}

// ------------------------------------------------------------
// Sign handling
// ------------------------------------------------------------

TEST(FormatterTests, DoesNotAddPositiveSignByDefault)
{
    EXPECT_EQ(formatString("{}", 123), "123");
}

TEST(FormatterTests, AddsPositiveSignWhenRequested)
{
    EXPECT_EQ(formatString("{sign=always}", 123), "+123");
}

TEST(FormatterTests, PreservesNegativeSignWhenRequested)
{
    EXPECT_EQ(formatString("{sign=always}", -123), "-123");
}

TEST(FormatterTests, AddsPositiveSignToZeroWhenRequested)
{
    EXPECT_EQ(formatString("{sign=always}", 0), "+0");
}

// ------------------------------------------------------------
// Width and alignment
// ------------------------------------------------------------

TEST(FormatterTests, AppliesLeftAlignment)
{
    EXPECT_EQ(
        formatString("{align=left width=5}", 42),
        "42   "
    );
}

TEST(FormatterTests, AppliesRightAlignment)
{
    EXPECT_EQ(
        formatString("{align=right width=5}", 42),
        "   42"
    );
}

TEST(FormatterTests, AppliesCustomFill)
{
    EXPECT_EQ(
        formatString("{fill='0' width=5 align=right}", 42),
        "00042"
    );
}

TEST(FormatterTests, AppliesCustomFillWithLeftAlignment)
{
    EXPECT_EQ(
        formatString("{align=left fill='0' width=5}", 42),
        "42000"
    );
}

TEST(FormatterTests, DoesNotTruncateValuesExceedingWidth)
{
    EXPECT_EQ(
        formatString("{width=2}", 12345),
        "12345"
    );
}

// ------------------------------------------------------------
// Format string handling
// ------------------------------------------------------------

TEST(FormatterTests, PreservesLeadingLiteralText)
{
    EXPECT_EQ(formatString("Value: {}", 42), "Value: 42");
}

TEST(FormatterTests, PreservesTrailingLiteralText)
{
    EXPECT_EQ(formatString("{} is the answer", 42), "42 is the answer");
}

TEST(FormatterTests, PreservesTextBetweenPlaceholders)
{
    EXPECT_EQ(formatString("{} + {} = {}", 1, 2, 3), "1 + 2 = 3");
}

TEST(FormatterTests, HandlesMultiplePlaceholders)
{
    EXPECT_EQ(formatString("{}:{}:{}", 1, 2, 3), "1:2:3");
}

TEST(FormatterTests, HandlesEmptyFormatString)
{
    EXPECT_EQ(formatString(""), "");
}

TEST(FormatterTests, HandlesLiteralTextWithoutArguments)
{
    EXPECT_EQ(formatString("Hello world"), "Hello world");
}

// ------------------------------------------------------------
// Error handling
// ------------------------------------------------------------

TEST(FormatterTests, RejectsMissingPlaceholder)
{
    EXPECT_THROW(
        formatString("Hello world", 42),
        std::runtime_error
    );
}

TEST(FormatterTests, RejectsTooFewArguments)
{
    EXPECT_THROW(
        formatString("{} {}", 42),
        std::runtime_error
    );
}

TEST(FormatterTests, RejectsInvalidBase)
{
    EXPECT_THROW(
        formatString("{base=invalid}", 42),
        std::runtime_error
    );
}

TEST(FormatterTests, RejectsInvalidAlignment)
{
    EXPECT_THROW(
        formatString("{align=center}", 42),
        std::runtime_error
    );
}

TEST(FormatterTests, RejectsMissingClosingBrace)
{
    EXPECT_THROW(
        formatString("{", 42),
        std::runtime_error
    );
}

// ------------------------------------------------------------
// UTF compatibility
// ------------------------------------------------------------

TEST(FormatterTests, SupportsUtf8FillWithSingleByteCharacters)
{
    EXPECT_EQ(
        formatString("{fill='é' width=5 align=right}", 42),
        "ééé42"
    );
}

TEST(FormatterTests, SupportsUtf8FillWithMultiByteCharacters)
{
    EXPECT_EQ(
        formatString("{fill='界' width=5 align=right}", 42),
        "界界界42"
    );
}

TEST(FormatterTests, SupportsUtf8FillWithEmoji)
{
    EXPECT_EQ(
        formatString("{fill='😀' width=5 align=right}", 42),
        "😀😀😀42"
    );
}

TEST(FormatterTests, SupportsUtf8FillWithLeftAlignment)
{
    EXPECT_EQ(
        formatString("{fill='界' width=5 align=left}", 42),
        "42界界界"
    );
}

TEST(FormatterTests, SupportsUtf8FillWithDefaultAlignment)
{
    EXPECT_EQ(
        formatString("{fill='界' width=5}", 42),
        "界界界42"
    );
}

TEST(FormatterTests, SupportsUnicodeLiteralPrefix)
{
    EXPECT_EQ(
        formatString("値: {}", 42),
        "値: 42"
    );
}

TEST(FormatterTests, SupportsUnicodeLiteralSuffix)
{
    EXPECT_EQ(
        formatString("{} 個", 42),
        "42 個"
    );
}

TEST(FormatterTests, SupportsUnicodeBetweenPlaceholders)
{
    EXPECT_EQ(
        formatString("{} → {} → {}", 1, 2, 3),
        "1 → 2 → 3"
    );
}

TEST(FormatterTests, SupportsMixedUnicodeAndAscii)
{
    EXPECT_EQ(
        formatString("Value: {} — 値: {}", 42, 100),
        "Value: 42 — 値: 100"
    );
}

TEST(FormatterTests, SupportsUnicodeFillWithHexadecimal)
{
    EXPECT_EQ(
        formatString("{base=hex fill='界' width=8 align=right}", 255),
        "界界界界界界ff"
    );
}

TEST(FormatterTests, SupportsUnicodeFillWithPositiveSign)
{
    EXPECT_EQ(
        formatString(
            "{sign=always fill='★' width=6 align=right}",
            42
        ),
        "★★★+42"
    );
}

TEST(FormatterTests, SupportsUnicodeFillWithNegativeNumber)
{
    EXPECT_EQ(
        formatString(
            "{fill='界' width=6 align=right}",
            -42
        ),
        "界界界-42"
    );
}

TEST(FormatterTests, SupportsUnicodeFillWithZero)
{
    EXPECT_EQ(
        formatString(
            "{fill='猫' width=5 align=right}",
            0
        ),
        "猫猫猫猫0"
    );
}

TEST(FormatterTests, SupportsUnicodeFillWithLargeWidth)
{
    EXPECT_EQ(
        formatString(
            "{fill='界' width=10 align=right}",
            123
        ),
        "界界界界界界界123"
    );
}

TEST(FormatterTests, SupportsUtf8FourByteCharacters)
{
    EXPECT_EQ(
        formatString("𐍈 {}", 42),
        "𐍈 42"
    );
}

TEST(FormatterTests, SupportsUtf8MixedCodePointLengths)
{
    EXPECT_EQ(
        formatString("Aé界😀 {}", 42),
        "Aé界😀 42"
    );
}

// ------------------------------------------------------------
// UTF-16 compatibility (char16_t)
// ------------------------------------------------------------

TEST(FormatterTests, SupportsUtf16Ascii)
{
    EXPECT_EQ(
        formatStringT<char16_t>(u"Value: {}", 42),
        u"Value: 42"
    );
}

TEST(FormatterTests, SupportsUtf16UnicodeLiterals)
{
    EXPECT_EQ(
        formatStringT<char16_t>(u"値={} → 結果={}", 42, 100),
        u"値=42 → 結果=100"
    );
}

TEST(FormatterTests, SupportsUtf16SingleCodeUnitFill)
{
    EXPECT_EQ(
        formatStringT<char16_t>(u"{fill='界' width=5 align=right}", 42),
        u"界界界42"
    );
}

TEST(FormatterTests, SupportsUtf16Emoji)
{
    EXPECT_EQ(
        formatStringT<char16_t>(u"😀 {}", 42),
        u"😀 42"
    );
}

TEST(FormatterTests, SupportsUtf16EmojiFill)
{
    EXPECT_EQ(
        formatStringT<char16_t>(u"{fill='😀' width=5 align=right}", 42),
        u"😀😀😀42"
    );
}

TEST(FormatterTests, SupportsUtf16LeftAlignment)
{
    EXPECT_EQ(
        formatStringT<char16_t>(u"{fill='界' width=5 align=left}", 42),
        u"42界界界"
    );
}

TEST(FormatterTests, SupportsUtf16Hexadecimal)
{
    EXPECT_EQ(
        formatStringT<char16_t>(u"{base=hex}", 48879),
        u"beef"
    );
}

TEST(FormatterTests, SupportsUtf16ComplexFormatting)
{
    EXPECT_EQ(
        formatStringT<char16_t>(
            u"値={sign=always width=8 align=right} | "
            u"Hex={base=hex fill='0' width=8 align=right} | "
            u"Binary={base=bin width=8 align=left}",
            42, 255, 10
        ),
        u"値=     +42 | Hex=000000ff | Binary=1010    "
    );
}

TEST(FormatterTests, SupportsUtf16MixedUnicodeAndNumbers)
{
    EXPECT_EQ(
        formatStringT<char16_t>(
            u"開始={} → 数値={} → 終了={}",
            1, 12345, 999
        ),
        u"開始=1 → 数値=12345 → 終了=999"
    );
}

// ------------------------------------------------------------
// UTF-32 compatibility (char32_t)
// ------------------------------------------------------------

TEST(FormatterTests, SupportsUtf32Ascii)
{
    EXPECT_EQ(
        formatStringT<char32_t>(U"Value: {}", 42),
        U"Value: 42"
    );
}

TEST(FormatterTests, SupportsUtf32UnicodeLiterals)
{
    EXPECT_EQ(
        formatStringT<char32_t>(U"値={} → 結果={}", 42, 100),
        U"値=42 → 結果=100"
    );
}

TEST(FormatterTests, SupportsUtf32UnicodeFill)
{
    EXPECT_EQ(
        formatStringT<char32_t>(U"{fill='界' width=5 align=right}", 42),
        U"界界界42"
    );
}

TEST(FormatterTests, SupportsUtf32Emoji)
{
    EXPECT_EQ(
        formatStringT<char32_t>(U"😀 {}", 42),
        U"😀 42"
    );
}

TEST(FormatterTests, SupportsUtf32EmojiFill)
{
    EXPECT_EQ(
        formatStringT<char32_t>(U"{fill='😀' width=5 align=right}", 42),
        U"😀😀😀42"
    );
}

TEST(FormatterTests, SupportsUtf32LeftAlignment)
{
    EXPECT_EQ(
        formatStringT<char32_t>(U"{fill='界' width=5 align=left}", 42),
        U"42界界界"
    );
}

TEST(FormatterTests, SupportsUtf32Hexadecimal)
{
    EXPECT_EQ(
        formatStringT<char32_t>(U"{base=hex}", 48879),
        U"beef"
    );
}

TEST(FormatterTests, SupportsUtf32ComplexFormatting)
{
    EXPECT_EQ(
        formatStringT<char32_t>(
            U"値={sign=always width=8 align=right} | "
            U"Hex={base=hex fill='0' width=8 align=right} | "
            U"Binary={base=bin width=8 align=left}",
            42, 255, 10
        ),
        U"値=     +42 | Hex=000000ff | Binary=1010    "
    );
}

TEST(FormatterTests, SupportsUtf32SupplementaryCharacters)
{
    EXPECT_EQ(
        formatStringT<char32_t>(U"𐍈 😀 𝄞 {}", 42),
        U"𐍈 😀 𝄞 42"
    );
}

TEST(FormatterTests, SupportsUtf32MinimumInteger)
{
    EXPECT_EQ(
        formatStringT<char32_t>(U"{}", std::numeric_limits<int64_t>::min()),
        U"-9223372036854775808"
    );
}

// ------------------------------------------------------------
// Wide character compatibility (wchar_t)
// ------------------------------------------------------------

TEST(FormatterTests, SupportsWideAscii)
{
    EXPECT_EQ(
        formatStringT<wchar_t>(L"Value: {}", 42),
        L"Value: 42"
    );
}

TEST(FormatterTests, SupportsWideUnicodeLiterals)
{
    EXPECT_EQ(
        formatStringT<wchar_t>(L"値={} → 結果={}", 42, 100),
        L"値=42 → 結果=100"
    );
}

TEST(FormatterTests, SupportsWideUnicodeFill)
{
    EXPECT_EQ(
        formatStringT<wchar_t>(L"{fill='界' width=5 align=right}", 42),
        L"界界界42"
    );
}

TEST(FormatterTests, SupportsWideEmoji)
{
    EXPECT_EQ(
        formatStringT<wchar_t>(L"😀 {}", 42),
        L"😀 42"
    );
}

TEST(FormatterTests, SupportsWideEmojiFill)
{
    EXPECT_EQ(
        formatStringT<wchar_t>(L"{fill='😀' width=5 align=right}", 42),
        L"😀😀😀42"
    );
}

TEST(FormatterTests, SupportsWideLeftAlignment)
{
    EXPECT_EQ(
        formatStringT<wchar_t>(L"{fill='界' width=5 align=left}", 42),
        L"42界界界"
    );
}

TEST(FormatterTests, SupportsWideHexadecimal)
{
    EXPECT_EQ(
        formatStringT<wchar_t>(L"{base=hex}", 48879),
        L"beef"
    );
}

TEST(FormatterTests, SupportsWideComplexFormatting)
{
    EXPECT_EQ(
        formatStringT<wchar_t>(
            L"値={sign=always width=8 align=right} | "
            L"Hex={base=hex fill='0' width=8 align=right} | "
            L"Binary={base=bin width=8 align=left}",
            42, 255, 10
        ),
        L"値=     +42 | Hex=000000ff | Binary=1010    "
    );
}

TEST(FormatterTests, ReportsWideCharacterWidth)
{
    if constexpr (sizeof(wchar_t) == 2)
    {
        EXPECT_EQ(sizeof(wchar_t), 2u);

        // Supplementary characters require UTF-16 surrogate pairs.
        EXPECT_EQ(
            formatStringT<wchar_t>(L"😀 {}", 42),
            L"😀 42"
        );
    }
    else
    {
        EXPECT_EQ(sizeof(wchar_t), 4u);

        // Supplementary characters are represented by one UTF-32 code unit.
        EXPECT_EQ(
            formatStringT<wchar_t>(L"😀 {}", 42),
            L"😀 42"
        );
    }
}

// ------------------------------------------------------------
// Complex format strings and stress tests
// ------------------------------------------------------------

TEST(FormatterTests, HandlesComplexMixedFormatting)
{
    EXPECT_EQ(
        formatString(
            "Decimal: {base=dec sign=always width=8 align=right} | "
            "Hex: {base=hex width=8 align=left} | "
            "Binary: {base=bin width=12 align=right}",
            42, 255, 10
        ),
        "Decimal:      +42 | Hex: ff       | Binary:         1010"
    );
}

TEST(FormatterTests, HandlesComplexFormattingWithUnicode)
{
    EXPECT_EQ(
        formatString(
            "値={sign=always width=8 align=right} "
            "番号={fill='界' width=6 align=left} "
            "結果={base=hex}",
            42, 123, 48879
        ),
        "値=     +42 番号=123界界界 結果=beef"
    );
}

TEST(FormatterTests, HandlesMultipleDifferentBases)
{
    EXPECT_EQ(
        formatString(
            "{base=dec} {base=hex} {base=bin} {base=oct}",
            255, 255, 255, 255
        ),
        "255 ff 11111111 377"
    );
}

TEST(FormatterTests, HandlesMultipleDifferentSigns)
{
    EXPECT_EQ(
        formatString(
            "{sign=always} {} {sign=always} {}",
            42, -42, 0, -100
        ),
        "+42 -42 +0 -100"
    );
}

TEST(FormatterTests, HandlesComplexAlignmentAndFill)
{
    EXPECT_EQ(
        formatString(
            "{fill='0' width=8 align=right} | "
            "{fill='.' width=8 align=left} | "
            "{fill='*' width=8 align=right}",
            42, 123, -7
        ),
        "00000042 | 123..... | ******-7"
    );
}

TEST(FormatterTests, HandlesLongFormatString)
{
    EXPECT_EQ(
        formatString(
            "A={} B={} C={} D={} E={} F={} G={} H={} I={} J={}",
            1, 2, 3, 4, 5, 6, 7, 8, 9, 10
        ),
        "A=1 B=2 C=3 D=4 E=5 F=6 G=7 H=8 I=9 J=10"
    );
}

TEST(FormatterTests, HandlesManyPlaceholders)
{
    EXPECT_EQ(
        formatString(
            "{} {} {} {} {} {} {} {} {} {} "
            "{} {} {} {} {} {} {} {} {} {}",
            1, 2, 3, 4, 5, 6, 7, 8, 9, 10,
            11, 12, 13, 14, 15, 16, 17, 18, 19, 20
        ),
        "1 2 3 4 5 6 7 8 9 10 "
        "11 12 13 14 15 16 17 18 19 20"
    );
}

TEST(FormatterTests, HandlesRepeatedComplexPlaceholders)
{
    EXPECT_EQ(
        formatString(
            "{base=hex width=8 align=right} "
            "{base=hex width=8 align=right} "
            "{base=hex width=8 align=right}",
            255, 48879, 65535
        ),
        "      ff     beef     ffff"
    );
}

TEST(FormatterTests, HandlesLargeMixedFormatString)
{
    EXPECT_EQ(
        formatString(
            "Start: {} | "
            "Hex: {base=hex width=8 align=right} | "
            "Bin: {base=bin width=16 align=right} | "
            "Oct: {base=oct width=8 align=right} | "
            "Signed: {sign=always width=8 align=right} | "
            "End: {}",
            123,
            48879,
            255,
            64,
            -42,
            999
        ),
        "Start: 123 | "
        "Hex:     beef | "
        "Bin:         11111111 | "
        "Oct:      100 | "
        "Signed:      -42 | "
        "End: 999"
    );
}

TEST(FormatterTests, HandlesComplexFormattingWithNegativeMinimum)
{
    EXPECT_EQ(
        formatString(
            "{base=dec width=20 align=right} | "
            "{base=hex width=20 align=right}",
            std::numeric_limits<int64_t>::min(),
            std::numeric_limits<int64_t>::min()
        ),
        "-9223372036854775808 | "
        "   -8000000000000000"
    );
}

TEST(FormatterTests, HandlesComplexFormattingWithUnicodeFill)
{
    EXPECT_EQ(
        formatString(
            "{fill='界' width=10 align=right} | "
            "{fill='😀' width=10 align=left} | "
            "{fill='★' width=10 align=right}",
            42, 123, -7
        ),
        "界界界界界界界界42 | "
        "123😀😀😀😀😀😀😀 | "
        "★★★★★★★★-7"
    );
}

TEST(FormatterTests, HandlesLongUnicodeFormatString)
{
    EXPECT_EQ(
        formatString(
            "開始={} → 値={} → 結果={} → 終了={}",
            1, 42, 255, 999
        ),
        "開始=1 → 値=42 → 結果=255 → 終了=999"
    );
}

TEST(FormatterTests, HandlesRepeatedFormattingOptions)
{
    EXPECT_EQ(
        formatString(
            "{base=hex fill='0' width=8 align=right} "
            "{base=hex fill='0' width=8 align=right} "
            "{base=hex fill='0' width=8 align=right}",
            1, 16, 255
        ),
        "00000001 00000010 000000ff"
    );
}

// ------------------------------------------------------------
// Cross-character-type stress tests
// ------------------------------------------------------------

TEST(FormatterTests, HandlesComplexUtf16FormatString)
{
    EXPECT_EQ(
        formatStringT<char16_t>(
            u"開始={} | "
            u"Decimal={sign=always width=8 align=right} | "
            u"Hex={base=hex width=8 align=right} | "
            u"Binary={base=bin width=16 align=right} | "
            u"終了={}",
            1, 42, 48879, 255, 999
        ),
        u"開始=1 | "
        u"Decimal=     +42 | "
        u"Hex=    beef | "
        u"Binary=        11111111 | "
        u"終了=999"
    );
}

TEST(FormatterTests, HandlesComplexUtf32FormatString)
{
    EXPECT_EQ(
        formatStringT<char32_t>(
            U"開始={} | "
            U"Decimal={sign=always width=8 align=right} | "
            U"Hex={base=hex width=8 align=right} | "
            U"Binary={base=bin width=16 align=right} | "
            U"終了={}",
            1, 42, 48879, 255, 999
        ),
        U"開始=1 | "
        U"Decimal=     +42 | "
        U"Hex=    beef | "
        U"Binary=        11111111 | "
        U"終了=999"
    );
}

TEST(FormatterTests, HandlesComplexWideFormatString)
{
    EXPECT_EQ(
        formatStringT<wchar_t>(
            L"開始={} | "
            L"Decimal={sign=always width=8 align=right} | "
            L"Hex={base=hex width=8 align=right} | "
            L"Binary={base=bin width=16 align=right} | "
            L"終了={}",
            1, 42, 48879, 255, 999
        ),
        L"開始=1 | "
        L"Decimal=     +42 | "
        L"Hex=    beef | "
        L"Binary=        11111111 | "
        L"終了=999"
    );
}

// // ------------------------------------------------------------
// // Basic floating point formatting
// // ------------------------------------------------------------

// TEST(FormatterTests, FormatsPositiveDouble)
// {
//     EXPECT_EQ(formatString("{}", 3.5), "3.5");
//     EXPECT_EQ(formatString("{}", 0.125), "0.125");
//     EXPECT_EQ(formatString("{}", 1.0 / 8.0), "0.125");
// }

// TEST(FormatterTests, FormatsNegativeDouble)
// {
//     EXPECT_EQ(formatString("{}", -3.5), "-3.5");
//     EXPECT_EQ(formatString("{}", -0.125), "-0.125");
// }

// TEST(FormatterTests, FormatsPositiveFloat)
// {
//     EXPECT_EQ(formatString("{}", 1.5f), "1.5");
//     EXPECT_EQ(formatString("{}", 0.25f), "0.25");
// }

// TEST(FormatterTests, FormatsNegativeFloat)
// {
//     EXPECT_EQ(formatString("{}", -1.5f), "-1.5");
// }

// TEST(FormatterTests, FormatsZeroDouble)
// {
//     EXPECT_EQ(formatString("{}", 0.0), "0");
// }

// TEST(FormatterTests, FormatsNegativeZeroDouble)
// {
//     // Depends on whether the sign bit is honoured for zero.
//     EXPECT_EQ(formatString("{}", -0.0), "-0");
// }

// TEST(FormatterTests, FormatsWholeValuedDouble)
// {
//     // Shortest round-trip representation: adjust to "42" if the
//     // implementation drops the fractional part for whole values.
//     EXPECT_EQ(formatString("{}", 42.0), "42.0");
//     EXPECT_EQ(formatString("{}", -42.0), "-42.0");
// }

// TEST(FormatterTests, DropsRedundantTrailingZeros)
// {
//     EXPECT_EQ(formatString("{}", 1.100), "1.1");
//     EXPECT_EQ(formatString("{}", 100.0), "100.0");
// }

// TEST(FormatterTests, FormatsMixedIntegerAndFloatArguments)
// {
//     EXPECT_EQ(formatString("{} {}", 42, 3.5), "42 3.5");
//     EXPECT_EQ(formatString("{} {} {}", 1, 2.5, -3), "1 2.5 -3");
//     EXPECT_EQ(formatString("a={} b={} c={} d={}", 1, 2.5, 3, -4.75), "a=1 b=2.5 c=3 d=-4.75");
// }

// TEST(FormatterTests, FormatsShortestRoundTripNotFixedPrecision)
// {
//     // Guards against std::to_string-style "%f" with 6 decimals.
//     EXPECT_EQ(formatString("{}", 0.1 + 0.2), "0.30000000000000004");
//     EXPECT_EQ(formatString("{}", 1.0 / 3.0), "0.3333333333333333");
// }

// TEST(FormatterTests, FormatsVeryLargeDouble)
// {
//     EXPECT_DOUBLE_EQ(std::stod(formatString("{}", 1e300)), 1e300);
// }

// TEST(FormatterTests, FormatsVerySmallDouble)
// {
//     EXPECT_DOUBLE_EQ(std::stod(formatString("{}", 1e-300)), 1e-300);
// }

// TEST(FormatterTests, FormatsSubnormalDouble)
// {
//     const double v = std::numeric_limits<double>::denorm_min();
//     EXPECT_DOUBLE_EQ(std::stod(formatString("{}", v)), v);
// }

// TEST(FormatterTests, RoundTripsExtremeDoubles)
// {
//     for (double v : {std::numeric_limits<double>::max(),
//                      std::numeric_limits<double>::min(),
//                      std::numeric_limits<double>::lowest()})
//     {
//         EXPECT_DOUBLE_EQ(std::stod(formatString("{}", v)), v);
//     }
// }

// // ------------------------------------------------------------
// // Special values
// // ------------------------------------------------------------

// TEST(FormatterTests, FormatsInfinity)
// {
//     EXPECT_EQ(formatString("{}", std::numeric_limits<double>::infinity()), "inf");
//     EXPECT_EQ(formatString("{}", -std::numeric_limits<double>::infinity()), "-inf");
//     EXPECT_EQ(formatString("{}", std::numeric_limits<float>::infinity()), "inf");
// }

// TEST(FormatterTests, FormatsNaN)
// {
//     EXPECT_EQ(formatString("{}", std::numeric_limits<double>::quiet_NaN()), "nan");
//     EXPECT_EQ(formatString("{}", -std::numeric_limits<double>::quiet_NaN()), "nan");
//     EXPECT_EQ(formatString("{}", std::numeric_limits<float>::quiet_NaN()), "nan");
// }

// TEST(FormatterTests, FormatsInfinityWithSignAlways)
// {
//     EXPECT_EQ(formatString("{sign=always}", std::numeric_limits<double>::infinity()), "+inf");
// }

// TEST(FormatterTests, FormatsSpecialValuesAlongsideRegularArguments)
// {
//     EXPECT_EQ(
//         formatString("{} {} {}", 1.5, std::numeric_limits<double>::infinity(), -2.5),
//         "1.5 inf -2.5"
//     );
// }

// // ------------------------------------------------------------
// // Precision
// // ------------------------------------------------------------

// TEST(FormatterTests, FormatsWithZeroPrecision)
// {
//     EXPECT_EQ(formatString("{precision=0}", 3.7), "4");
//     EXPECT_EQ(formatString("{precision=0}", 3.2), "3");
// }

// TEST(FormatterTests, FormatsWithExplicitPrecision)
// {
//     EXPECT_EQ(formatString("{precision=2}", 1.23456), "1.23");
//     EXPECT_EQ(formatString("{precision=4}", 1.23456), "1.2346");
//     EXPECT_EQ(formatString("{precision=3}", 1.23456), "1.235");
// }

// TEST(FormatterTests, FormatsWithPrecisionRoundsHalfUpward)
// {
//     // Rounding mode dependent: 2.3456 -> "2.35" under both half-up and half-even.
//     EXPECT_EQ(formatString("{precision=2}", 2.3456), "2.35");
//     EXPECT_EQ(formatString("{precision=2}", -2.3456), "-2.35");
// }

// TEST(FormatterTests, FormatsWithPrecisionPadsTrailingZeros)
// {
//     EXPECT_EQ(formatString("{precision=3}", 1.5), "1.500");
//     EXPECT_EQ(formatString("{precision=3}", 0.0), "0.000");
// }

// TEST(FormatterTests, FormatsFloatWithPrecision)
// {
//     EXPECT_EQ(formatString("{precision=1}", 1.25f), "1.3");
//     EXPECT_EQ(formatString("{precision=9}", 1.0f / 3.0f), "0.333333343");
// }

// TEST(FormatterTests, FormatsWithLargePrecision)
// {
//     EXPECT_EQ(formatString("{precision=17}", 1.0), "1.00000000000000000");
// }

// // ------------------------------------------------------------
// // Sign
// // ------------------------------------------------------------

// TEST(FormatterTests, FormatsWithSignAlways)
// {
//     EXPECT_EQ(formatString("{sign=always}", 3.5), "+3.5");
//     EXPECT_EQ(formatString("{sign=always}", -3.5), "-3.5");
// }

// TEST(FormatterTests, FormatsWithSignAlwaysAndZero)
// {
//     EXPECT_EQ(formatString("{sign=always}", 0.0), "+0");
// }

// TEST(FormatterTests, FormatsWithSignNever)
// {
//     EXPECT_EQ(formatString("{sign=never}", 3.5), "3.5");
//     EXPECT_EQ(formatString("{sign=never}", -3.5), "3.5");
// }

// // ------------------------------------------------------------
// // Width, alignment and fill
// // ------------------------------------------------------------

// TEST(FormatterTests, FormatsWithWidthRightAligned)
// {
//     EXPECT_EQ(formatString("{width=10 align=right}", 3.5), "       3.5");
//     EXPECT_EQ(formatString("{width=10 align=right}", -3.5), "      -3.5");
// }

// TEST(FormatterTests, FormatsWithWidthLeftAligned)
// {
//     EXPECT_EQ(formatString("{width=10 align=left}", 3.5), "3.5       ");
// }

// TEST(FormatterTests, FormatsWithWidthCenterAligned)
// {
//     EXPECT_EQ(formatString("{width=9 align=center}", 3.5), "   3.5   ");
// }

// TEST(FormatterTests, FormatsWithZeroFill)
// {
//     EXPECT_EQ(formatString("{width=8 align=right fill='0'}", 3.5), "000003.5");
// }

// TEST(FormatterTests, FormatsWithCustomFillCharacter)
// {
//     EXPECT_EQ(formatString("{width=8 align=right fill='#'}", 3.5), "#####3.5");
// }

// TEST(FormatterTests, FormatsWithWidthShorterThanValue)
// {
//     EXPECT_EQ(formatString("{width=2 align=right}", 3.5), "3.5");
//     EXPECT_EQ(formatString("{width=2 align=left}", -1234.5), "-1234.5");
// }

// TEST(FormatterTests, FormatsAlignedWithinSurroundingText)
// {
//     EXPECT_EQ(
//         formatString("|{width=8 align=right}|", 1.5),
//         "|     1.5|"
//     );
// }

// // ------------------------------------------------------------
// // Notation
// // ------------------------------------------------------------

// TEST(FormatterTests, FormatsScientific)
// {
//     EXPECT_EQ(formatString("{type=sci precision=2}", 1234.5), "1.23e+03");
//     EXPECT_EQ(formatString("{type=sci precision=2}", -0.000125), "-1.25e-04");
// }

// TEST(FormatterTests, FormatsScientificWithDefaultPrecision)
// {
//     EXPECT_EQ(formatString("{type=sci}", 3.5), "3.500000e+00");
// }

// TEST(FormatterTests, FormatsFixed)
// {
//     EXPECT_EQ(formatString("{type=fixed precision=3}", 3.5), "3.500");
//     EXPECT_EQ(formatString("{type=fixed precision=0}", 3.5), "4");
// }

// TEST(FormatterTests, FormatsGeneral)
// {
//     EXPECT_EQ(formatString("{type=general}", 3.5), "3.5");
//     EXPECT_EQ(formatString("{type=general}", 1e300), "1e+300");
// }

// TEST(FormatterTests, FormatsHexFloat)
// {
//     EXPECT_EQ(formatString("{base=hex}", 1.0), "0x1p+0");
//     EXPECT_EQ(formatString("{base=hex}", 0.5), "0x1p-1");
// }

// // ------------------------------------------------------------
// // Compile-time formatting
// // ------------------------------------------------------------

// constexpr bool formatsTo(StringView fmt, double value, StringView expected)
// {
//     auto result = xtd::utility::format(fmt, value);
//     if (result.size() != expected.size()) return false;
//     for (std::size_t i = 0; i < result.size(); ++i)
//         if (result[i] != expected[i]) return false;
//     return true;
// }

// // static_assert(formatsTo("{}", 3.5, "3.5"));
// // static_assert(formatsTo("{}", -3.5, "-3.5"));
// // static_assert(formatsTo("{}", 0.125, "0.125"));
// // static_assert(formatsTo("{precision=2}", 1.23456, "1.23"));
// // static_assert(formatsTo("{sign=always}", 3.5, "+3.5"));
// // static_assert(formatsTo("{width=8 align=right}", 3.5, "     3.5"));

// TEST(FormatterTests, FormatsFloatAtCompileTime)
// {
//     // Mirrors formatStringConstT, kept as a runtime call for parity.
//     EXPECT_EQ(formatString("{precision=3}", 1.5), "1.500");
// }

// // ------------------------------------------------------------
// // Wide characters
// // ------------------------------------------------------------

// TEST(FormatterTests, FormatsDoubleAsWideString)
// {
//     EXPECT_EQ(formatStringT<wchar_t>(L"{}", 3.5), L"3.5");
//     EXPECT_EQ(formatStringT<wchar_t>(L"{}", -3.5), L"-3.5");
//     EXPECT_EQ(
//         formatStringT<wchar_t>(L"{sign=always width=8 align=right}", 3.5),
//         L"   +3.5"
//     );
// }

// TEST(FormatterTests, FormatsMixedWideArguments)
// {
//     EXPECT_EQ(
//         formatStringT<wchar_t>(
//             L"開始={} | Decimal={sign=always width=8 align=right} | 終了={}",
//             1.5, 42.25, 999
//         ),
//         L"開始=1.5 | Decimal=  +42.25 | 終了=999"
//     );
// }

// // ------------------------------------------------------------
// // Long composite format
// // ------------------------------------------------------------

// TEST(FormatterTests, FormatsLongFloatingPointFormat)
// {
//     EXPECT_EQ(
//         formatString(
//             "a={} | b={sign=always} | c={precision=3} | d={width=10 align=right} "
//             "| e={type=sci precision=2} | f={} | g={precision=0}",
//             1.5, -2.5, 1.0 / 3.0, 42.125, 1234.5, -0.5, 9.99
//         ),
//         "a=1.5 | b=-2.5 | c=0.333 | d=    42.125 | e=1.23e+03 | f=-0.5 | g=10"
//     );
// }

} // namespace
