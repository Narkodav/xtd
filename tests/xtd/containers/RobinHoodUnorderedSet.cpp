#include <gtest/gtest.h>

#include "xtd/containers/Traits.h"
#include "xtd/containers/UnorderedSet.h"

#include "../Helpers.h"
#include "xtd/hash/Hash.h"

#include <algorithm>
#include <numeric>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

namespace {
using namespace xtd::containers;

class RobinHoodUnorderedSetTest : public ::testing::Test {};

// ---------------------------------------------------------------------
// Helper types
// ---------------------------------------------------------------------

struct CustomHash {
    template<typename T>
    uint64_t operator()(const T& v) const { return xtd::hash::Hash<decltype(v.data)>{}(v.data); }
};

// Every element collides: worst case for probing, must still be correct.
struct ConstantHash {
    template<typename T>
    uint64_t operator()(const T&) const { return 42; }
};

// Low bits are always zero, only the high bits differ.
struct HighBitsOnlyHash {
    uint64_t operator()(int v) const { return static_cast<uint64_t>(v) << 40; }
};

// Only low bits differ, high bits (control-byte tag in a swiss table) are constant.
struct LowBitsOnlyHash {
    uint64_t operator()(int v) const { return static_cast<uint64_t>(v) & 0xFFFFu; }
};

struct StdStringHash {
    uint64_t operator()(const std::string& s) const { return std::hash<std::string>{}(s); }
};

template<typename T, typename Hasher = CustomHash>
struct TestPolicy {
    using HasherType = Hasher;
    using ComparatorType = xtd::containers::DefaultEqualComparator<T>;
    using AllocatorType = xtd::allocators::AllocatorDefault;
    using GrowthType = xtd::containers::GrowthPowerOfTwo;
};

struct TestStructTrivial {
    int data;
    bool operator==(const TestStructTrivial& b) const { return data == b.data; }
};

// Copy-only: copy ctor/assign exist, move is not declared (falls back to copy)
struct TestStructCopyable {
    int data;
    explicit TestStructCopyable(int d) : data(d) {}
    TestStructCopyable(const TestStructCopyable&) = default;
    TestStructCopyable& operator=(const TestStructCopyable&) = default;
    bool operator==(const TestStructCopyable& b) const { return data == b.data; }
};

// Move-only
struct TestStructMovable {
    int data;
    explicit TestStructMovable(int d) : data(d) {}
    TestStructMovable(const TestStructMovable&) = delete;
    TestStructMovable& operator=(const TestStructMovable&) = delete;
    TestStructMovable(TestStructMovable&&) = default;
    TestStructMovable& operator=(TestStructMovable&&) = default;
    bool operator==(const TestStructMovable& b) const { return data == b.data; }
};

// Tracks the number of live instances to catch leaks / double destruction
struct Tracked {
    inline static int live = 0;
    int data;

