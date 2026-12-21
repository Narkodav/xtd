#include <gtest/gtest.h>

// NOTE: adjust to wherever this header actually lives in your tree
#include "xtd/containers/StringView.h"

#include <array>
#include <string>
#include <string_view>
#include <vector>

using namespace xtd::containers;

namespace {
    // StringViewBase has no known operator==, so compare through std::basic_string_view
    template<typename V>
    std::basic_string_view<typename V::ValueType> str(const V& v) {
        return { v.data(), v.size() };
    }

    template<typename V, typename It>
    size_t idx(const V& v, It it) { return static_cast<size_t>(it - v.begin()); }
}

// ---------------------------------------------------------------- construction

TEST(StringViewConstruction, Default) {
    StringView sv;
    EXPECT_TRUE(sv.empty());
    EXPECT_EQ(sv.size(), 0u);
    EXPECT_EQ(sv.begin(), sv.end());
    EXPECT_EQ(sv.data(), nullptr);
}

TEST(StringViewConstruction, FromLiteral) {
    StringView sv("hello");
    EXPECT_EQ(sv.size(), 5u);
    EXPECT_EQ(str(sv), "hello");
}

TEST(StringViewConstruction, FromEmptyLiteral) {
    StringView sv("");
    EXPECT_TRUE(sv.empty());
    EXPECT_EQ(sv.size(), 0u);
}

TEST(StringViewConstruction, FromConstCharPointer) {
    const char* p = "pointer";
    StringView sv(p);
    EXPECT_EQ(sv.size(), 7u);
    EXPECT_EQ(str(sv), "pointer");
}

TEST(StringViewConstruction, FromPointerAndSize) {
    const char* p = "hello world";
    StringView sv(p, 5);
    EXPECT_EQ(str(sv), "hello");
}

TEST(StringViewConstruction, FromIteratorPair) {
    const char* p = "hello world";
    StringView sv(p + 6, p + 11);
    EXPECT_EQ(str(sv), "world");
}

TEST(StringViewConstruction, FromStdString) {
    std::string s = "from std::string";
    StringView sv(s);
    EXPECT_EQ(sv.data(), s.data());
    EXPECT_EQ(sv.size(), s.size());
}

TEST(StringViewConstruction, FromStdStringView) {
    std::string_view s = "from string_view";
    StringView sv(s);
    EXPECT_EQ(sv.data(), s.data());
    EXPECT_EQ(sv.size(), s.size());
}

TEST(StringViewConstruction, FromStdVector) {
    std::vector<char> v{'a', 'b', 'c'};
    StringView sv(v);
    EXPECT_EQ(str(sv), "abc");
}

TEST(StringViewConstruction, CopyAndMove) {
    StringView a("copy me");
    StringView b(a);
    StringView c(std::move(a));
    EXPECT_EQ(str(b), "copy me");
    EXPECT_EQ(str(c), "copy me");

    StringView d;
    d = b;
    EXPECT_EQ(str(d), "copy me");
    StringView e;
    e = std::move(c);
    EXPECT_EQ(str(e), "copy me");
}

TEST(StringViewConstruction, WideAndUnicodeTypes) {
    StringViewW w(L"wide");
    StringView8 u8(u8"utf8");
    StringView16 u16(u"utf16");
    StringView32 u32(U"utf32");
    EXPECT_EQ(w.size(), 4u);
    EXPECT_EQ(u8.size(), 4u);
    EXPECT_EQ(u16.size(), 5u);
    EXPECT_EQ(u32.size(), 5u);
}

TEST(StringViewConstruction, ConstexprPointerAndSize) {
    static constexpr char data[] = "constexpr";
    constexpr StringView sv(data, 9);
    static_assert(sv.size() == 9);
    static_assert(!sv.empty());
    static_assert(sv.front() == 'c');
    static_assert(sv.back() == 'r');
    static_assert(sv[1] == 'o');
    SUCCEED();
}

// ---------------------------------------------------------------- accessors

TEST(StringViewAccess, FrontBackIndex) {
    StringView sv("abc");
    EXPECT_EQ(sv.front(), 'a');
    EXPECT_EQ(sv.back(), 'c');
    EXPECT_EQ(sv[0], 'a');
    EXPECT_EQ(sv[1], 'b');
    EXPECT_EQ(sv[2], 'c');
}

TEST(StringViewAccess, IndexingNullTerminatorAllowed) {
    // operator[] verifies _begin + i <= _end, so i == size() is permitted
    StringView sv("abc");
    EXPECT_EQ(sv[sv.size()], '\0');
}

