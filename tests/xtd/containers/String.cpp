#include <gtest/gtest.h>

#include <cstddef>
#include <cstring>
#include <sstream>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <utility>

#include "xtd/containers/String.h"

namespace {

using xtd::containers::String;
using xtd::containers::ASCIIString;
using xtd::containers::StringBase;

// ---------------------------------------------------------------------------
// Helpers
// ---------------------------------------------------------------------------

// Widen an ASCII literal into std::basic_string<C>.
template <class C>
std::basic_string<C> widen(const char* s) {
	std::basic_string<C> r;
	for (; *s; ++s) r.push_back(static_cast<C>(*s));
	return r;
}

// Convert a StringBase to std::basic_string for content comparison that does
// not depend on StringBase::operator== being correct.
template <class C>
auto toStd(const C& s) {
	return std::basic_string<std::remove_cvref_t<std::remove_pointer_t<decltype(s.data())>>>(s.data(), s.size());
}

template <class C>
class StringBaseTest : public ::testing::Test {
protected:
	using Char = C;
	using Str = StringBase<C>;

	static Str s(const char* lit) {
		const auto w = widen<C>(lit);
		return Str(w.data(), w.size());
	}
	static C c(char ch) { return static_cast<C>(ch); }
	static std::basic_string<C> w(const char* lit) { return widen<C>(lit); }
};

using CharTypes = ::testing::Types<char, wchar_t, char16_t, char32_t>;

TYPED_TEST_SUITE(StringBaseTest, CharTypes);

// Shorthands usable inside TYPED_TEST bodies.
#define STR(lit) (TestFixture::s(lit))
#define CH(ch) (TestFixture::c(ch))
#define W(lit) (TestFixture::w(lit))

// ---------------------------------------------------------------------------
// Construction
// ---------------------------------------------------------------------------

TYPED_TEST(StringBaseTest, DefaultConstructedIsEmpty) {
	typename TestFixture::Str s;
	EXPECT_TRUE(s.empty());
	EXPECT_EQ(s.size(), 0u);
	EXPECT_EQ(s.length(), 0u);
	EXPECT_EQ(s.cStr()[0], CH('\0'));
}

TYPED_TEST(StringBaseTest, ConstructFromCString) {
	const TypeParam raw[] = {CH('a'), CH('b'), CH('c'), CH('\0')};
	typename TestFixture::Str s(raw);
	EXPECT_EQ(s.size(), 3u);
	EXPECT_EQ(toStd(s), W("abc"));
}

TYPED_TEST(StringBaseTest, ConstructFromPointerAndLength) {
	const auto raw = W("hello world");
	typename TestFixture::Str s(raw.data(), 5);
	EXPECT_EQ(toStd(s), W("hello"));
}

TYPED_TEST(StringBaseTest, ConstructFromCountAndChar) {
	typename TestFixture::Str s(4, CH('x'));
	EXPECT_EQ(toStd(s), W("xxxx"));
}

TYPED_TEST(StringBaseTest, ConstructFromInitializerList) {
	typename TestFixture::Str s{CH('a'), CH('b'), CH('c')};
	EXPECT_EQ(toStd(s), W("abc"));
}

TYPED_TEST(StringBaseTest, CopyConstructorMakesIndependentCopy) {
	auto a = STR("copy me");
	typename TestFixture::Str b(a);
	EXPECT_EQ(toStd(a), toStd(b));
	EXPECT_NE(a.data(), b.data());
	b.pushBack(CH('!'));
	EXPECT_EQ(toStd(a), W("copy me"));
	EXPECT_EQ(toStd(b), W("copy me!"));
}

TYPED_TEST(StringBaseTest, MoveConstructorTransfersContent) {
	auto a = STR("a fairly long string to avoid any small buffer optimisation");
	const auto expected = toStd(a);
	typename TestFixture::Str b(std::move(a));
	EXPECT_EQ(toStd(b), expected);
	// Moved-from must be valid (destructible/assignable); don't assume content.
	a = STR("reassigned");
	EXPECT_EQ(toStd(a), W("reassigned"));
}

TYPED_TEST(StringBaseTest, CopyAssignment) {
	auto a = STR("source");
	typename TestFixture::Str b;
	b = a;
	EXPECT_EQ(toStd(b), W("source"));
	EXPECT_EQ(toStd(a), W("source"));
}

TYPED_TEST(StringBaseTest, MoveAssignment) {
	auto a = STR("source that is long enough to be heap allocated, probably");
	const auto expected = toStd(a);
	typename TestFixture::Str b;
	b = std::move(a);
	EXPECT_EQ(toStd(b), expected);
}

TYPED_TEST(StringBaseTest, SelfAssignmentIsSafe) {
	auto a = STR("self");
	auto& ref = a;
	a = ref;
	EXPECT_EQ(toStd(a), W("self"));
}

TYPED_TEST(StringBaseTest, AssignFromCString) {
	const auto raw = W("assigned");
	typename TestFixture::Str s;
	s = raw.c_str();
	EXPECT_EQ(toStd(s), W("assigned"));
}

TYPED_TEST(StringBaseTest, AssignMethod) {
	typename TestFixture::Str s = STR("old");
	s.assign(STR("new value"));
	EXPECT_EQ(toStd(s), W("new value"));
}

// ---------------------------------------------------------------------------
// Capacity
// ---------------------------------------------------------------------------

TYPED_TEST(StringBaseTest, SizeAndLengthAgree) {
	auto s = STR("12345");
	EXPECT_EQ(s.size(), 5u);
	EXPECT_EQ(s.length(), s.size());
	EXPECT_FALSE(s.empty());
}

TYPED_TEST(StringBaseTest, ReserveIncreasesCapacityWithoutChangingContent) {
	auto s = STR("abc");
	s.reserve(100);
	EXPECT_GE(s.capacity(), 100u);
	EXPECT_EQ(toStd(s), W("abc"));
	EXPECT_EQ(s.size(), 3u);
}

TYPED_TEST(StringBaseTest, CapacityIsAtLeastSize) {
	auto s = STR("some text");
	EXPECT_GE(s.capacity(), s.size());
}

TYPED_TEST(StringBaseTest, ShrinkToFitKeepsContent) {
	auto s = STR("abc");
	s.reserve(256);
	s.shrinkToFit();
	EXPECT_GE(s.capacity(), s.size());
	EXPECT_EQ(toStd(s), W("abc"));
}

// TYPED_TEST(StringBaseTest, MaxSizeIsLargerThanZero) {
// 	typename TestFixture::Str s;
// 	EXPECT_GT(s.maxSize(), 0u);
// }

TYPED_TEST(StringBaseTest, ResizeGrowsWithFill) {
	auto s = STR("ab");
	s.resize(5, CH('-'));
	EXPECT_EQ(toStd(s), W("ab---"));
}

TYPED_TEST(StringBaseTest, ResizeGrowsWithNulByDefault) {
	auto s = STR("ab");
	s.resize(4);
	ASSERT_EQ(s.size(), 4u);
	EXPECT_EQ(s[2], CH('\0'));
	EXPECT_EQ(s[3], CH('\0'));
}

TYPED_TEST(StringBaseTest, ResizeShrinks) {
	auto s = STR("abcdef");
	s.resize(3);
	EXPECT_EQ(toStd(s), W("abc"));
	EXPECT_EQ(s.cStr()[3], CH('\0'));
}

// ---------------------------------------------------------------------------
// Element access
// ---------------------------------------------------------------------------

TYPED_TEST(StringBaseTest, SubscriptOperator) {
	auto s = STR("abc");
	EXPECT_EQ(s[0], CH('a'));
	EXPECT_EQ(s[2], CH('c'));
	s[1] = CH('X');
	EXPECT_EQ(toStd(s), W("aXc"));
}

TYPED_TEST(StringBaseTest, AtReturnsElement) {
	auto s = STR("abc");
	EXPECT_EQ(s.at(1), CH('b'));
	s.at(1) = CH('Z');
	EXPECT_EQ(toStd(s), W("aZc"));
}

TYPED_TEST(StringBaseTest, AtThrowsOutOfRange) {
	auto s = STR("abc");
	EXPECT_NO_THROW(s.at(3)); // End is always valid and contains a terminator, its safe to look it up
	EXPECT_THROW(s.at(4), std::out_of_range);
	typename TestFixture::Str empty;
	EXPECT_NO_THROW(empty.at(0)); // End is always valid and contains a terminator, its safe to look it up
	EXPECT_THROW(empty.at(1), std::out_of_range);
}

TYPED_TEST(StringBaseTest, FrontAndBack) {
	auto s = STR("abc");
	EXPECT_EQ(s.front(), CH('a'));
	EXPECT_EQ(s.back(), CH('c'));
	s.front() = CH('X');
	s.back() = CH('Y');
	EXPECT_EQ(toStd(s), W("XbY"));
}

TYPED_TEST(StringBaseTest, DataAndCStrAreNulTerminated) {
	auto s = STR("abc");
	EXPECT_EQ(s.data()[3], CH('\0'));
	EXPECT_EQ(s.cStr()[3], CH('\0'));
	EXPECT_EQ(s.cStr(), s.data());
}

TYPED_TEST(StringBaseTest, EmbeddedNulIsPreserved) {
	const TypeParam raw[] = {CH('a'), CH('\0'), CH('b')};
	typename TestFixture::Str s(raw, 3);
	EXPECT_EQ(s.size(), 3u);
	EXPECT_EQ(s[1], CH('\0'));
	EXPECT_EQ(s[2], CH('b'));
}

TYPED_TEST(StringBaseTest, IteratorsTraverseInOrder) {
	auto s = STR("abc");
	std::basic_string<TypeParam> collected;
	for (auto it = s.begin(); it != s.end(); ++it) collected.push_back(*it);
	EXPECT_EQ(collected, W("abc"));
}

TYPED_TEST(StringBaseTest, RangeForLoop) {
	auto s = STR("xyz");
	std::basic_string<TypeParam> collected;
	for (auto ch : s) collected.push_back(ch);
	EXPECT_EQ(collected, W("xyz"));
}

TYPED_TEST(StringBaseTest, IteratorDistanceMatchesSize) {
	auto s = STR("hello");
	EXPECT_EQ(static_cast<std::size_t>(s.end() - s.begin()), s.size());
}

// ---------------------------------------------------------------------------
// Modifiers
// ---------------------------------------------------------------------------

TYPED_TEST(StringBaseTest, ClearEmptiesString) {
	auto s = STR("abc");
	const auto cap = s.capacity();
	s.clear();
	EXPECT_TRUE(s.empty());
	EXPECT_EQ(s.size(), 0u);
	EXPECT_EQ(s.cStr()[0], CH('\0'));
	EXPECT_GE(s.capacity(), 0u);
	(void)cap;
}

TYPED_TEST(StringBaseTest, PushBackAppendsCharacter) {
	typename TestFixture::Str s;
	s.pushBack(CH('a'));
	s.pushBack(CH('b'));
	EXPECT_EQ(toStd(s), W("ab"));
	EXPECT_EQ(s.cStr()[2], CH('\0'));
}

TYPED_TEST(StringBaseTest, PushBackManyForcesGrowth) {
	typename TestFixture::Str s;
	for (int i = 0; i < 10000; ++i) s.pushBack(CH('x'));
	EXPECT_EQ(s.size(), 10000u);
	EXPECT_EQ(s.front(), CH('x'));
	EXPECT_EQ(s.back(), CH('x'));
	EXPECT_EQ(s.cStr()[10000], CH('\0'));
}

TYPED_TEST(StringBaseTest, PopBackRemovesLastCharacter) {
	auto s = STR("abc");
	s.popBack();
	EXPECT_EQ(toStd(s), W("ab"));
	EXPECT_EQ(s.cStr()[2], CH('\0'));
}

TYPED_TEST(StringBaseTest, AppendString) {
	auto s = STR("foo");
	s.append(STR("bar"));
	EXPECT_EQ(toStd(s), W("foobar"));
}

TYPED_TEST(StringBaseTest, AppendCString) {
	const auto raw = W("bar");
	auto s = STR("foo");
	s.append(raw.c_str());
	EXPECT_EQ(toStd(s), W("foobar"));
}

TYPED_TEST(StringBaseTest, AppendCountAndChar) {
	auto s = STR("ab");
	s.append(3, CH('!'));
	EXPECT_EQ(toStd(s), W("ab!!!"));
}

TYPED_TEST(StringBaseTest, AppendSelf) {
	auto s = STR("abc");
	s.append(s);
	EXPECT_EQ(toStd(s), W("abcabc"));
}

TYPED_TEST(StringBaseTest, PlusEqualsString) {
	auto s = STR("foo");
	s += STR("bar");
	EXPECT_EQ(toStd(s), W("foobar"));
}

TYPED_TEST(StringBaseTest, PlusEqualsChar) {
	auto s = STR("foo");
	s += CH('!');
	EXPECT_EQ(toStd(s), W("foo!"));
}

// TYPED_TEST(StringBaseTest, InsertStringInMiddle) {
// 	auto s = STR("held");
// 	s.insert(2, STR("llo wor"));
// 	EXPECT_EQ(toStd(s), W("hello world"));
// }

// TYPED_TEST(StringBaseTest, InsertAtBeginningAndEnd) {
// 	auto s = STR("bc");
// 	s.insert(0, STR("a"));
// 	s.insert(s.size(), STR("d"));
// 	EXPECT_EQ(toStd(s), W("abcd"));
// }

// TYPED_TEST(StringBaseTest, InsertPastEndThrows) {
// 	auto s = STR("abc");
// 	EXPECT_THROW(s.insert(4, STR("x")), std::out_of_range);
// }

TYPED_TEST(StringBaseTest, EraseRange) {
	auto s = STR("hello world");
	s.erase(s.begin() + 5, s.begin() + 5 + 6);
	EXPECT_EQ(toStd(s), W("hello"));
}

TYPED_TEST(StringBaseTest, EraseMiddle) {
	auto s = STR("abcdef");
	s.erase(s.begin() + 1, s.begin() + 1 + 3);
	EXPECT_EQ(toStd(s), W("aef"));
}

// This will terminate in debug mode
// TYPED_TEST(StringBaseTest, EraseCountPastEndClamps) {
// 	auto s = STR("abcdef");
// 	s.erase(s.begin() + 3, s.begin() + 1000);
// 	EXPECT_EQ(toStd(s), W("abc"));
// }

// This will terminate in debug mode
// TYPED_TEST(StringBaseTest, ErasePastEndThrows) {
// 	auto s = STR("abc");
// 	EXPECT_THROW(s.erase(s.begin() + 4, s.begin() + 1), std::out_of_range);
// }

// TYPED_TEST(StringBaseTest, ReplaceWithLongerString) {
// 	auto s = STR("hello world");
// 	s.replace(6, 5, STR("everyone"));
// 	EXPECT_EQ(toStd(s), W("hello everyone"));
// }

// TYPED_TEST(StringBaseTest, ReplaceWithShorterString) {
// 	auto s = STR("hello world");
// 	s.replace(0, 5, STR("hi"));
// 	EXPECT_EQ(toStd(s), W("hi world"));
// }

// TYPED_TEST(StringBaseTest, ReplaceWithEmptyIsErase) {
// 	auto s = STR("abcdef");
// 	s.replace(2, 2, STR(""));
// 	EXPECT_EQ(toStd(s), W("abef"));
// }

TYPED_TEST(StringBaseTest, SwapExchangesContents) {
	auto a = STR("first");
	auto b = STR("second one");
	a.swap(b);
	EXPECT_EQ(toStd(a), W("second one"));
	EXPECT_EQ(toStd(b), W("first"));
}

// ---------------------------------------------------------------------------
// Operations
// ---------------------------------------------------------------------------

TYPED_TEST(StringBaseTest, SubstrBasic) {
	auto s = STR("hello world");
	EXPECT_EQ(toStd(s.substr(0, 5)), W("hello"));
	EXPECT_EQ(toStd(s.substr(6)), W("world"));
	EXPECT_EQ(toStd(s.substr(3, 3)), W("lo "));
}

// For performance reasons not supported
// TYPED_TEST(StringBaseTest, SubstrCountPastEndClamps) {
// 	auto s = STR("hello");
// 	EXPECT_EQ(toStd(s.substr(2, 1000)), W("llo"));
// }

TYPED_TEST(StringBaseTest, SubstrAtEndIsEmpty) {
	auto s = STR("hello");
	EXPECT_TRUE(s.substr(5).empty());
}

// The program terminates in debug mode, the check is not enabled in release mode
// TYPED_TEST(StringBaseTest, SubstrPastEndThrows) {
// 	auto s = STR("hello");
// 	EXPECT_THROW(s.substr(6), std::out_of_range);
// }

// TYPED_TEST(StringBaseTest, CopyToBuffer) {
// 	auto s = STR("hello");
// 	TypeParam buf[8] = {};
// 	const auto n = s.copy(buf, 3, 1);
// 	EXPECT_EQ(n, 3u);
// 	EXPECT_EQ(std::basic_string<TypeParam>(buf, n), W("ell"));
// }

// ---------------------------------------------------------------------------
// Searching
// ---------------------------------------------------------------------------

TYPED_TEST(StringBaseTest, FindSubstring) {
	auto s = STR("hello world, hello");
	EXPECT_EQ(s.find(STR("hello")), s.begin() + 0u);
	EXPECT_EQ(s.find(STR("hello"), 1), s.begin() + 13u);
	EXPECT_EQ(s.find(STR("world")), s.begin() + 6u);
}

TYPED_TEST(StringBaseTest, FindNotFoundReturnsNpos) {
	auto s = STR("hello");
	EXPECT_EQ(s.find(STR("xyz")), s.end());
}

TYPED_TEST(StringBaseTest, FindChar) {
	auto s = STR("hello");
	EXPECT_EQ(s.find(CH('l')), s.begin() + 2u);
	EXPECT_EQ(s.find(CH('l'), 3), s.begin() + 3u);
	EXPECT_EQ(s.find(CH('z')), s.end());
}

TYPED_TEST(StringBaseTest, FindEmptyNeedleReturnsStartPosition) {
	auto s = STR("hello");
	EXPECT_EQ(s.find(STR("")), s.begin() + 0u);
	EXPECT_EQ(s.find(STR(""), 3), s.begin() + 3u);
}

TYPED_TEST(StringBaseTest, FindInEmptyString) {
	typename TestFixture::Str s;
	EXPECT_EQ(s.find(CH('a')), s.end());
	EXPECT_EQ(s.find(STR("")), s.begin() + 0u);
}

TYPED_TEST(StringBaseTest, RFind) {
	auto s = STR("hello world, hello");
	EXPECT_EQ(s.rfind(STR("hello")), s.begin() + 13u);
	EXPECT_EQ(s.rfind(STR("hello"), 12), s.begin() + 0u);
	EXPECT_EQ(s.rfind(CH('o')), s.begin() + 17u);
	EXPECT_EQ(s.rfind(STR("nope")), s.end());
}

TYPED_TEST(StringBaseTest, FindFirstOf) {
	auto s = STR("hello world");
	EXPECT_EQ(s.findFirstOf(STR("ow")), s.begin() + 4u);
	EXPECT_EQ(s.findFirstOf(STR("xyz")), s.end());
}

TYPED_TEST(StringBaseTest, FindLastOf) {
	auto s = STR("hello world");
	EXPECT_EQ(s.findLastOf(STR("lo")), s.begin() + 9u);
	EXPECT_EQ(s.findLastOf(STR("xyz")), s.end());
}

// TYPED_TEST(StringBaseTest, FindFirstNotOf) {
// 	auto s = STR("aaabbb");
// 	EXPECT_EQ(s.findFirstNotOf(STR("a")), 3u);
// 	EXPECT_EQ(s.findFirstNotOf(STR("ab")), TestFixture::Str::npos);
// }

// TYPED_TEST(StringBaseTest, FindLastNotOf) {
// 	auto s = STR("aaabbb");
// 	EXPECT_EQ(s.findLastNotOf(STR("b")), 2u);
// 	EXPECT_EQ(s.findLastNotOf(STR("ab")), TestFixture::Str::npos);
// }

TYPED_TEST(StringBaseTest, StartsWith) {
	auto s = STR("hello world");
	EXPECT_TRUE(s.startsWith(STR("hello")));
	EXPECT_TRUE(s.startsWith(STR("")));
	EXPECT_TRUE(s.startsWith(s));
	EXPECT_FALSE(s.startsWith(STR("world")));
	EXPECT_FALSE(s.startsWith(STR("hello world!")));
}

TYPED_TEST(StringBaseTest, EndsWith) {
	auto s = STR("hello world");
	EXPECT_TRUE(s.endsWith(STR("world")));
	EXPECT_TRUE(s.endsWith(STR("")));
	EXPECT_TRUE(s.endsWith(s));
	EXPECT_FALSE(s.endsWith(STR("hello")));
	EXPECT_FALSE(s.endsWith(STR("!hello world")));
}

TYPED_TEST(StringBaseTest, Contains) {
	auto s = STR("hello world");
	EXPECT_TRUE(s.contains(STR("lo wo")));
	EXPECT_TRUE(s.contains(CH('w')));
	EXPECT_FALSE(s.contains(STR("xyz")));
	EXPECT_FALSE(s.contains(CH('z')));
}

// ---------------------------------------------------------------------------
// Comparison
// ---------------------------------------------------------------------------

TYPED_TEST(StringBaseTest, EqualityOperators) {
	EXPECT_TRUE(STR("abc") == STR("abc"));
	EXPECT_FALSE(STR("abc") == STR("abd"));
	EXPECT_FALSE(STR("abc") == STR("abcd"));
	EXPECT_TRUE(STR("abc") != STR("abd"));
	EXPECT_FALSE(STR("abc") != STR("abc"));
	EXPECT_TRUE(STR("") == typename TestFixture::Str());
}

TYPED_TEST(StringBaseTest, RelationalOperators) {
	EXPECT_TRUE(STR("abc") < STR("abd"));
	EXPECT_TRUE(STR("ab") < STR("abc"));
	EXPECT_TRUE(STR("abc") <= STR("abc"));
	EXPECT_TRUE(STR("abd") > STR("abc"));
	EXPECT_TRUE(STR("abc") >= STR("abc"));
	EXPECT_FALSE(STR("abc") < STR("abc"));
	EXPECT_FALSE(STR("abc") > STR("abc"));
}

TYPED_TEST(StringBaseTest, CompareReturnsSignedOrdering) {
	EXPECT_EQ(STR("abc").compare(STR("abc")), 0);
	EXPECT_LT(STR("abc").compare(STR("abd")), 0);
	EXPECT_GT(STR("abd").compare(STR("abc")), 0);
	EXPECT_LT(STR("ab").compare(STR("abc")), 0);
	EXPECT_GT(STR("abc").compare(STR("ab")), 0);
}

TYPED_TEST(StringBaseTest, CompareEmptyStrings) {
	typename TestFixture::Str a, b;
	EXPECT_EQ(a.compare(b), 0);
	EXPECT_LT(a.compare(STR("x")), 0);
	EXPECT_GT(STR("x").compare(a), 0);
}

TYPED_TEST(StringBaseTest, EmbeddedNulAffectsEquality) {
	const TypeParam a[] = {CH('a'), CH('\0'), CH('b')};
	const TypeParam b[] = {CH('a'), CH('\0'), CH('c')};
	EXPECT_FALSE(typename TestFixture::Str(a, 3) == typename TestFixture::Str(b, 3));
}

// ---------------------------------------------------------------------------
// Concatenation
// ---------------------------------------------------------------------------

TYPED_TEST(StringBaseTest, PlusOperatorConcatenates) {
	typename TestFixture::Str r = STR("foo") + STR("bar");
	EXPECT_EQ(toStd(r), W("foobar"));
}

TYPED_TEST(StringBaseTest, PlusOperatorDoesNotModifyOperands) {
	typename TestFixture::Str a = STR("foo");
	typename TestFixture::Str b = STR("bar");
	typename TestFixture::Str r = a + b;
	EXPECT_EQ(toStd(a), W("foo"));
	EXPECT_EQ(toStd(b), W("bar"));
	EXPECT_EQ(toStd(r), W("foobar"));
}

TYPED_TEST(StringBaseTest, PlusOperatorWithEmpty) {
	typename TestFixture::Str empty;
	EXPECT_EQ(toStd(typename TestFixture::Str(STR("abc") + empty)), W("abc"));
	EXPECT_EQ(toStd(typename TestFixture::Str(empty + STR("abc"))), W("abc"));
}

TYPED_TEST(StringBaseTest, PlusOperatorWithChar) {
	EXPECT_EQ(toStd(typename TestFixture::Str(STR("abc") + CH('d'))), W("abcd"));
}

// ---------------------------------------------------------------------------
// Invariants / stress
// ---------------------------------------------------------------------------

TYPED_TEST(StringBaseTest, AlwaysNulTerminatedAfterMutations) {
	typename TestFixture::Str s;
	s.append(STR("hello"));
	EXPECT_EQ(s.cStr()[s.size()], CH('\0'));
	// s.insert(0, STR(">> "));
	// EXPECT_EQ(s.cStr()[s.size()], CH('\0'));
	s.erase(s.begin() + 0, s.begin() + 3);
	EXPECT_EQ(s.cStr()[s.size()], CH('\0'));
	// s.replace(0, 1, STR("J"));
	// EXPECT_EQ(s.cStr()[s.size()], CH('\0'));
	s.resize(2);
	EXPECT_EQ(s.cStr()[s.size()], CH('\0'));
	s.popBack();
	EXPECT_EQ(s.cStr()[s.size()], CH('\0'));
	s.clear();
	EXPECT_EQ(s.cStr()[s.size()], CH('\0'));
}

TYPED_TEST(StringBaseTest, LargeStringRoundTrip) {
	typename TestFixture::Str s(100000, CH('q'));
	EXPECT_EQ(s.size(), 100000u);
	typename TestFixture::Str copy = s;
	EXPECT_TRUE(copy == s);
	copy.pushBack(CH('!'));
	EXPECT_FALSE(copy == s);
}

TYPED_TEST(StringBaseTest, ShortAndLongStringsBehaveTheSame) {
  // Crosses any small-string-optimisation boundary.
	for (std::size_t n : {0u, 1u, 7u, 15u, 16u, 22u, 23u, 24u, 31u, 32u, 64u, 255u}) {
		typename TestFixture::Str s(n, CH('a'));
		ASSERT_EQ(s.size(), n);
		EXPECT_EQ(s.cStr()[n], CH('\0')) << "n=" << n;
		s.pushBack(CH('b'));
		EXPECT_EQ(s.size(), n + 1) << "n=" << n;
		EXPECT_EQ(s.back(), CH('b')) << "n=" << n;
	}
}

#undef STR
#undef CH
#undef W

// ---------------------------------------------------------------------------
// ASCIIString (= StringBase<char>) specific tests
// ---------------------------------------------------------------------------

// String in xtd is UTF8, the analogue to std::string is ASCIIString

TEST(ASCIIStringTest, IsAliasForStringBaseOfChar8) {
	static_assert(std::is_same_v<ASCIIString, StringBase<char>>,
					"ASCIIString must be StringBase<char>");
	SUCCEED();
}

TEST(ASCIIStringTest, ConstructFromStringLiteral) {
	ASCIIString s("hello");
	EXPECT_EQ(s.size(), 5u);
	EXPECT_STREQ(s.cStr(), "hello");
}

TEST(ASCIIStringTest, CStrInteroperatesWithCFunctions) {
	ASCIIString s("hello");
	EXPECT_EQ(std::strlen(s.cStr()), 5u);
	EXPECT_EQ(std::strcmp(s.cStr(), "hello"), 0);
}

TEST(ASCIIStringTest, ConcatenationWithLiteral) {
	ASCIIString s("foo");
	s += "bar";
	EXPECT_STREQ(s.cStr(), "foobar");
}

TEST(ASCIIStringTest, ComparisonWithLiteral) {
	ASCIIString s("abc");
	EXPECT_TRUE(s == "abc");
	EXPECT_TRUE(s != "abd");
	EXPECT_TRUE(s < "abd");
}

TEST(ASCIIStringTest, ConstructFromStdString) {
	std::string src = "from std";
	ASCIIString s(src.data(), src.size());
	EXPECT_STREQ(s.cStr(), "from std");
}

// TEST(ASCIIStringTest, StreamInsertion) {
// 	std::ostringstream os;
// 	os << ASCIIString("streamed");
// 	EXPECT_EQ(os.str(), "streamed");
// }

// TEST(ASCIIStringTest, StreamExtractionReadsWord) {
// 	std::istringstream is("word another");
// 	ASCIIString s;
// 	is >> s;
// 	EXPECT_STREQ(s.cStr(), "word");
// }

TEST(ASCIIStringTest, ConstCorrectness) {
    const ASCIIString s("const");
    EXPECT_EQ(s.size(), 5u);
    EXPECT_EQ(s[0], 'c');
    EXPECT_EQ(s.at(4), 't');
    EXPECT_EQ(s.front(), 'c');
    EXPECT_EQ(s.back(), 't');
    EXPECT_STREQ(s.cStr(), "const");
    EXPECT_EQ(s.find('n'), s.begin() + 2u);
}

TEST(ASCIIStringTest, NoexceptSwapAndMove) {
    static_assert(std::is_nothrow_move_constructible_v<ASCIIString>,
                    "move construction should be noexcept");
    static_assert(std::is_nothrow_move_assignable_v<ASCIIString>,
                    "move assignment should be noexcept");
    SUCCEED();
}

}  // namespace