    explicit Tracked(int d) : data(d) { ++live; }
    Tracked(const Tracked& o) : data(o.data) { ++live; }
    Tracked(Tracked&& o) noexcept : data(o.data) { ++live; }
    Tracked& operator=(const Tracked&) = default;
    Tracked& operator=(Tracked&&) noexcept = default;
    ~Tracked() { --live; }
    bool operator==(const Tracked& b) const { return data == b.data; }
};

template<typename Set>
std::vector<int> collectSorted(const Set& set) {
    std::vector<int> out;
    for (const auto& v : set) {
        out.push_back(v);
    }
    std::sort(out.begin(), out.end());
    return out;
}

// ---------------------------------------------------------------------
// Construction / empty state
// ---------------------------------------------------------------------

TEST_F(RobinHoodUnorderedSetTest, Construction_Default) {
    RobinHoodUnorderedSet<int> set;
}

TEST_F(RobinHoodUnorderedSetTest, Construction_TrivialStructWithCustomPolicy) {
    RobinHoodUnorderedSet<TestStructTrivial, TestPolicy<TestStructTrivial>> set;
}

TEST_F(RobinHoodUnorderedSetTest, Empty_NewSetIsEmpty) {
    RobinHoodUnorderedSet<int> set;
    EXPECT_TRUE(set.empty());
    EXPECT_EQ(set.size(), 0u);
    EXPECT_EQ(set.begin(), set.end());
}

TEST_F(RobinHoodUnorderedSetTest, Empty_FindOnEmptyReturnsEnd) {
    RobinHoodUnorderedSet<int> set;
    EXPECT_EQ(set.find(0), set.end());
    EXPECT_EQ(set.find(123), set.end());
}

// ---------------------------------------------------------------------
// Insert / find
// ---------------------------------------------------------------------

TEST_F(RobinHoodUnorderedSetTest, Insert_SingleElement) {
    RobinHoodUnorderedSet<int> set;
    set.insert(7);

    EXPECT_FALSE(set.empty());
    EXPECT_EQ(set.size(), 1u);
    auto it = set.find(7);
    ASSERT_NE(it, set.end());
    EXPECT_EQ(*it, 7);
}

TEST_F(RobinHoodUnorderedSetTest, Insert_TrivialStruct) {
    RobinHoodUnorderedSet<TestStructTrivial, TestPolicy<TestStructTrivial>> set;

    set.insert(TestStructTrivial{2});
    auto it = set.find(TestStructTrivial{2});
    ASSERT_NE(it, set.end());
    EXPECT_EQ(*it, TestStructTrivial{2});
}

TEST_F(RobinHoodUnorderedSetTest, Insert_DuplicateDoesNotGrowSet) {
    RobinHoodUnorderedSet<int> set;
    set.insert(5);
    set.insert(5);
    set.insert(5);

    EXPECT_EQ(set.size(), 1u);
    EXPECT_EQ(collectSorted(set), std::vector<int>{5});
}

TEST_F(RobinHoodUnorderedSetTest, Insert_MultipleDistinctElements) {
    RobinHoodUnorderedSet<int> set;
    for (int i = 0; i < 10; ++i) {
        set.insert(i);
    }

    EXPECT_EQ(set.size(), 10u);
    for (int i = 0; i < 10; ++i) {
        auto it = set.find(i);
        ASSERT_NE(it, set.end()) << "missing " << i;
        EXPECT_EQ(*it, i);
    }
}

TEST_F(RobinHoodUnorderedSetTest, Find_MissingElementReturnsEnd) {
    RobinHoodUnorderedSet<int> set;
    set.insert(1);
    set.insert(2);
    set.insert(3);

    EXPECT_EQ(set.find(4), set.end());
    EXPECT_EQ(set.find(-1), set.end());
    EXPECT_EQ(set.find(0), set.end());
}

TEST_F(RobinHoodUnorderedSetTest, Insert_NegativeAndExtremeValues) {
    RobinHoodUnorderedSet<int> set;
    const std::vector<int> values = {0, -1, 1, INT32_MIN, INT32_MAX, -123456, 123456};
    for (int v : values) {
        set.insert(v);
    }

    EXPECT_EQ(set.size(), values.size());
    for (int v : values) {
        EXPECT_NE(set.find(v), set.end()) << "missing " << v;
    }
}

TEST_F(RobinHoodUnorderedSetTest, Insert_Strings) {
    RobinHoodUnorderedSet<std::string, TestPolicy<std::string, StdStringHash>> set;

    set.insert(std::string("hello"));
    set.insert(std::string("world"));
    set.insert(std::string(""));
    set.insert(std::string("a string long enough to avoid any small string optimisation"));

    EXPECT_EQ(set.size(), 4u);
    EXPECT_NE(set.find("hello"), set.end());
    EXPECT_NE(set.find("world"), set.end());
    EXPECT_NE(set.find(""), set.end());
    EXPECT_NE(set.find("a string long enough to avoid any small string optimisation"), set.end());
    EXPECT_EQ(set.find("hell"), set.end());
}

// ---------------------------------------------------------------------
// Growth / rehash
// ---------------------------------------------------------------------

TEST_F(RobinHoodUnorderedSetTest, Growth_ManyInsertsSurviveRehash) {
    constexpr int N = 10000;
    RobinHoodUnorderedSet<int> set;

    for (int i = 0; i < N; ++i) {
        set.insert(i);
        ASSERT_EQ(set.size(), static_cast<size_t>(i + 1));
    }

    for (int i = 0; i < N; ++i) {
        auto it = set.find(i);
        ASSERT_NE(it, set.end()) << "missing " << i;
        EXPECT_EQ(*it, i);
    }
    EXPECT_EQ(set.find(N), set.end());
    EXPECT_EQ(set.find(-1), set.end());
}

TEST_F(RobinHoodUnorderedSetTest, Growth_ElementsStillFoundAtEveryStep) {
    // Check lookups after every insertion so that each rehash boundary is verified
    RobinHoodUnorderedSet<int> set;
    for (int i = 0; i < 300; ++i) {
        set.insert(i);
        for (int j = 0; j <= i; ++j) {
            ASSERT_NE(set.find(j), set.end()) << "lost " << j << " after inserting " << i;
        }
    }
}

// ---------------------------------------------------------------------
// Erase
// ---------------------------------------------------------------------

TEST_F(RobinHoodUnorderedSetTest, Erase_SingleElementByIterator) {
    RobinHoodUnorderedSet<TestStructTrivial, TestPolicy<TestStructTrivial>> set;

    set.insert(TestStructTrivial{2});
    auto it = set.find(TestStructTrivial{2});
    ASSERT_NE(it, set.end());
    EXPECT_EQ(*it, TestStructTrivial{2});

    set.erase(it);
    EXPECT_EQ(set.find(TestStructTrivial{2}), set.end());
    EXPECT_EQ(set.size(), 0u);
    EXPECT_TRUE(set.empty());
}

TEST_F(RobinHoodUnorderedSetTest, Erase_OnlyRemovesTarget) {
    RobinHoodUnorderedSet<int> set;
    for (int i = 0; i < 5; ++i) {
        set.insert(i);
    }

    set.erase(set.find(2));

    EXPECT_EQ(set.size(), 4u);
    EXPECT_EQ(set.find(2), set.end());
    EXPECT_EQ(collectSorted(set), (std::vector<int>{0, 1, 3, 4}));
}

TEST_F(RobinHoodUnorderedSetTest, Erase_ReinsertAfterErase) {
    RobinHoodUnorderedSet<int> set;
    set.insert(10);
    set.erase(set.find(10));
    EXPECT_EQ(set.find(10), set.end());

    set.insert(10);
    EXPECT_EQ(set.size(), 1u);
    ASSERT_NE(set.find(10), set.end());
    EXPECT_EQ(*set.find(10), 10);
}

TEST_F(RobinHoodUnorderedSetTest, Erase_EvenElementsFromLargeSet) {
    constexpr int N = 5000;
    RobinHoodUnorderedSet<int> set;
    for (int i = 0; i < N; ++i) {
        set.insert(i);
    }

    for (int i = 0; i < N; i += 2) {
        auto it = set.find(i);
        ASSERT_NE(it, set.end());
        set.erase(it);
    }

    EXPECT_EQ(set.size(), static_cast<size_t>(N / 2));
    for (int i = 0; i < N; ++i) {
        if (i % 2 == 0) {
            EXPECT_EQ(set.find(i), set.end()) << "even " << i << " should be gone";
        } else {
            EXPECT_NE(set.find(i), set.end()) << "odd " << i << " should remain";
        }
    }
}

TEST_F(RobinHoodUnorderedSetTest, Erase_AllElementsThenReuse) {
    RobinHoodUnorderedSet<int> set;
    for (int i = 0; i < 1000; ++i) {
        set.insert(i);
    }
    for (int i = 0; i < 1000; ++i) {
        set.erase(set.find(i));
    }

    EXPECT_TRUE(set.empty());
    EXPECT_EQ(set.begin(), set.end());

    for (int i = 0; i < 1000; ++i) {
        set.insert(i + 5000);
    }
    EXPECT_EQ(set.size(), 1000u);
    for (int i = 0; i < 1000; ++i) {
        EXPECT_NE(set.find(i + 5000), set.end());
        EXPECT_EQ(set.find(i), set.end());
    }
}

TEST_F(RobinHoodUnorderedSetTest, Erase_RepeatedInsertEraseChurn) {
    // Stresses tombstone handling: the live set stays tiny but many slots get
    // marked deleted over time. Lookups must stay correct and the set must not blow up.
    RobinHoodUnorderedSet<int> set;
    set.insert(-1); // permanent resident

    for (int i = 0; i < 20000; ++i) {
        set.insert(i);
        ASSERT_NE(set.find(i), set.end());
        set.erase(set.find(i));
        ASSERT_EQ(set.find(i), set.end());
        ASSERT_EQ(set.size(), 1u);
    }

    EXPECT_NE(set.find(-1), set.end());
}

TEST_F(RobinHoodUnorderedSetTest, Erase_RollingWindow) {
    // Keep a sliding window of 64 live elements while moving through 10k values
    constexpr int Window = 64;
    constexpr int Total = 10000;
    RobinHoodUnorderedSet<int> set;

    for (int i = 0; i < Total; ++i) {
        set.insert(i);
        if (i >= Window) {
            set.erase(set.find(i - Window));
        }
    }

    EXPECT_EQ(set.size(), static_cast<size_t>(Window));
    for (int i = Total - Window; i < Total; ++i) {
        EXPECT_NE(set.find(i), set.end());
    }
    EXPECT_EQ(set.find(Total - Window - 1), set.end());
}

// ---------------------------------------------------------------------
// Iteration
// ---------------------------------------------------------------------

TEST_F(RobinHoodUnorderedSetTest, Iteration_VisitsEachElementExactlyOnce) {
    constexpr int N = 1000;
    RobinHoodUnorderedSet<int> set;
    for (int i = 0; i < N; ++i) {
        set.insert(i);
    }

    std::vector<int> expected(N);
    std::iota(expected.begin(), expected.end(), 0);

    EXPECT_EQ(collectSorted(set), expected);
}

TEST_F(RobinHoodUnorderedSetTest, Iteration_ExplicitIteratorLoopMatchesSize) {
    RobinHoodUnorderedSet<int> set;
    for (int i = 0; i < 257; ++i) {
        set.insert(i * 3);
    }

    size_t count = 0;
    for (auto it = set.begin(); it != set.end(); ++it) {
        ++count;
    }
    EXPECT_EQ(count, set.size());
}

TEST_F(RobinHoodUnorderedSetTest, Iteration_SkipsErasedElements) {
    RobinHoodUnorderedSet<int> set;
    for (int i = 0; i < 100; ++i) {
        set.insert(i);
    }
    for (int i = 0; i < 100; i += 3) {
        set.erase(set.find(i));
    }

    std::vector<int> expected;
    for (int i = 0; i < 100; ++i) {
        if (i % 3 != 0) {
            expected.push_back(i);
        }
    }
    EXPECT_EQ(collectSorted(set), expected);
}

TEST_F(RobinHoodUnorderedSetTest, Iteration_FoundIteratorDereferencesToKey) {
    RobinHoodUnorderedSet<int> set;
    for (int i = 0; i < 500; ++i) {
        set.insert(i);
    }
    for (int i = 0; i < 500; ++i) {
        EXPECT_EQ(*set.find(i), i);
    }
}

// ---------------------------------------------------------------------
// Clear
// ---------------------------------------------------------------------

TEST_F(RobinHoodUnorderedSetTest, Clear_RemovesEverything) {
    RobinHoodUnorderedSet<int> set;
    for (int i = 0; i < 100; ++i) {
        set.insert(i);
    }

    set.clear();

    EXPECT_TRUE(set.empty());
    EXPECT_EQ(set.size(), 0u);
    EXPECT_EQ(set.begin(), set.end());
    for (int i = 0; i < 100; ++i) {
        EXPECT_EQ(set.find(i), set.end());
    }
}

TEST_F(RobinHoodUnorderedSetTest, Clear_SetIsReusableAfterClear) {
    RobinHoodUnorderedSet<int> set;
    for (int i = 0; i < 100; ++i) {
        set.insert(i);
    }
    set.clear();

    for (int i = 50; i < 150; ++i) {
        set.insert(i);
    }

    EXPECT_EQ(set.size(), 100u);
    EXPECT_EQ(set.find(10), set.end());
    EXPECT_NE(set.find(100), set.end());
}

TEST_F(RobinHoodUnorderedSetTest, Clear_OnEmptySetIsNoOp) {
    RobinHoodUnorderedSet<int> set;
    set.clear();
    EXPECT_TRUE(set.empty());
}

// ---------------------------------------------------------------------
// Hash quality edge cases
// ---------------------------------------------------------------------

TEST_F(RobinHoodUnorderedSetTest, Hash_AllElementsCollide) {
    RobinHoodUnorderedSet<TestStructTrivial, TestPolicy<TestStructTrivial, ConstantHash>> set;

    constexpr int N = 300;
    for (int i = 0; i < N; ++i) {
        set.insert(TestStructTrivial{i});
    }
    EXPECT_EQ(set.size(), static_cast<size_t>(N));

    for (int i = 0; i < N; ++i) {
        auto it = set.find(TestStructTrivial{i});
        ASSERT_NE(it, set.end()) << "missing " << i;
        EXPECT_EQ(it->data, i);
    }
    EXPECT_EQ(set.find(TestStructTrivial{N}), set.end());
}

TEST_F(RobinHoodUnorderedSetTest, Hash_AllElementsCollideWithErase) {
    RobinHoodUnorderedSet<TestStructTrivial, TestPolicy<TestStructTrivial, ConstantHash>> set;

    constexpr int N = 200;
    for (int i = 0; i < N; ++i) {
        set.insert(TestStructTrivial{i});
    }
    // Erase from the middle of the probe chain; later elements must stay reachable
    for (int i = 0; i < N; i += 2) {
        set.erase(set.find(TestStructTrivial{i}));
    }

    for (int i = 0; i < N; ++i) {
        const bool present = set.find(TestStructTrivial{i}) != set.end();
        EXPECT_EQ(present, i % 2 == 1) << "i=" << i;
    }
}

TEST_F(RobinHoodUnorderedSetTest, Hash_OnlyHighBitsDiffer) {
    RobinHoodUnorderedSet<int, TestPolicy<int, HighBitsOnlyHash>> set;
    for (int i = 0; i < 500; ++i) {
        set.insert(i);
    }
    EXPECT_EQ(set.size(), 500u);
    for (int i = 0; i < 500; ++i) {
        EXPECT_NE(set.find(i), set.end()) << "missing " << i;
    }
}

TEST_F(RobinHoodUnorderedSetTest, Hash_OnlyLowBitsDiffer) {
    RobinHoodUnorderedSet<int, TestPolicy<int, LowBitsOnlyHash>> set;
    for (int i = 0; i < 500; ++i) {
        set.insert(i);
    }
    EXPECT_EQ(set.size(), 500u);
    for (int i = 0; i < 500; ++i) {
        EXPECT_NE(set.find(i), set.end()) << "missing " << i;
    }
}

// ---------------------------------------------------------------------
// Value category / type requirements
// ---------------------------------------------------------------------

TEST_F(RobinHoodUnorderedSetTest, Types_CopyOnlyElement) {
    RobinHoodUnorderedSet<TestStructCopyable, TestPolicy<TestStructCopyable>> set;

    // Many inserts so that rehash has to copy elements around
    for (int i = 0; i < 200; ++i) {
        TestStructCopyable v{i};
        set.insert(v);
    }

    EXPECT_EQ(set.size(), 200u);
    for (int i = 0; i < 200; ++i) {
        EXPECT_NE(set.find(TestStructCopyable{i}), set.end());
    }
}

TEST_F(RobinHoodUnorderedSetTest, Types_MoveOnlyElement) {
    RobinHoodUnorderedSet<TestStructMovable, TestPolicy<TestStructMovable>> set;

    // Many inserts so that rehash has to move elements around
    for (int i = 0; i < 200; ++i) {
        set.insert(TestStructMovable{i});
    }

    EXPECT_EQ(set.size(), 200u);
    for (int i = 0; i < 200; ++i) {
        auto it = set.find(TestStructMovable{i});
        ASSERT_NE(it, set.end());
        EXPECT_EQ(it->data, i);
    }
}

// ---------------------------------------------------------------------
// Lifetime management
// ---------------------------------------------------------------------

TEST_F(RobinHoodUnorderedSetTest, Lifetime_NoLeaksOrDoubleDestroyThroughGrowth) {
    Tracked::live = 0;
    {
        RobinHoodUnorderedSet<Tracked, TestPolicy<Tracked>> set;
        for (int i = 0; i < 500; ++i) {
            set.insert(Tracked{i});
        }
        // Exactly one live Tracked per stored element, nothing left from old buckets
        EXPECT_EQ(Tracked::live, 500);
    }
    EXPECT_EQ(Tracked::live, 0);
}

TEST_F(RobinHoodUnorderedSetTest, Lifetime_EraseDestroysElement) {
    Tracked::live = 0;
    {
        RobinHoodUnorderedSet<Tracked, TestPolicy<Tracked>> set;
        for (int i = 0; i < 100; ++i) {
            set.insert(Tracked{i});
        }
        for (int i = 0; i < 100; i += 2) {
            set.erase(set.find(Tracked{i}));
        }
        EXPECT_EQ(Tracked::live, 50);
    }
    EXPECT_EQ(Tracked::live, 0);
}

TEST_F(RobinHoodUnorderedSetTest, Lifetime_ClearDestroysElements) {
    Tracked::live = 0;
    {
        RobinHoodUnorderedSet<Tracked, TestPolicy<Tracked>> set;
        for (int i = 0; i < 100; ++i) {
            set.insert(Tracked{i});
        }
        set.clear();
        EXPECT_EQ(Tracked::live, 0);

        set.insert(Tracked{1});
        EXPECT_EQ(Tracked::live, 1);
    }
    EXPECT_EQ(Tracked::live, 0);
}

TEST_F(RobinHoodUnorderedSetTest, Lifetime_DuplicateInsertDoesNotLeak) {
    Tracked::live = 0;
    {
        RobinHoodUnorderedSet<Tracked, TestPolicy<Tracked>> set;
        for (int i = 0; i < 10; ++i) {
            set.insert(Tracked{7});
        }
        EXPECT_EQ(set.size(), 1u);
        EXPECT_EQ(Tracked::live, 1);
    }
    EXPECT_EQ(Tracked::live, 0);
}

// ---------------------------------------------------------------------
// Copy / move of the container itself
// (skipped automatically if the set doesn't support the operation)
// ---------------------------------------------------------------------

TEST_F(RobinHoodUnorderedSetTest, Container_CopyConstruction) {
    using Set = RobinHoodUnorderedSet<int>;
    if constexpr (std::is_copy_constructible_v<Set>) {
        Set a;
        for (int i = 0; i < 100; ++i) {
            a.insert(i);
        }

        Set b(a);
        EXPECT_EQ(b.size(), 100u);
        EXPECT_EQ(collectSorted(a), collectSorted(b));

        // Copies are independent
        b.erase(b.find(5));
        EXPECT_NE(a.find(5), a.end());
        EXPECT_EQ(b.find(5), b.end());
    } else {
        GTEST_SKIP() << "RobinHoodUnorderedSet is not copy constructible";
    }
}

TEST_F(RobinHoodUnorderedSetTest, Container_MoveConstruction) {
    using Set = RobinHoodUnorderedSet<int>;
    if constexpr (std::is_move_constructible_v<Set>) {
        Set a;
        for (int i = 0; i < 100; ++i) {
            a.insert(i);
        }

        Set b(std::move(a));
        EXPECT_EQ(b.size(), 100u);
        for (int i = 0; i < 100; ++i) {
            EXPECT_NE(b.find(i), b.end());
        }
    } else {
        GTEST_SKIP() << "RobinHoodUnorderedSet is not move constructible";
    }
}

// ---------------------------------------------------------------------
// insertUnchecked
// (caller guarantees the element is NOT already in the set; every test
//  below respects that precondition)
// ---------------------------------------------------------------------

TEST_F(RobinHoodUnorderedSetTest, InsertUnchecked_SingleElement) {
    RobinHoodUnorderedSet<int> set;
    set.insertUnchecked(7);

    EXPECT_FALSE(set.empty());
    EXPECT_EQ(set.size(), 1u);
    auto it = set.find(7);
    ASSERT_NE(it, set.end());
    EXPECT_EQ(*it, 7);
}

TEST_F(RobinHoodUnorderedSetTest, InsertUnchecked_TrivialStruct) {
    RobinHoodUnorderedSet<TestStructTrivial, TestPolicy<TestStructTrivial>> set;

    set.insertUnchecked(TestStructTrivial{2});
    auto it = set.find(TestStructTrivial{2});
    ASSERT_NE(it, set.end());
    EXPECT_EQ(*it, TestStructTrivial{2});
}

TEST_F(RobinHoodUnorderedSetTest, InsertUnchecked_MultipleDistinctElements) {
    RobinHoodUnorderedSet<int> set;
    for (int i = 0; i < 10; ++i) {
        set.insertUnchecked(i);
    }

    EXPECT_EQ(set.size(), 10u);
    for (int i = 0; i < 10; ++i) {
        auto it = set.find(i);
        ASSERT_NE(it, set.end()) << "missing " << i;
        EXPECT_EQ(*it, i);
    }
    EXPECT_EQ(set.find(10), set.end());
}

TEST_F(RobinHoodUnorderedSetTest, InsertUnchecked_NegativeAndExtremeValues) {
    RobinHoodUnorderedSet<int> set;
    const std::vector<int> values = {0, -1, 1, INT32_MIN, INT32_MAX, -123456, 123456};
    for (int v : values) {
        set.insertUnchecked(v);
    }

    EXPECT_EQ(set.size(), values.size());
    for (int v : values) {
        EXPECT_NE(set.find(v), set.end()) << "missing " << v;
    }
}

TEST_F(RobinHoodUnorderedSetTest, InsertUnchecked_Strings) {
    RobinHoodUnorderedSet<std::string, TestPolicy<std::string, StdStringHash>> set;

    set.insertUnchecked(std::string("hello"));
    set.insertUnchecked(std::string("world"));
    set.insertUnchecked(std::string(""));
    set.insertUnchecked(std::string("a string long enough to avoid any small string optimisation"));

    EXPECT_EQ(set.size(), 4u);
    EXPECT_NE(set.find("hello"), set.end());
    EXPECT_NE(set.find("world"), set.end());
    EXPECT_NE(set.find(""), set.end());
    EXPECT_NE(set.find("a string long enough to avoid any small string optimisation"), set.end());
    EXPECT_EQ(set.find("hell"), set.end());
}

TEST_F(RobinHoodUnorderedSetTest, InsertUnchecked_LvalueArgument) {
    RobinHoodUnorderedSet<int> set;
    const int value = 42;
    set.insertUnchecked(value);

    EXPECT_EQ(set.size(), 1u);
    ASSERT_NE(set.find(42), set.end());
    EXPECT_EQ(value, 42); // source untouched
}

// ---------------------------------------------------------------------
// insertUnchecked: growth / rehash
// ---------------------------------------------------------------------

TEST_F(RobinHoodUnorderedSetTest, InsertUnchecked_ManyInsertsSurviveRehash) {
    constexpr int N = 10000;
    RobinHoodUnorderedSet<int> set;

    for (int i = 0; i < N; ++i) {
        set.insertUnchecked(i);
        ASSERT_EQ(set.size(), static_cast<size_t>(i + 1));
    }

    for (int i = 0; i < N; ++i) {
        auto it = set.find(i);
        ASSERT_NE(it, set.end()) << "missing " << i;
        EXPECT_EQ(*it, i);
    }
    EXPECT_EQ(set.find(N), set.end());
    EXPECT_EQ(set.find(-1), set.end());
}

TEST_F(RobinHoodUnorderedSetTest, InsertUnchecked_ElementsStillFoundAtEveryStep) {
    RobinHoodUnorderedSet<int> set;
    for (int i = 0; i < 300; ++i) {
        set.insertUnchecked(i);
        for (int j = 0; j <= i; ++j) {
            ASSERT_NE(set.find(j), set.end()) << "lost " << j << " after inserting " << i;
        }
    }
}

// ---------------------------------------------------------------------
// insertUnchecked: interaction with insert / erase / clear
// ---------------------------------------------------------------------

TEST_F(RobinHoodUnorderedSetTest, InsertUnchecked_ThenInsertDuplicateIsIgnored) {
    RobinHoodUnorderedSet<int> set;
    for (int i = 0; i < 100; ++i) {
        set.insertUnchecked(i);
    }

    // Checked insert must see elements added through the unchecked path
    for (int i = 0; i < 100; ++i) {
        set.insert(i);
    }

    EXPECT_EQ(set.size(), 100u);
    std::vector<int> expected(100);
    std::iota(expected.begin(), expected.end(), 0);
    EXPECT_EQ(collectSorted(set), expected);
}

TEST_F(RobinHoodUnorderedSetTest, InsertUnchecked_MixedWithInsert) {
    RobinHoodUnorderedSet<int> set;
    for (int i = 0; i < 1000; ++i) {
        if (i % 2 == 0) {
            set.insert(i);
        } else {
            set.insertUnchecked(i);
        }
    }

    EXPECT_EQ(set.size(), 1000u);
    for (int i = 0; i < 1000; ++i) {
        EXPECT_NE(set.find(i), set.end()) << "missing " << i;
    }
}

TEST_F(RobinHoodUnorderedSetTest, InsertUnchecked_InsertThenEraseThenUncheckedReinsert) {
    // After erase the element is absent again, so insertUnchecked is legal for it
    RobinHoodUnorderedSet<int> set;
    set.insert(10);
    set.erase(set.find(10));
    EXPECT_EQ(set.find(10), set.end());

    set.insertUnchecked(10);
    EXPECT_EQ(set.size(), 1u);
    ASSERT_NE(set.find(10), set.end());
    EXPECT_EQ(*set.find(10), 10);
}

TEST_F(RobinHoodUnorderedSetTest, InsertUnchecked_EraseEvenElementsFromLargeSet) {
    constexpr int N = 5000;
    RobinHoodUnorderedSet<int> set;
    for (int i = 0; i < N; ++i) {
        set.insertUnchecked(i);
    }

    for (int i = 0; i < N; i += 2) {
        auto it = set.find(i);
        ASSERT_NE(it, set.end());
        set.erase(it);
    }

    EXPECT_EQ(set.size(), static_cast<size_t>(N / 2));
    for (int i = 0; i < N; ++i) {
        if (i % 2 == 0) {
            EXPECT_EQ(set.find(i), set.end()) << "even " << i << " should be gone";
        } else {
            EXPECT_NE(set.find(i), set.end()) << "odd " << i << " should remain";
        }
    }
}

TEST_F(RobinHoodUnorderedSetTest, InsertUnchecked_ChurnWithTombstones) {
    // Each value is unique, so the precondition holds, while tombstones pile up
    RobinHoodUnorderedSet<int> set;
    set.insertUnchecked(-1); // permanent resident

    for (int i = 0; i < 20000; ++i) {
        set.insertUnchecked(i);
        ASSERT_NE(set.find(i), set.end());
        set.erase(set.find(i));
        ASSERT_EQ(set.find(i), set.end());
        ASSERT_EQ(set.size(), 1u);
    }

    EXPECT_NE(set.find(-1), set.end());
}

TEST_F(RobinHoodUnorderedSetTest, InsertUnchecked_RollingWindow) {
    constexpr int Window = 64;
    constexpr int Total = 10000;
    RobinHoodUnorderedSet<int> set;

    for (int i = 0; i < Total; ++i) {
        set.insertUnchecked(i);
        if (i >= Window) {
            set.erase(set.find(i - Window));
        }
    }

    EXPECT_EQ(set.size(), static_cast<size_t>(Window));
    for (int i = Total - Window; i < Total; ++i) {
        EXPECT_NE(set.find(i), set.end());
    }
    EXPECT_EQ(set.find(Total - Window - 1), set.end());
}

TEST_F(RobinHoodUnorderedSetTest, InsertUnchecked_ClearAndReuse) {
    RobinHoodUnorderedSet<int> set;
    for (int i = 0; i < 100; ++i) {
        set.insertUnchecked(i);
    }
    set.clear();
    EXPECT_TRUE(set.empty());

    // Same values again: legal because clear() removed them
    for (int i = 0; i < 100; ++i) {
        set.insertUnchecked(i);
    }
    EXPECT_EQ(set.size(), 100u);
    for (int i = 0; i < 100; ++i) {
        EXPECT_NE(set.find(i), set.end());
    }
}

// ---------------------------------------------------------------------
// insertUnchecked: iteration
// ---------------------------------------------------------------------

TEST_F(RobinHoodUnorderedSetTest, InsertUnchecked_IterationVisitsEachElementExactlyOnce) {
    constexpr int N = 1000;
    RobinHoodUnorderedSet<int> set;
    for (int i = 0; i < N; ++i) {
        set.insertUnchecked(i);
    }

    std::vector<int> expected(N);
    std::iota(expected.begin(), expected.end(), 0);

    EXPECT_EQ(collectSorted(set), expected);
}

TEST_F(RobinHoodUnorderedSetTest, InsertUnchecked_IterationSkipsErasedElements) {
    RobinHoodUnorderedSet<int> set;
    for (int i = 0; i < 100; ++i) {
        set.insertUnchecked(i);
    }
    for (int i = 0; i < 100; i += 3) {
        set.erase(set.find(i));
    }

    std::vector<int> expected;
    for (int i = 0; i < 100; ++i) {
        if (i % 3 != 0) {
            expected.push_back(i);
        }
    }
    EXPECT_EQ(collectSorted(set), expected);
}

// ---------------------------------------------------------------------
// insertUnchecked: hash quality edge cases
// ---------------------------------------------------------------------

TEST_F(RobinHoodUnorderedSetTest, InsertUnchecked_AllElementsCollide) {
    RobinHoodUnorderedSet<TestStructTrivial, TestPolicy<TestStructTrivial, ConstantHash>> set;

    constexpr int N = 300;
    for (int i = 0; i < N; ++i) {
        set.insertUnchecked(TestStructTrivial{i});
    }
    EXPECT_EQ(set.size(), static_cast<size_t>(N));

    for (int i = 0; i < N; ++i) {
        auto it = set.find(TestStructTrivial{i});
        ASSERT_NE(it, set.end()) << "missing " << i;
        EXPECT_EQ(it->data, i);
    }
    EXPECT_EQ(set.find(TestStructTrivial{N}), set.end());
}

TEST_F(RobinHoodUnorderedSetTest, InsertUnchecked_AllElementsCollideWithErase) {
    RobinHoodUnorderedSet<TestStructTrivial, TestPolicy<TestStructTrivial, ConstantHash>> set;

    constexpr int N = 200;
    for (int i = 0; i < N; ++i) {
        set.insertUnchecked(TestStructTrivial{i});
    }
    for (int i = 0; i < N; i += 2) {
        set.erase(set.find(TestStructTrivial{i}));
    }

    for (int i = 0; i < N; ++i) {
        const bool present = set.find(TestStructTrivial{i}) != set.end();
        EXPECT_EQ(present, i % 2 == 1) << "i=" << i;
    }
}

TEST_F(RobinHoodUnorderedSetTest, InsertUnchecked_OnlyHighBitsDiffer) {
    RobinHoodUnorderedSet<int, TestPolicy<int, HighBitsOnlyHash>> set;
    for (int i = 0; i < 500; ++i) {
        set.insertUnchecked(i);
    }
    EXPECT_EQ(set.size(), 500u);
    for (int i = 0; i < 500; ++i) {
        EXPECT_NE(set.find(i), set.end()) << "missing " << i;
    }
}

TEST_F(RobinHoodUnorderedSetTest, InsertUnchecked_OnlyLowBitsDiffer) {
    RobinHoodUnorderedSet<int, TestPolicy<int, LowBitsOnlyHash>> set;
    for (int i = 0; i < 500; ++i) {
        set.insertUnchecked(i);
    }
    EXPECT_EQ(set.size(), 500u);
    for (int i = 0; i < 500; ++i) {
        EXPECT_NE(set.find(i), set.end()) << "missing " << i;
    }
}

// ---------------------------------------------------------------------
// insertUnchecked: value category / type requirements
// ---------------------------------------------------------------------

TEST_F(RobinHoodUnorderedSetTest, InsertUnchecked_CopyOnlyElement) {
    RobinHoodUnorderedSet<TestStructCopyable, TestPolicy<TestStructCopyable>> set;

    for (int i = 0; i < 200; ++i) {
        TestStructCopyable v{i};
        set.insertUnchecked(v);
    }

    EXPECT_EQ(set.size(), 200u);
    for (int i = 0; i < 200; ++i) {
        EXPECT_NE(set.find(TestStructCopyable{i}), set.end());
    }
}

TEST_F(RobinHoodUnorderedSetTest, InsertUnchecked_MoveOnlyElement) {
    RobinHoodUnorderedSet<TestStructMovable, TestPolicy<TestStructMovable>> set;

    for (int i = 0; i < 200; ++i) {
        set.insertUnchecked(TestStructMovable{i});
    }

    EXPECT_EQ(set.size(), 200u);
    for (int i = 0; i < 200; ++i) {
        auto it = set.find(TestStructMovable{i});
        ASSERT_NE(it, set.end());
        EXPECT_EQ(it->data, i);
    }
}

TEST_F(RobinHoodUnorderedSetTest, InsertUnchecked_RvalueIsMovedFrom) {
    RobinHoodUnorderedSet<std::string, TestPolicy<std::string, StdStringHash>> set;

    std::string s = "a string long enough to avoid any small string optimisation";
    set.insertUnchecked(std::move(s));

    EXPECT_NE(set.find("a string long enough to avoid any small string optimisation"), set.end());
    EXPECT_TRUE(s.empty()) << "heap-allocated string should have been moved from";
}

// ---------------------------------------------------------------------
// insertUnchecked: lifetime management
// ---------------------------------------------------------------------

TEST_F(RobinHoodUnorderedSetTest, InsertUnchecked_Lifetime_NoLeaksOrDoubleDestroyThroughGrowth) {
    Tracked::live = 0;
    {
        RobinHoodUnorderedSet<Tracked, TestPolicy<Tracked>> set;
        for (int i = 0; i < 500; ++i) {
            set.insertUnchecked(Tracked{i});
        }
        EXPECT_EQ(Tracked::live, 500);
    }
    EXPECT_EQ(Tracked::live, 0);
}

TEST_F(RobinHoodUnorderedSetTest, InsertUnchecked_Lifetime_EraseDestroysElement) {
    Tracked::live = 0;
    {
        RobinHoodUnorderedSet<Tracked, TestPolicy<Tracked>> set;
        for (int i = 0; i < 100; ++i) {
            set.insertUnchecked(Tracked{i});
        }
        for (int i = 0; i < 100; i += 2) {
            set.erase(set.find(Tracked{i}));
        }
        EXPECT_EQ(Tracked::live, 50);
    }
    EXPECT_EQ(Tracked::live, 0);
}

TEST_F(RobinHoodUnorderedSetTest, InsertUnchecked_Lifetime_ClearDestroysElements) {
    Tracked::live = 0;
    {
        RobinHoodUnorderedSet<Tracked, TestPolicy<Tracked>> set;
        for (int i = 0; i < 100; ++i) {
            set.insertUnchecked(Tracked{i});
        }
        set.clear();
        EXPECT_EQ(Tracked::live, 0);

        set.insertUnchecked(Tracked{1});
        EXPECT_EQ(Tracked::live, 1);
    }
    EXPECT_EQ(Tracked::live, 0);
}

// ---------------------------------------------------------------------
// insertUnchecked: container copy / move
// ---------------------------------------------------------------------

TEST_F(RobinHoodUnorderedSetTest, InsertUnchecked_CopyConstructionPreservesElements) {
    using Set = RobinHoodUnorderedSet<int>;
    if constexpr (std::is_copy_constructible_v<Set>) {
        Set a;
        for (int i = 0; i < 100; ++i) {
            a.insertUnchecked(i);
        }

        Set b(a);
        EXPECT_EQ(b.size(), 100u);
        EXPECT_EQ(collectSorted(a), collectSorted(b));

        // Copy stays usable with unchecked inserts of new values
        b.insertUnchecked(1000);
        EXPECT_NE(b.find(1000), b.end());
        EXPECT_EQ(a.find(1000), a.end());
    } else {
        GTEST_SKIP() << "RobinHoodUnorderedSet is not copy constructible";
    }
}

} // namespace