TEST(StringViewAccess, Iterators) {
    StringView sv("abc");
    EXPECT_EQ(sv.cbegin(), sv.begin());
    EXPECT_EQ(sv.cend(), sv.end());
    EXPECT_EQ(sv.end() - sv.begin(), 3);

    std::string out;
    for (char c : sv) out += c;
    EXPECT_EQ(out, "abc");
}

TEST(StringViewAccess, Copy) {
    StringView sv("copy");
    char buf[8] = {};
    auto* end = sv.copy(buf);
    EXPECT_EQ(end, buf + 4);
    EXPECT_STREQ(buf, "copy");   // copy() also writes the terminator
}

// ---------------------------------------------------------------- substr family

TEST(StringViewSubstr, PosAndSize) {
    StringView sv("hello world");
    EXPECT_EQ(str(sv.substr(size_t{0}, size_t{5})), "hello");
    EXPECT_EQ(str(sv.substr(size_t{6}, size_t{5})), "world");
}

TEST(StringViewSubstr, PosOnly) {
    StringView sv("hello world");
    EXPECT_EQ(str(sv.substr(size_t{6})), "world");
    EXPECT_TRUE(sv.substr(sv.size()).empty());
}

TEST(StringViewSubstr, NoArgs) {
    StringView sv("hello");
    EXPECT_EQ(str(sv.substr()), "hello");
}

TEST(StringViewSubstr, IteratorRange) {
    StringView sv("hello world");
    EXPECT_EQ(str(sv.substr(sv.begin() + 2, sv.begin() + 7)), "llo w");
}

TEST(StringViewSubstr, IteratorAndSize) {
    StringView sv("hello world");
    EXPECT_EQ(str(sv.substr(sv.begin() + 6, size_t{3})), "wor");
}

TEST(StringViewSubstr, IteratorOnly) {
    StringView sv("hello world");
    EXPECT_EQ(str(sv.substr(sv.begin() + 6)), "world");
}

TEST(StringViewSubstr, LiteralZeroIsNotAnIterator) {
    // The constrained templates exist so that a literal 0 picks the SizeType overload
    StringView sv("hello");
    EXPECT_EQ(str(sv.substr(0)), "hello");
    EXPECT_EQ(str(sv.substr(0, 2)), "he");
}

TEST(StringViewSubstr, ResultTypeIsStringView) {
    StringView sv("hello");
    static_assert(std::is_same_v<decltype(sv.substr()), StringView>);
    static_assert(std::is_same_v<decltype(sv.leftstr(size_t{1})), StringView>);
    static_assert(std::is_same_v<decltype(sv.rightstr(size_t{1})), StringView>);
    SUCCEED();
}

TEST(StringViewSubstr, LeftRight) {
    StringView sv("hello world");
    EXPECT_EQ(str(sv.leftstr(size_t{5})), "hello");
    EXPECT_EQ(str(sv.leftstr(sv.begin() + 5)), "hello");
    EXPECT_EQ(str(sv.rightstr(size_t{5})), " world");
    EXPECT_EQ(str(sv.rightstr(sv.begin() + 5)), " world");
}

TEST(StringViewSubstr, Split) {
    StringView sv("hello world");
    auto [l1, r1] = sv.splitstr(size_t{5});
    EXPECT_EQ(str(l1), "hello");
    EXPECT_EQ(str(r1), " world");

    auto [l2, r2] = sv.splitstr(sv.begin() + 5);
    EXPECT_EQ(str(l2), "hello");
    EXPECT_EQ(str(r2), " world");
}

// ---------------------------------------------------------------- find

TEST(StringViewFind, CharFound) {
    StringView sv("hello world");
    EXPECT_EQ(idx(sv, sv.find('o')), 4u);
    EXPECT_EQ(idx(sv, sv.find('o', 5)), 7u);
}

TEST(StringViewFind, CharNotFound) {
    StringView sv("hello");
    EXPECT_EQ(sv.find('z'), sv.end());   // assumes xtd::utility::find returns end() on miss
}

TEST(StringViewFind, SubstringFound) {
    StringView sv("hello world, hello");
    EXPECT_EQ(idx(sv, sv.find("hello")), 0u);
    EXPECT_EQ(idx(sv, sv.find("hello", 1)), 13u);
    EXPECT_EQ(idx(sv, sv.find(StringView("world"))), 6u);
}

TEST(StringViewFind, SubstringNotFound) {
    StringView sv("hello");
    EXPECT_EQ(sv.find("xyz"), sv.end());
}

TEST(StringViewFind, FromIterator) {
    StringView sv("hello world");
    EXPECT_EQ(idx(sv, sv.find(sv.begin() + 5, 'o')), 7u);
    EXPECT_EQ(idx(sv, sv.find(sv.begin() + 1, "llo")), 2u);
}

