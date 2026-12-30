// xtd::containers::Vector.cpp
#include <gtest/gtest.h>

#include <algorithm>
#include <memory>
#include <numeric>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "xtd/containers/Vector.h"
#include "xtd/containers/Span.h"

namespace {

// ---------------------------------------------------------------------------
// Helper type that tracks construction/destruction so we can detect leaks,
// double-destroys, and unnecessary copies.
// ---------------------------------------------------------------------------
struct Tracked {
    static inline int alive = 0;
    static inline int copies = 0;
    static inline int moves = 0;

    int value;

    static void reset() { alive = copies = moves = 0; }

    explicit Tracked(int v = 0) : value(v) { ++alive; }
    Tracked(const Tracked& o) : value(o.value) { ++alive; ++copies; }
    Tracked(Tracked&& o) noexcept : value(o.value) { o.value = -1; ++alive; ++moves; }
    Tracked& operator=(const Tracked& o) { value = o.value; ++copies; return *this; }
    Tracked& operator=(Tracked&& o) noexcept { value = o.value; o.value = -1; ++moves; return *this; }
    ~Tracked() { --alive; }

    bool operator==(const Tracked& o) const { return value == o.value; }
};

// Fixture that resets counters before each test and verifies nothing leaked.
class VectorLifetimeTest : public ::testing::Test {
protected:
    void SetUp() override { Tracked::reset(); }
    void TearDown() override { EXPECT_EQ(Tracked::alive, 0) << "Leaked or double-destroyed elements"; }
};

// ---------------------------------------------------------------------------
// Construction
// ---------------------------------------------------------------------------
TEST(VectorConstructionTest, DefaultConstructorCreatesEmptyVector) {
    xtd::containers::Vector<int> v;
    EXPECT_TRUE(v.empty());
    EXPECT_EQ(v.size(), 0u);
}

TEST(VectorConstructionTest, CountConstructorValueInitializesElements) {
    xtd::containers::Vector<int> v(5);
    ASSERT_EQ(v.size(), 5u);
    for (std::size_t i = 0; i < v.size(); ++i) {
        EXPECT_EQ(v[i], 0);
    }
}

TEST(VectorConstructionTest, CountValueConstructorFillsWithValue) {
    xtd::containers::Vector<std::string> v(3, "abc");
    ASSERT_EQ(v.size(), 3u);
    for (const auto& s : v) {
        EXPECT_EQ(s, "abc");
    }
}

TEST(VectorConstructionTest, InitializerListConstructorPreservesOrder) {
    xtd::containers::Vector<int> v{1, 2, 3, 4};
    ASSERT_EQ(v.size(), 4u);
    EXPECT_EQ(v[0], 1);
    EXPECT_EQ(v[1], 2);
    EXPECT_EQ(v[2], 3);
    EXPECT_EQ(v[3], 4);
}

TEST(VectorConstructionTest, CopyConstructorMakesIndependentDeepCopy) {
    xtd::containers::Vector<int> a{1, 2, 3};
    xtd::containers::Vector<int> b(a);

    EXPECT_EQ(a, b);
    EXPECT_NE(a.data(), b.data());

    b[0] = 99;
    EXPECT_EQ(a[0], 1);
    EXPECT_EQ(b[0], 99);
}

TEST(VectorConstructionTest, MoveConstructorStealsStorageAndEmptiesSource) {
    xtd::containers::Vector<int> a{1, 2, 3};
    const int* original = a.data();

    xtd::containers::Vector<int> b(std::move(a));

    EXPECT_EQ(b.size(), 3u);
    EXPECT_EQ(b.data(), original);
    EXPECT_TRUE(a.empty());  // NOLINT: moved-from state is specified here
}

// ---------------------------------------------------------------------------
// Assignment
// ---------------------------------------------------------------------------
TEST(VectorAssignmentTest, CopyAssignmentCopiesContents) {
    xtd::containers::Vector<int> a{1, 2, 3};
    xtd::containers::Vector<int> b{9, 9};

    b = a;

    EXPECT_EQ(a, b);
    EXPECT_NE(a.data(), b.data());
}

TEST(VectorAssignmentTest, CopyAssignmentSelfAssignmentIsSafe) {
    xtd::containers::Vector<int> a{1, 2, 3};
    auto& ref = a;
    a = ref;

    ASSERT_EQ(a.size(), 3u);
    EXPECT_EQ(a[0], 1);
    EXPECT_EQ(a[2], 3);
}

TEST(VectorAssignmentTest, MoveAssignmentTransfersOwnership) {
    xtd::containers::Vector<int> a{1, 2, 3};
    const int* original = a.data();
    xtd::containers::Vector<int> b{7};

    b = std::move(a);

    EXPECT_EQ(b.size(), 3u);
    EXPECT_EQ(b.data(), original);
    EXPECT_TRUE(a.empty());  // NOLINT
}

TEST(VectorAssignmentTest, CopyAssignmentToLargerTargetShrinksSize) {
    xtd::containers::Vector<int> a{1};
    xtd::containers::Vector<int> b{1, 2, 3, 4, 5};

    b = a;

    EXPECT_EQ(b.size(), 1u);
    EXPECT_EQ(b[0], 1);
}

// ---------------------------------------------------------------------------
// Element access
// ---------------------------------------------------------------------------
TEST(VectorAccessTest, SubscriptReadsAndWrites) {
    xtd::containers::Vector<int> v{10, 20, 30};
    v[1] = 25;
    EXPECT_EQ(v[1], 25);
}

TEST(VectorAccessTest, AtReturnsElementWhenInRange) {
    xtd::containers::Vector<int> v{10, 20, 30};
    EXPECT_EQ(v.at(0), 10);
    EXPECT_EQ(v.at(2), 30);
}

// At doesn't throw because it's freestanding safe, it aborts
// TEST(VectorAccessTest, AtThrowsOutOfRangeWhenIndexInvalid) {
//     xtd::containers::Vector<int> v{10, 20, 30};
//     EXPECT_THROW(v.at(3), std::out_of_range);
//     EXPECT_THROW(v.at(1000), std::out_of_range);
// }

// TEST(VectorAccessTest, AtThrowsOnEmptyVector) {
//     xtd::containers::Vector<int> v;
//     EXPECT_THROW(v.at(0), std::out_of_range);
// }

TEST(VectorAccessTest, FrontAndBackReturnEndpoints) {
    xtd::containers::Vector<int> v{1, 2, 3};
    EXPECT_EQ(v.front(), 1);
    EXPECT_EQ(v.back(), 3);

    v.front() = 100;
    v.back() = 300;
    EXPECT_EQ(v[0], 100);
    EXPECT_EQ(v[2], 300);
}

TEST(VectorAccessTest, FrontAndBackAreSameForSingleElement) {
    xtd::containers::Vector<int> v{42};
    EXPECT_EQ(&v.front(), &v.back());
}

TEST(VectorAccessTest, DataPointsToContiguousStorage) {
    xtd::containers::Vector<int> v{1, 2, 3};
    int* p = v.data();
    ASSERT_NE(p, nullptr);
    EXPECT_EQ(p[0], 1);
    EXPECT_EQ(p[1], 2);
    EXPECT_EQ(p[2], 3);
    EXPECT_EQ(&v[2] - &v[0], 2);
}

// ---------------------------------------------------------------------------
// Capacity
// ---------------------------------------------------------------------------
TEST(VectorCapacityTest, ReserveIncreasesCapacityWithoutChangingSize) {
    xtd::containers::Vector<int> v;
    v.reserve(100);
    EXPECT_GE(v.capacity(), 100u);
    EXPECT_EQ(v.size(), 0u);
}

// Vector can shrink capacity on reserve call, if reserved capacity is smaller than size, reservation clamps to size
// TEST(VectorCapacityTest, ReserveSmallerThanCurrentIsNoOp) {
//     xtd::containers::Vector<int> v;
//     v.reserve(50);
//     const auto cap = v.capacity();
//     v.reserve(10);
//     EXPECT_EQ(v.capacity(), cap);
// }

TEST(VectorCapacityTest, ReserveDoesNotInvalidateIfNoReallocationNeeded) {
    xtd::containers::Vector<int> v;
    v.reserve(10);
    v.pushBack(1);
    const int* before = v.data();
    for (int i = 0; i < 9; ++i) v.pushBack(i);
    EXPECT_EQ(v.data(), before);
}

TEST(VectorCapacityTest, ReservePreservesExistingElements) {
    xtd::containers::Vector<int> v{1, 2, 3};
    v.reserve(1000);
    ASSERT_EQ(v.size(), 3u);
    EXPECT_EQ(v[0], 1);
    EXPECT_EQ(v[1], 2);
    EXPECT_EQ(v[2], 3);
}

TEST(VectorCapacityTest, CapacityIsAlwaysAtLeastSize) {
    xtd::containers::Vector<int> v;
    for (int i = 0; i < 1000; ++i) {
        v.pushBack(i);
        ASSERT_GE(v.capacity(), v.size());
    }
}

TEST(VectorCapacityTest, ShrinkToFitReducesCapacityToSize) {
    xtd::containers::Vector<int> v;
    v.reserve(100);
    v.pushBack(1);
    v.pushBack(2);

    v.shrinkToFit();

    EXPECT_EQ(v.capacity(), v.size());
    EXPECT_EQ(v[0], 1);
    EXPECT_EQ(v[1], 2);
}

TEST(VectorCapacityTest, GrowthIsAmortized) {
    // Pushing N elements should not reallocate N times.
    xtd::containers::Vector<int> v;
    const int* lastData = nullptr;
    int reallocations = 0;
    for (int i = 0; i < 1024; ++i) {
        v.pushBack(i);
        if (v.data() != lastData) {
            ++reallocations;
            lastData = v.data();
        }
    }
    EXPECT_LT(reallocations, 32);
}

// ---------------------------------------------------------------------------
// Modifiers: pushBack / popBack
// ---------------------------------------------------------------------------
TEST(VectorModifierTest, PushBackAppendsElements) {
    xtd::containers::Vector<int> v;
    v.pushBack(1);
    v.pushBack(2);
    v.pushBack(3);

    ASSERT_EQ(v.size(), 3u);
    EXPECT_EQ(v.back(), 3);
    EXPECT_EQ(v.front(), 1);
}

TEST(VectorModifierTest, PushBackSurvivesManyReallocations) {
    xtd::containers::Vector<int> v;
    for (int i = 0; i < 10000; ++i) v.pushBack(i);

    ASSERT_EQ(v.size(), 10000u);
    for (int i = 0; i < 10000; ++i) {
        ASSERT_EQ(v[i], i);
    }
}

TEST(VectorModifierTest, PushBackOfOwnElementIsSafeAcrossReallocation) {
    // Classic aliasing bug: v.pushBack(v[0]) when the buffer is full.
    xtd::containers::Vector<std::string> v;
    v.pushBack("hello");
    v.shrinkToFit();
    ASSERT_EQ(v.size(), v.capacity());

    v.pushBack(v[0]);

    ASSERT_EQ(v.size(), 2u);
    EXPECT_EQ(v[0], "hello");
    EXPECT_EQ(v[1], "hello");
}

TEST(VectorModifierTest, PushBackRvalueMovesString) {
    xtd::containers::Vector<std::string> v;
    std::string s(100, 'x');
    v.pushBack(std::move(s));
    EXPECT_EQ(v[0], std::string(100, 'x'));
}

TEST(VectorModifierTest, EmplaceBackConstructsInPlaceAndReturnsReference) {
    xtd::containers::Vector<std::string> v;
    std::string& ref = *v.pushBack(5, 'z');

    EXPECT_EQ(ref, "zzzzz");
    EXPECT_EQ(&ref, &v.back());
    EXPECT_EQ(v.size(), 1u);
}

TEST(VectorModifierTest, PopBackRemovesLastElement) {
    xtd::containers::Vector<int> v{1, 2, 3};
    v.popBack();

    ASSERT_EQ(v.size(), 2u);
    EXPECT_EQ(v.back(), 2);
}

TEST(VectorModifierTest, PopBackDownToEmpty) {
    xtd::containers::Vector<int> v{1};
    v.popBack();
    EXPECT_TRUE(v.empty());
}

TEST(VectorModifierTest, PopBackDoesNotReduceCapacity) {
    xtd::containers::Vector<int> v{1, 2, 3, 4};
    const auto cap = v.capacity();
    v.popBack();
    EXPECT_EQ(v.capacity(), cap);
}

TEST(VectorModifierTest, ClearRemovesAllElementsButKeepsCapacity) {
    xtd::containers::Vector<int> v{1, 2, 3, 4, 5};
    const auto cap = v.capacity();

    v.clear();

    EXPECT_TRUE(v.empty());
    EXPECT_EQ(v.capacity(), cap);
}

TEST(VectorModifierTest, ClearOnEmptyVectorIsSafe) {
    xtd::containers::Vector<int> v;
    EXPECT_NO_THROW(v.clear());
    EXPECT_TRUE(v.empty());
}

TEST(VectorModifierTest, VectorIsReusableAfterClear) {
    xtd::containers::Vector<int> v{1, 2, 3};
    v.clear();
    v.pushBack(7);
    ASSERT_EQ(v.size(), 1u);
    EXPECT_EQ(v[0], 7);
}

// ---------------------------------------------------------------------------
// Resize
// ---------------------------------------------------------------------------
TEST(VectorResizeTest, ResizeLargerValueInitializesNewElements) {
    xtd::containers::Vector<int> v{1, 2};
    v.resize(5);

    ASSERT_EQ(v.size(), 5u);
    EXPECT_EQ(v[0], 1);
    EXPECT_EQ(v[1], 2);
    EXPECT_EQ(v[2], 0);
    EXPECT_EQ(v[3], 0);
    EXPECT_EQ(v[4], 0);
}

TEST(VectorResizeTest, ResizeLargerWithValueFillsNewElements) {
    xtd::containers::Vector<int> v{1, 2};
    v.resize(4, 9);

    ASSERT_EQ(v.size(), 4u);
    EXPECT_EQ(v[2], 9);
    EXPECT_EQ(v[3], 9);
}

TEST(VectorResizeTest, ResizeSmallerTruncates) {
    xtd::containers::Vector<int> v{1, 2, 3, 4, 5};
    v.resize(2);

    ASSERT_EQ(v.size(), 2u);
    EXPECT_EQ(v.back(), 2);
}

TEST(VectorResizeTest, ResizeToZeroEmptiesVector) {
    xtd::containers::Vector<int> v{1, 2, 3};
    v.resize(0);
    EXPECT_TRUE(v.empty());
}

TEST(VectorResizeTest, ResizeToSameSizeIsNoOp) {
    xtd::containers::Vector<int> v{1, 2, 3};
    v.resize(3);
    EXPECT_EQ(v, (xtd::containers::Vector<int>{1, 2, 3}));
}

// // ---------------------------------------------------------------------------
// // Insert / erase
// // ---------------------------------------------------------------------------
// TEST(VectorInsertEraseTest, InsertAtBeginningShiftsElements) {
//     xtd::containers::Vector<int> v{2, 3};
//     auto it = v.insert(v.begin(), 1);

//     EXPECT_EQ(v, (xtd::containers::Vector<int>{1, 2, 3}));
//     EXPECT_EQ(*it, 1);
// }

// TEST(VectorInsertEraseTest, InsertInMiddle) {
//     xtd::containers::Vector<int> v{1, 3};
//     auto it = v.insert(v.begin() + 1, 2);

//     EXPECT_EQ(v, (xtd::containers::Vector<int>{1, 2, 3}));
//     EXPECT_EQ(*it, 2);
// }

// TEST(VectorInsertEraseTest, InsertAtEndBehavesLikePushBack) {
//     xtd::containers::Vector<int> v{1, 2};
//     v.insert(v.end(), 3);
//     EXPECT_EQ(v, (xtd::containers::Vector<int>{1, 2, 3}));
// }

// TEST(VectorInsertEraseTest, InsertIntoEmptyVector) {
//     xtd::containers::Vector<int> v;
//     v.insert(v.begin(), 42);
//     ASSERT_EQ(v.size(), 1u);
//     EXPECT_EQ(v[0], 42);
// }

// TEST(VectorInsertEraseTest, InsertTriggeringReallocationReturnsValidIterator) {
//     xtd::containers::Vector<int> v{1, 2, 3};
//     v.shrinkToFit();
//     auto it = v.insert(v.begin() + 1, 99);

//     EXPECT_EQ(*it, 99);
//     EXPECT_EQ(v, (xtd::containers::Vector<int>{1, 99, 2, 3}));
// }

// TEST(VectorInsertEraseTest, EraseFirstElement) {
//     xtd::containers::Vector<int> v{1, 2, 3};
//     auto it = v.erase(v.begin());

//     EXPECT_EQ(v, (xtd::containers::Vector<int>{2, 3}));
//     EXPECT_EQ(*it, 2);
// }

// TEST(VectorInsertEraseTest, EraseMiddleElement) {
//     xtd::containers::Vector<int> v{1, 2, 3};
//     auto it = v.erase(v.begin() + 1);

//     EXPECT_EQ(v, (xtd::containers::Vector<int>{1, 3}));
//     EXPECT_EQ(*it, 3);
// }

// TEST(VectorInsertEraseTest, EraseLastElementReturnsEnd) {
//     xtd::containers::Vector<int> v{1, 2, 3};
//     auto it = v.erase(v.end() - 1);

//     EXPECT_EQ(v, (xtd::containers::Vector<int>{1, 2}));
//     EXPECT_EQ(it, v.end());
// }

// TEST(VectorInsertEraseTest, EraseOnlyElementLeavesEmptyVector) {
//     xtd::containers::Vector<int> v{1};
//     v.erase(v.begin());
//     EXPECT_TRUE(v.empty());
// }

// ---------------------------------------------------------------------------
// Swap
// ---------------------------------------------------------------------------
TEST(VectorSwapTest, SwapExchangesContents) {
    xtd::containers::Vector<int> a{1, 2, 3};
    xtd::containers::Vector<int> b{9};

    a.swap(b);

    EXPECT_EQ(a, (xtd::containers::Vector<int>{9}));
    EXPECT_EQ(b, (xtd::containers::Vector<int>{1, 2, 3}));
}

TEST(VectorSwapTest, SwapDoesNotReallocate) {
    xtd::containers::Vector<int> a{1, 2, 3};
    xtd::containers::Vector<int> b{9};
    const int* aData = a.data();
    const int* bData = b.data();

    a.swap(b);

    EXPECT_EQ(a.data(), bData);
    EXPECT_EQ(b.data(), aData);
}

TEST(VectorSwapTest, SwapWithEmpty) {
    xtd::containers::Vector<int> a{1, 2};
    xtd::containers::Vector<int> b;

    a.swap(b);

    EXPECT_TRUE(a.empty());
    EXPECT_EQ(b.size(), 2u);
}

// ---------------------------------------------------------------------------
// Iterators
// ---------------------------------------------------------------------------
TEST(VectorIteratorTest, BeginEqualsEndWhenEmpty) {
    xtd::containers::Vector<int> v;
    EXPECT_EQ(v.begin(), v.end());
}

TEST(VectorIteratorTest, DistanceMatchesSize) {
    xtd::containers::Vector<int> v{1, 2, 3, 4};
    EXPECT_EQ(static_cast<size_t>(v.end() - v.begin()), v.size());
}

TEST(VectorIteratorTest, RangeBasedForVisitsAllElementsInOrder) {
    xtd::containers::Vector<int> v{1, 2, 3};
    int expected = 1;
    for (int x : v) {
        EXPECT_EQ(x, expected++);
    }
    EXPECT_EQ(expected, 4);
}

TEST(VectorIteratorTest, MutationThroughIterator) {
    xtd::containers::Vector<int> v{1, 2, 3};
    for (auto& x : v) x *= 2;
    EXPECT_EQ(v, (xtd::containers::Vector<int>{2, 4, 6}));
}

TEST(VectorIteratorTest, ConstIterationWorks) {
    const xtd::containers::Vector<int> v{1, 2, 3};
    int sum = 0;
    for (auto it = v.begin(); it != v.end(); ++it) sum += *it;
    EXPECT_EQ(sum, 6);
}

TEST(VectorIteratorTest, WorksWithStdAlgorithms) {
    xtd::containers::Vector<int> v{5, 3, 1, 4, 2};

    std::sort(v.begin(), v.end());
    EXPECT_EQ(v, (xtd::containers::Vector<int>{1, 2, 3, 4, 5}));

    EXPECT_EQ(std::accumulate(v.begin(), v.end(), 0), 15);
    EXPECT_NE(std::find(v.begin(), v.end(), 4), v.end());
    EXPECT_EQ(std::find(v.begin(), v.end(), 42), v.end());
}

// ---------------------------------------------------------------------------
// Comparison
// ---------------------------------------------------------------------------
TEST(VectorComparisonTest, EqualVectorsCompareEqual) {
    EXPECT_TRUE((xtd::containers::Vector<int>{1, 2, 3}) == (xtd::containers::Vector<int>{1, 2, 3}));
    EXPECT_FALSE((xtd::containers::Vector<int>{1, 2, 3}) != (xtd::containers::Vector<int>{1, 2, 3}));
}

TEST(VectorComparisonTest, DifferentSizesAreNotEqual) {
    EXPECT_NE((xtd::containers::Vector<int>{1, 2}), (xtd::containers::Vector<int>{1, 2, 3}));
}

TEST(VectorComparisonTest, DifferentElementsAreNotEqual) {
    EXPECT_NE((xtd::containers::Vector<int>{1, 2, 3}), (xtd::containers::Vector<int>{1, 2, 4}));
}

TEST(VectorComparisonTest, TwoEmptyVectorsAreEqual) {
    EXPECT_EQ(xtd::containers::Vector<int>{}, xtd::containers::Vector<int>{});
}

TEST(VectorComparisonTest, EqualityIgnoresCapacity) {
    xtd::containers::Vector<int> a{1, 2, 3};
    xtd::containers::Vector<int> b{1, 2, 3};
    b.reserve(1000);
    EXPECT_EQ(a, b);
}

// ---------------------------------------------------------------------------
// Non-trivial element types
// ---------------------------------------------------------------------------
TEST(VectorNonTrivialTypeTest, StoresStringsAcrossReallocation) {
    xtd::containers::Vector<std::string> v;
    for (int i = 0; i < 200; ++i) {
        v.pushBack("string_number_" + std::to_string(i) + "_with_padding_to_defeat_SSO");
    }
    ASSERT_EQ(v.size(), 200u);
    EXPECT_EQ(v[0], "string_number_0_with_padding_to_defeat_SSO");
    EXPECT_EQ(v[199], "string_number_199_with_padding_to_defeat_SSO");
}

TEST(VectorNonTrivialTypeTest, NestedVectors) {
    xtd::containers::Vector<xtd::containers::Vector<int>> v;
    v.pushBack(xtd::containers::Vector<int>{1, 2});
    v.pushBack(xtd::containers::Vector<int>{3});

    ASSERT_EQ(v.size(), 2u);
    EXPECT_EQ(v[0], (xtd::containers::Vector<int>{1, 2}));
    EXPECT_EQ(v[1], (xtd::containers::Vector<int>{3}));
}

TEST(VectorNonTrivialTypeTest, MoveOnlyTypeSupported) {
    xtd::containers::Vector<std::unique_ptr<int>> v;
    v.pushBack(std::make_unique<int>(1));
    v.pushBack(std::make_unique<int>(2));
    for (int i = 0; i < 100; ++i) v.pushBack(std::make_unique<int>(i));  // force growth

    ASSERT_GE(v.size(), 2u);
    EXPECT_EQ(*v[0], 1);
    EXPECT_EQ(*v[1], 2);
}

// ---------------------------------------------------------------------------
// Lifetime / resource management (uses the Tracked helper)
// ---------------------------------------------------------------------------
TEST_F(VectorLifetimeTest, DestructorDestroysAllElements) {
    {
        xtd::containers::Vector<Tracked> v;
        for (int i = 0; i < 10; ++i) v.pushBack(i);
        EXPECT_EQ(Tracked::alive, 10);
    }
    EXPECT_EQ(Tracked::alive, 0);
}

TEST_F(VectorLifetimeTest, ClearDestroysAllElements) {
    xtd::containers::Vector<Tracked> v;
    for (int i = 0; i < 5; ++i) v.pushBack(i);

    v.clear();

    EXPECT_EQ(Tracked::alive, 0);
}

TEST_F(VectorLifetimeTest, PopBackDestroysOneElement) {
    xtd::containers::Vector<Tracked> v;
    for (int i = 0; i < 5; ++i) v.pushBack(i);

    v.popBack();

    EXPECT_EQ(Tracked::alive, 4);
}

TEST_F(VectorLifetimeTest, EraseDestroysErasedElement) {
    xtd::containers::Vector<Tracked> v;
    for (int i = 0; i < 5; ++i) v.pushBack(i);

    v.erase(v.begin() + 2);

    EXPECT_EQ(Tracked::alive, 4);
    EXPECT_EQ(v[2].value, 3);
}

TEST_F(VectorLifetimeTest, ResizeSmallerDestroysTruncatedElements) {
    xtd::containers::Vector<Tracked> v;
    for (int i = 0; i < 8; ++i) v.pushBack(i);

    v.resize(3);

    EXPECT_EQ(Tracked::alive, 3);
}

TEST_F(VectorLifetimeTest, ReserveDoesNotConstructElements) {
    xtd::containers::Vector<Tracked> v;
    v.reserve(100);
    EXPECT_EQ(Tracked::alive, 0);
}

TEST_F(VectorLifetimeTest, EmplaceBackConstructsWithoutCopyOrMove) {
    xtd::containers::Vector<Tracked> v;
    v.reserve(1);
    Tracked::reset();

    v.pushBack(7);

    EXPECT_EQ(Tracked::copies, 0);
    EXPECT_EQ(Tracked::moves, 0);
    EXPECT_EQ(v[0].value, 7);
}

TEST_F(VectorLifetimeTest, ReallocationMovesInsteadOfCopyingWhenMoveIsNoexcept) {
    xtd::containers::Vector<Tracked> v;
    for (int i = 0; i < 4; ++i) v.pushBack(i);
    v.shrinkToFit();
    Tracked::copies = 0;

    v.pushBack(4);  // forces reallocation

    EXPECT_EQ(Tracked::copies, 0) << "Reallocation should use noexcept move constructor";
    EXPECT_EQ(v.size(), 5u);
}

TEST_F(VectorLifetimeTest, MoveConstructionDoesNotCopyOrMoveElements) {
    xtd::containers::Vector<Tracked> a;
    for (int i = 0; i < 5; ++i) a.pushBack(i);
    Tracked::copies = Tracked::moves = 0;

    xtd::containers::Vector<Tracked> b(std::move(a));

    EXPECT_EQ(Tracked::copies, 0);
    EXPECT_EQ(Tracked::moves, 0);
    EXPECT_EQ(Tracked::alive, 5);
}

TEST_F(VectorLifetimeTest, CopyAssignmentDestroysOldContents) {
    xtd::containers::Vector<Tracked> a;
    for (int i = 0; i < 3; ++i) a.pushBack(i);
    xtd::containers::Vector<Tracked> b;
    for (int i = 0; i < 7; ++i) b.pushBack(i);

    b = a;

    EXPECT_EQ(Tracked::alive, 6);  // 3 in a + 3 in b
}

TEST_F(VectorLifetimeTest, MoveAssignmentDestroysOldContents) {
    xtd::containers::Vector<Tracked> a;
    for (int i = 0; i < 3; ++i) a.pushBack(i);
    xtd::containers::Vector<Tracked> b;
    for (int i = 0; i < 7; ++i) b.pushBack(i);

    b = std::move(a);

    EXPECT_EQ(Tracked::alive, 3);
}

// ---------------------------------------------------------------------------
// Exception safety
// ---------------------------------------------------------------------------
// struct ThrowOnCopy {
//     static inline int copiesUntilThrow = -1;
//     static inline int alive = 0;

//     int value = 0;

//     ThrowOnCopy() { ++alive; }
//     explicit ThrowOnCopy(int v) : value(v) { ++alive; }
//     ThrowOnCopy(const ThrowOnCopy& o) : value(o.value) {
//         if (copiesUntilThrow == 0) throw std::runtime_error("copy failed");
//         if (copiesUntilThrow > 0) --copiesUntilThrow;
//         ++alive;
//     }
//     ~ThrowOnCopy() { --alive; }
// };

// xtd containers are not guaranteed to be exception safe
// TEST(VectorExceptionSafetyTest, ThrowingCopyDuringCopyConstructionDoesNotLeak) {
//     ThrowOnCopy::alive = 0;
//     ThrowOnCopy::copiesUntilThrow = -1;
//     {
//         xtd::containers::Vector<ThrowOnCopy> src;
//         for (int i = 0; i < 5; ++i) src.pushBack(i);

//         ThrowOnCopy::copiesUntilThrow = 3;  // fail on the 4th copy
//         EXPECT_THROW(xtd::containers::Vector<ThrowOnCopy> copy(src), std::runtime_error);
//         ThrowOnCopy::copiesUntilThrow = -1;

//         // Only the 5 originals should remain; partial copies must be cleaned up.
//         EXPECT_EQ(ThrowOnCopy::alive, 5);
//     }
//     EXPECT_EQ(ThrowOnCopy::alive, 0);
// }

// // ---------------------------------------------------------------------------
// // Large / stress
// // ---------------------------------------------------------------------------
// TEST(VectorStressTest, MixedPushPopInsertEraseMatchesReference) {
//     xtd::containers::Vector<int> v;
//     std::vector<int> ref;  // NOLINT: std::vector used purely as a test oracle

//     for (int i = 0; i < 2000; ++i) {
//         switch (i % 4) {
//             case 0:
//             case 1:
//                 v.pushBack(i);
//                 ref.push_back(i);
//                 break;
//             case 2:
//                 if (!ref.empty()) {
//                     v.popBack();
//                     ref.pop_back();
//                 }
//                 break;
//             case 3: {
//                 const auto pos = ref.empty() ? 0 : static_cast<std::size_t>(i) % ref.size();
//                 v.insert(v.begin() + pos, i);
//                 ref.insert(ref.begin() + pos, i);
//                 break;
//             }
//         }
//         ASSERT_EQ(v.size(), ref.size());
//     }

//     ASSERT_TRUE(std::equal(v.begin(), v.end(), ref.begin(), ref.end()));
// }

}  // namespace