TEST(StringViewFind, ReverseChar) {
    StringView sv("hello world");
    EXPECT_EQ(idx(sv, sv.rfind('o')), 7u);
    EXPECT_EQ(idx(sv, sv.rfind('o', 3)), 4u);   // skips the last 3 chars
}

TEST(StringViewFind, ReverseSubstring) {
    StringView sv("abc abc abc");
    EXPECT_EQ(idx(sv, sv.rfind("abc")), 8u);
}

TEST(StringViewFind, FindAny) {
    StringView sv("hello world");
    EXPECT_EQ(idx(sv, sv.findAny("xyzw")), 6u);
    EXPECT_EQ(idx(sv, sv.findAny("ol")), 2u);
    EXPECT_EQ(idx(sv, sv.findAny("ol", 3)), 3u);
}

TEST(StringViewFind, ReverseFindAny) {
    StringView sv("hello world");
    EXPECT_EQ(idx(sv, sv.rfindAny("el")), 9u);
}

// ---------------------------------------------------------------- predicates

TEST(StringViewPredicates, StartsWith) {
    StringView sv("hello world");
    EXPECT_TRUE(sv.startsWith("hello"));
    EXPECT_TRUE(sv.startsWith(""));
    EXPECT_FALSE(sv.startsWith("world"));
    EXPECT_FALSE(sv.startsWith("hello world!"));
}

TEST(StringViewPredicates, EndsWith) {
    StringView sv("hello world");
    EXPECT_TRUE(sv.endsWith("world"));
    EXPECT_TRUE(sv.endsWith(""));
    EXPECT_FALSE(sv.endsWith("hello"));
    EXPECT_FALSE(sv.endsWith("!hello world"));
}

TEST(StringViewPredicates, Contains) {
    StringView sv("hello world");
    EXPECT_TRUE(sv.contains("lo wo"));
    EXPECT_TRUE(sv.contains('w'));
    EXPECT_FALSE(sv.contains("xyz"));
    EXPECT_FALSE(sv.contains('z'));
    EXPECT_FALSE(sv.contains("hello", 1));
    EXPECT_FALSE(sv.contains('h', 1));
}

TEST(StringViewPredicates, WideVariants) {
    StringViewW sv(L"hello world");
    EXPECT_TRUE(sv.startsWith(L"hello"));
    EXPECT_TRUE(sv.endsWith(L"world"));
    EXPECT_TRUE(sv.contains(L'w'));
    EXPECT_EQ(idx(sv, sv.find(L"world")), 6u);
}

// ---------------------------------------------------------------- composition

TEST(StringViewCompose, ChainedSubstrings) {
    StringView sv("  key=value  ");
    auto trimmed = sv.substr(size_t{2}, size_t{9});
    auto eq = trimmed.find('=');
    EXPECT_EQ(str(trimmed.leftstr(eq)), "key");
    EXPECT_EQ(str(trimmed.rightstr(eq + 1)), "value");
}

TEST(StringViewCompose, SubstrOfSubstrKeepsPointers) {
    StringView sv("hello world");
    auto a = sv.substr(size_t{6});
    auto b = a.substr(size_t{1}, size_t{3});
    EXPECT_EQ(b.data(), sv.data() + 7);
    EXPECT_EQ(str(b), "orl");
}

// ---------------------------------------------------------------- FixedString / widen

TEST(FixedStringTests, ConstevalConstruction) {
    constexpr FixedString<char, 6> fs("hello");
    static_assert(fs.size() == 5);
    static_assert(fs.data()[0] == 'h');
    EXPECT_EQ(fs.size(), 5u);
}

TEST(FixedStringTests, UsableAsTemplateArgument) {
    // FixedString is a structural type, so it should work as an NTTP
    []<FixedString<char, 4> S>() { static_assert(S.size() == 3); }.template operator()<FixedString<char, 4>("abc")>();
    SUCCEED();
}

TEST(WidenTests, ToWide) {
    constexpr auto w = widen<wchar_t>("abc");
    static_assert(w.size() == 3);
    EXPECT_EQ(w[0], L'a');
    EXPECT_EQ(w[1], L'b');
    EXPECT_EQ(w[2], L'c');
}

TEST(WidenTests, ToChar16And32) {
    constexpr auto a = widen<char16_t>("xy");
    constexpr auto b = widen<char32_t>("xy");
    static_assert(a.size() == 2 && b.size() == 2);
    EXPECT_EQ(a[0], u'x');
    EXPECT_EQ(b[1], U'y');
}

TEST(WidenTests, ResultFeedsStringView) {
    static constexpr auto w = widen<wchar_t>("hello");
    StringViewW sv(w);
    EXPECT_EQ(sv.size(), 5u);
    EXPECT_TRUE(sv.startsWith(L"he"));
}