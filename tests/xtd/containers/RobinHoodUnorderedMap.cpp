#include <gtest/gtest.h>

#include "xtd/containers/Traits.h"
#include "xtd/containers/UnorderedMap.h"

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

class RobinHoodUnorderedMapTest : public ::testing::Test {};

// ---------------------------------------------------------------------
// Helper types
// (hashers and comparators operate on the KEY only)
// ---------------------------------------------------------------------

struct CustomHash {
    template<typename T>
    [[maybe_unused]] uint64_t operator()(const T& v) const { return xtd::hash::Hash<decltype(v.data)>{}(v.data); }
};

// Every key collides: worst case for probing, must still be correct.
struct ConstantHash {
    template<typename T>
    [[maybe_unused]] uint64_t operator()(const T&) const { return 42; }
};

// Low bits are always zero, only the high bits differ.
struct HighBitsOnlyHash {
    [[maybe_unused]] uint64_t operator()(int v) const { return static_cast<uint64_t>(v) << 40; }
};

// Only low bits differ, high bits (control-byte tag in a swiss table) are constant.
struct LowBitsOnlyHash {
    [[maybe_unused]] uint64_t operator()(int v) const { return static_cast<uint64_t>(v) & 0xFFFFu; }
};

struct StdStringHash {
    [[maybe_unused]] uint64_t operator()(const std::string& s) const { return std::hash<std::string>{}(s); }
};

// The policy is parameterised on the key type.
template<typename Key, typename Hasher = CustomHash>
struct TestPolicy {
    using HasherType = Hasher;
    using ComparatorType = xtd::containers::DefaultEqualComparator<Key>;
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

// Deterministic value associated with every key, so lookups can verify the payload too.
constexpr int valueOf(int key) { return key * 2 + 1; }

// Builds the {key, value} element for an int key.
inline std::pair<int, int> kv(int key) { return {key, valueOf(key)}; }

// Collects the keys of the map in sorted order.
template<typename Map>
std::vector<int> collectSorted(const Map& map) {
    std::vector<int> out;
    for (const auto& entry : map) {
        out.push_back(entry.first);
    }
    std::sort(out.begin(), out.end());
    return out;
}

// Collects {key, value} pairs in sorted order.
template<typename Map>
std::vector<std::pair<int, int>> collectPairsSorted(const Map& map) {
    std::vector<std::pair<int, int>> out;
    for (const auto& entry : map) {
        out.emplace_back(entry.first, entry.second);
    }
    std::sort(out.begin(), out.end());
    return out;
}

// ---------------------------------------------------------------------
// Construction / empty state
// ---------------------------------------------------------------------

TEST_F(RobinHoodUnorderedMapTest, Construction_Default) {
    RobinHoodUnorderedMap<int, int> map;
}

TEST_F(RobinHoodUnorderedMapTest, Construction_TrivialStructWithCustomPolicy) {
    RobinHoodUnorderedMap<TestStructTrivial, int, TestPolicy<TestStructTrivial>> map;
}

TEST_F(RobinHoodUnorderedMapTest, Empty_NewMapIsEmpty) {
    RobinHoodUnorderedMap<int, int> map;
    EXPECT_TRUE(map.empty());
    EXPECT_EQ(map.size(), 0u);
    EXPECT_EQ(map.begin(), map.end());
}

TEST_F(RobinHoodUnorderedMapTest, Empty_FindOnEmptyReturnsEnd) {
    RobinHoodUnorderedMap<int, int> map;
    EXPECT_EQ(map.find(0), map.end());
    EXPECT_EQ(map.find(123), map.end());
}

// ---------------------------------------------------------------------
// Insert / find
// ---------------------------------------------------------------------

TEST_F(RobinHoodUnorderedMapTest, Insert_SingleElement) {
    RobinHoodUnorderedMap<int, int> map;
    map.insert(kv(7));

    EXPECT_FALSE(map.empty());
    EXPECT_EQ(map.size(), 1u);
    auto it = map.find(7);
    ASSERT_NE(it, map.end());
    EXPECT_EQ(it->first, 7);
    EXPECT_EQ(it->second, valueOf(7));
}

TEST_F(RobinHoodUnorderedMapTest, Insert_TrivialStruct) {
    RobinHoodUnorderedMap<TestStructTrivial, int, TestPolicy<TestStructTrivial>> map;

    map.insert(std::pair<TestStructTrivial, int>{TestStructTrivial{2}, 20});
    auto it = map.find(TestStructTrivial{2});
    ASSERT_NE(it, map.end());
    EXPECT_EQ(it->first, TestStructTrivial{2});
    EXPECT_EQ(it->second, 20);
}

TEST_F(RobinHoodUnorderedMapTest, Insert_DuplicateDoesNotGrowMap) {
    RobinHoodUnorderedMap<int, int> map;
    map.insert(5, 1);
    map.insert(5, 2);
    map.insert(5, 3);

    EXPECT_EQ(map.size(), 1u);
    EXPECT_EQ(collectSorted(map), std::vector<int>{5});
}

TEST_F(RobinHoodUnorderedMapTest, Insert_MultipleDistinctElements) {
    RobinHoodUnorderedMap<int, int> map;
    for (int i = 0; i < 10; ++i) {
        map.insert(kv(i));
    }

    EXPECT_EQ(map.size(), 10u);
    for (int i = 0; i < 10; ++i) {
        auto it = map.find(i);
        ASSERT_NE(it, map.end()) << "missing " << i;
        EXPECT_EQ(it->first, i);
        EXPECT_EQ(it->second, valueOf(i));
    }
}

TEST_F(RobinHoodUnorderedMapTest, Find_MissingElementReturnsEnd) {
    RobinHoodUnorderedMap<int, int> map;
    map.insert(kv(1));
    map.insert(kv(2));
    map.insert(kv(3));

    EXPECT_EQ(map.find(4), map.end());
    EXPECT_EQ(map.find(-1), map.end());
    EXPECT_EQ(map.find(0), map.end());
}

TEST_F(RobinHoodUnorderedMapTest, Insert_NegativeAndExtremeValues) {
    RobinHoodUnorderedMap<int, int> map;
    const std::vector<int> keys = {0, -1, 1, INT32_MIN, INT32_MAX, -123456, 123456};
    for (int k : keys) {
        map.insert(kv(k));
    }

    EXPECT_EQ(map.size(), keys.size());
    for (int k : keys) {
        auto it = map.find(k);
        ASSERT_NE(it, map.end()) << "missing " << k;
        EXPECT_EQ(it->second, valueOf(k));
    }
}

TEST_F(RobinHoodUnorderedMapTest, Insert_Strings) {
    RobinHoodUnorderedMap<std::string, int, TestPolicy<std::string, StdStringHash>> map;

    map.insert(std::pair<std::string, int>{std::string("hello"), 1});
    map.insert(std::pair<std::string, int>{std::string("world"), 2});
    map.insert(std::pair<std::string, int>{std::string(""), 3});
    map.insert(std::pair<std::string, int>{
        std::string("a string long enough to avoid any small string optimisation"), 4});

    EXPECT_EQ(map.size(), 4u);
    ASSERT_NE(map.find("hello"), map.end());
    EXPECT_EQ(map.find("hello")->second, 1);
    ASSERT_NE(map.find("world"), map.end());
    EXPECT_EQ(map.find("world")->second, 2);
    ASSERT_NE(map.find(""), map.end());
    EXPECT_EQ(map.find("")->second, 3);
    ASSERT_NE(map.find("a string long enough to avoid any small string optimisation"), map.end());
    EXPECT_EQ(map.find("a string long enough to avoid any small string optimisation")->second, 4);
    EXPECT_EQ(map.find("hell"), map.end());
}

// ---------------------------------------------------------------------
// Growth / rehash
// ---------------------------------------------------------------------

TEST_F(RobinHoodUnorderedMapTest, Growth_ManyInsertsSurviveRehash) {
    constexpr int N = 10000;
    RobinHoodUnorderedMap<int, int> map;

    for (int i = 0; i < N; ++i) {
        map.insert(kv(i));
        ASSERT_EQ(map.size(), static_cast<size_t>(i + 1));
    }

    for (int i = 0; i < N; ++i) {
        auto it = map.find(i);
        ASSERT_NE(it, map.end()) << "missing " << i;
        EXPECT_EQ(it->first, i);
        EXPECT_EQ(it->second, valueOf(i));
    }
    EXPECT_EQ(map.find(N), map.end());
    EXPECT_EQ(map.find(-1), map.end());
}

TEST_F(RobinHoodUnorderedMapTest, Growth_ElementsStillFoundAtEveryStep) {
    // Check lookups after every insertion so that each rehash boundary is verified
    RobinHoodUnorderedMap<int, int> map;
    for (int i = 0; i < 300; ++i) {
        map.insert(kv(i));
        for (int j = 0; j <= i; ++j) {
            auto it = map.find(j);
            ASSERT_NE(it, map.end()) << "lost " << j << " after inserting " << i;
            ASSERT_EQ(it->second, valueOf(j)) << "value corrupted for " << j << " after inserting " << i;
        }
    }
}

// ---------------------------------------------------------------------
// Erase
// ---------------------------------------------------------------------

TEST_F(RobinHoodUnorderedMapTest, Erase_SingleElementByIterator) {
    RobinHoodUnorderedMap<TestStructTrivial, int, TestPolicy<TestStructTrivial>> map;

    map.insert(std::pair<TestStructTrivial, int>{TestStructTrivial{2}, 20});
    auto it = map.find(TestStructTrivial{2});
    ASSERT_NE(it, map.end());
    EXPECT_EQ(it->first, TestStructTrivial{2});
    EXPECT_EQ(it->second, 20);

    map.erase(it);
    EXPECT_EQ(map.find(TestStructTrivial{2}), map.end());
    EXPECT_EQ(map.size(), 0u);
    EXPECT_TRUE(map.empty());
}

TEST_F(RobinHoodUnorderedMapTest, Erase_OnlyRemovesTarget) {
    RobinHoodUnorderedMap<int, int> map;
    for (int i = 0; i < 5; ++i) {
        map.insert(kv(i));
    }

    map.erase(map.find(2));

    EXPECT_EQ(map.size(), 4u);
    EXPECT_EQ(map.find(2), map.end());
    EXPECT_EQ(collectSorted(map), (std::vector<int>{0, 1, 3, 4}));
    EXPECT_EQ(collectPairsSorted(map),
              (std::vector<std::pair<int, int>>{kv(0), kv(1), kv(3), kv(4)}));
}

TEST_F(RobinHoodUnorderedMapTest, Erase_ReinsertAfterErase) {
    RobinHoodUnorderedMap<int, int> map;
    map.insert(kv(10));
    map.erase(map.find(10));
    EXPECT_EQ(map.find(10), map.end());

    map.insert(10, 999);
    EXPECT_EQ(map.size(), 1u);
    ASSERT_NE(map.find(10), map.end());
    EXPECT_EQ(map.find(10)->first, 10);
    EXPECT_EQ(map.find(10)->second, 999);
}

TEST_F(RobinHoodUnorderedMapTest, Erase_EvenElementsFromLargeMap) {
    constexpr int N = 5000;
    RobinHoodUnorderedMap<int, int> map;
    for (int i = 0; i < N; ++i) {
        map.insert(kv(i));
    }

    for (int i = 0; i < N; i += 2) {
        auto it = map.find(i);
        ASSERT_NE(it, map.end());
        map.erase(it);
    }

    EXPECT_EQ(map.size(), static_cast<size_t>(N / 2));
    for (int i = 0; i < N; ++i) {
        if (i % 2 == 0) {
            EXPECT_EQ(map.find(i), map.end()) << "even " << i << " should be gone";
        } else {
            auto it = map.find(i);
            ASSERT_NE(it, map.end()) << "odd " << i << " should remain";
            EXPECT_EQ(it->second, valueOf(i));
        }
    }
}

TEST_F(RobinHoodUnorderedMapTest, Erase_AllElementsThenReuse) {
    RobinHoodUnorderedMap<int, int> map;
    for (int i = 0; i < 1000; ++i) {
        map.insert(kv(i));
    }
    for (int i = 0; i < 1000; ++i) {
        map.erase(map.find(i));
    }

    EXPECT_TRUE(map.empty());
    EXPECT_EQ(map.begin(), map.end());

    for (int i = 0; i < 1000; ++i) {
        map.insert(kv(i + 5000));
    }
    EXPECT_EQ(map.size(), 1000u);
    for (int i = 0; i < 1000; ++i) {
        auto it = map.find(i + 5000);
        ASSERT_NE(it, map.end());
        EXPECT_EQ(it->second, valueOf(i + 5000));
        EXPECT_EQ(map.find(i), map.end());
    }
}

TEST_F(RobinHoodUnorderedMapTest, Erase_RepeatedInsertEraseChurn) {
    // Stresses tombstone handling: the live map stays tiny but many slots get
    // marked deleted over time. Lookups must stay correct and the map must not blow up.
    RobinHoodUnorderedMap<int, int> map;
    map.insert(kv(-1)); // permanent resident

    for (int i = 0; i < 20000; ++i) {
        map.insert(kv(i));
        ASSERT_NE(map.find(i), map.end());
        map.erase(map.find(i));
        ASSERT_EQ(map.find(i), map.end());
        ASSERT_EQ(map.size(), 1u);
    }

    ASSERT_NE(map.find(-1), map.end());
    EXPECT_EQ(map.find(-1)->second, valueOf(-1));
}

TEST_F(RobinHoodUnorderedMapTest, Erase_RollingWindow) {
    // Keep a sliding window of 64 live elements while moving through 10k keys
    constexpr int Window = 64;
    constexpr int Total = 10000;
    RobinHoodUnorderedMap<int, int> map;

    for (int i = 0; i < Total; ++i) {
        map.insert(kv(i));
        if (i >= Window) {
            map.erase(map.find(i - Window));
        }
    }

    EXPECT_EQ(map.size(), static_cast<size_t>(Window));
    for (int i = Total - Window; i < Total; ++i) {
        auto it = map.find(i);
        ASSERT_NE(it, map.end());
        EXPECT_EQ(it->second, valueOf(i));
    }
    EXPECT_EQ(map.find(Total - Window - 1), map.end());
}

// ---------------------------------------------------------------------
// Iteration
// ---------------------------------------------------------------------

TEST_F(RobinHoodUnorderedMapTest, Iteration_VisitsEachElementExactlyOnce) {
    constexpr int N = 1000;
    RobinHoodUnorderedMap<int, int> map;
    for (int i = 0; i < N; ++i) {
        map.insert(kv(i));
    }

    std::vector<int> expected(N);
    std::iota(expected.begin(), expected.end(), 0);

    EXPECT_EQ(collectSorted(map), expected);

    std::vector<std::pair<int, int>> expectedPairs;
    for (int i = 0; i < N; ++i) {
        expectedPairs.push_back(kv(i));
    }
    EXPECT_EQ(collectPairsSorted(map), expectedPairs);
}

TEST_F(RobinHoodUnorderedMapTest, Iteration_ExplicitIteratorLoopMatchesSize) {
    RobinHoodUnorderedMap<int, int> map;
    for (int i = 0; i < 257; ++i) {
        map.insert(kv(i * 3));
    }

    size_t count = 0;
    for (auto it = map.begin(); it != map.end(); ++it) {
        ++count;
    }
    EXPECT_EQ(count, map.size());
}

TEST_F(RobinHoodUnorderedMapTest, Iteration_SkipsErasedElements) {
    RobinHoodUnorderedMap<int, int> map;
    for (int i = 0; i < 100; ++i) {
        map.insert(kv(i));
    }
    for (int i = 0; i < 100; i += 3) {
        map.erase(map.find(i));
    }

    std::vector<int> expected;
    for (int i = 0; i < 100; ++i) {
        if (i % 3 != 0) {
            expected.push_back(i);
        }
    }
    EXPECT_EQ(collectSorted(map), expected);
}

TEST_F(RobinHoodUnorderedMapTest, Iteration_FoundIteratorDereferencesToPair) {
    RobinHoodUnorderedMap<int, int> map;
    for (int i = 0; i < 500; ++i) {
        map.insert(kv(i));
    }
    for (int i = 0; i < 500; ++i) {
        auto it = map.find(i);
        ASSERT_NE(it, map.end());
        EXPECT_EQ((*it).first, i);
        EXPECT_EQ((*it).second, valueOf(i));
        EXPECT_EQ(it->first, i);
        EXPECT_EQ(it->second, valueOf(i));
    }
}

// ---------------------------------------------------------------------
// Clear
// ---------------------------------------------------------------------

TEST_F(RobinHoodUnorderedMapTest, Clear_RemovesEverything) {
    RobinHoodUnorderedMap<int, int> map;
    for (int i = 0; i < 100; ++i) {
        map.insert(kv(i));
    }

    map.clear();

    EXPECT_TRUE(map.empty());
    EXPECT_EQ(map.size(), 0u);
    EXPECT_EQ(map.begin(), map.end());
    for (int i = 0; i < 100; ++i) {
        EXPECT_EQ(map.find(i), map.end());
    }
}

TEST_F(RobinHoodUnorderedMapTest, Clear_MapIsReusableAfterClear) {
    RobinHoodUnorderedMap<int, int> map;
    for (int i = 0; i < 100; ++i) {
        map.insert(kv(i));
    }
    map.clear();

    for (int i = 50; i < 150; ++i) {
        map.insert(kv(i));
    }

    EXPECT_EQ(map.size(), 100u);
    EXPECT_EQ(map.find(10), map.end());
    ASSERT_NE(map.find(100), map.end());
    EXPECT_EQ(map.find(100)->second, valueOf(100));
}

TEST_F(RobinHoodUnorderedMapTest, Clear_OnEmptyMapIsNoOp) {
    RobinHoodUnorderedMap<int, int> map;
    map.clear();
    EXPECT_TRUE(map.empty());
}

// ---------------------------------------------------------------------
// Hash quality edge cases
// ---------------------------------------------------------------------

TEST_F(RobinHoodUnorderedMapTest, Hash_AllKeysCollide) {
    RobinHoodUnorderedMap<TestStructTrivial, int, TestPolicy<TestStructTrivial, ConstantHash>> map;

    constexpr int N = 300;
    for (int i = 0; i < N; ++i) {
        map.insert(std::pair<TestStructTrivial, int>{TestStructTrivial{i}, valueOf(i)});
    }
    EXPECT_EQ(map.size(), static_cast<size_t>(N));

    for (int i = 0; i < N; ++i) {
        auto it = map.find(TestStructTrivial{i});
        ASSERT_NE(it, map.end()) << "missing " << i;
        EXPECT_EQ(it->first.data, i);
        EXPECT_EQ(it->second, valueOf(i));
    }
    EXPECT_EQ(map.find(TestStructTrivial{N}), map.end());
}

TEST_F(RobinHoodUnorderedMapTest, Hash_AllKeysCollideWithErase) {
    RobinHoodUnorderedMap<TestStructTrivial, int, TestPolicy<TestStructTrivial, ConstantHash>> map;

    constexpr int N = 200;
    for (int i = 0; i < N; ++i) {
        map.insert(std::pair<TestStructTrivial, int>{TestStructTrivial{i}, valueOf(i)});
    }
    // Erase from the middle of the probe chain; later elements must stay reachable
    for (int i = 0; i < N; i += 2) {
        map.erase(map.find(TestStructTrivial{i}));
    }

    for (int i = 0; i < N; ++i) {
        auto it = map.find(TestStructTrivial{i});
        const bool present = it != map.end();
        EXPECT_EQ(present, i % 2 == 1) << "i=" << i;
        if (present) {
            EXPECT_EQ(it->second, valueOf(i)) << "i=" << i;
        }
    }
}

TEST_F(RobinHoodUnorderedMapTest, Hash_OnlyHighBitsDiffer) {
    RobinHoodUnorderedMap<int, int, TestPolicy<int, HighBitsOnlyHash>> map;
    for (int i = 0; i < 500; ++i) {
        map.insert(kv(i));
    }
    EXPECT_EQ(map.size(), 500u);
    for (int i = 0; i < 500; ++i) {
        auto it = map.find(i);
        ASSERT_NE(it, map.end()) << "missing " << i;
        EXPECT_EQ(it->second, valueOf(i));
    }
}

TEST_F(RobinHoodUnorderedMapTest, Hash_OnlyLowBitsDiffer) {
    RobinHoodUnorderedMap<int, int, TestPolicy<int, LowBitsOnlyHash>> map;
    for (int i = 0; i < 500; ++i) {
        map.insert(kv(i));
    }
    EXPECT_EQ(map.size(), 500u);
    for (int i = 0; i < 500; ++i) {
        auto it = map.find(i);
        ASSERT_NE(it, map.end()) << "missing " << i;
        EXPECT_EQ(it->second, valueOf(i));
    }
}

// ---------------------------------------------------------------------
// Value category / type requirements
// ---------------------------------------------------------------------

TEST_F(RobinHoodUnorderedMapTest, Types_CopyOnlyElement) {
    RobinHoodUnorderedMap<TestStructCopyable, int, TestPolicy<TestStructCopyable>> map;

    // Many inserts so that rehash has to copy elements around
    for (int i = 0; i < 200; ++i) {
        std::pair<TestStructCopyable, int> v{TestStructCopyable{i}, valueOf(i)};
        map.insert(v);
    }

    EXPECT_EQ(map.size(), 200u);
    for (int i = 0; i < 200; ++i) {
        auto it = map.find(TestStructCopyable{i});
        ASSERT_NE(it, map.end());
        EXPECT_EQ(it->second, valueOf(i));
    }
}

TEST_F(RobinHoodUnorderedMapTest, Types_MoveOnlyElement) {
    RobinHoodUnorderedMap<TestStructMovable, int, TestPolicy<TestStructMovable>> map;

    // Many inserts so that rehash has to move elements around
    for (int i = 0; i < 200; ++i) {
        map.insert(std::pair<TestStructMovable, int>{TestStructMovable{i}, valueOf(i)});
    }

    EXPECT_EQ(map.size(), 200u);
    for (int i = 0; i < 200; ++i) {
        auto it = map.find(TestStructMovable{i});
        ASSERT_NE(it, map.end());
        EXPECT_EQ(it->first.data, i);
        EXPECT_EQ(it->second, valueOf(i));
    }
}

// ---------------------------------------------------------------------
// Lifetime management
// ---------------------------------------------------------------------

TEST_F(RobinHoodUnorderedMapTest, Lifetime_NoLeaksOrDoubleDestroyThroughGrowth) {
    Tracked::live = 0;
    {
        RobinHoodUnorderedMap<Tracked, int, TestPolicy<Tracked>> map;
        for (int i = 0; i < 500; ++i) {
            map.insert(std::pair<Tracked, int>{Tracked{i}, valueOf(i)});
        }
        // Exactly one live Tracked per stored element, nothing left from old buckets
        EXPECT_EQ(Tracked::live, 500);
    }
    EXPECT_EQ(Tracked::live, 0);
}

TEST_F(RobinHoodUnorderedMapTest, Lifetime_EraseDestroysElement) {
    Tracked::live = 0;
    {
        RobinHoodUnorderedMap<Tracked, int, TestPolicy<Tracked>> map;
        for (int i = 0; i < 100; ++i) {
            map.insert(std::pair<Tracked, int>{Tracked{i}, valueOf(i)});
        }
        for (int i = 0; i < 100; i += 2) {
            map.erase(map.find(Tracked{i}));
        }
        EXPECT_EQ(Tracked::live, 50);
    }
    EXPECT_EQ(Tracked::live, 0);
}

TEST_F(RobinHoodUnorderedMapTest, Lifetime_ClearDestroysElements) {
    Tracked::live = 0;
    {
        RobinHoodUnorderedMap<Tracked, int, TestPolicy<Tracked>> map;
        for (int i = 0; i < 100; ++i) {
            map.insert(std::pair<Tracked, int>{Tracked{i}, valueOf(i)});
        }
        map.clear();
        EXPECT_EQ(Tracked::live, 0);

        map.insert(std::pair<Tracked, int>{Tracked{1}, 1});
        EXPECT_EQ(Tracked::live, 1);
    }
    EXPECT_EQ(Tracked::live, 0);
}

TEST_F(RobinHoodUnorderedMapTest, Lifetime_DuplicateInsertDoesNotLeak) {
    Tracked::live = 0;
    {
        RobinHoodUnorderedMap<Tracked, int, TestPolicy<Tracked>> map;
        for (int i = 0; i < 10; ++i) {
            map.insert(std::pair<Tracked, int>{Tracked{7}, i});
        }
        EXPECT_EQ(map.size(), 1u);
        EXPECT_EQ(Tracked::live, 1);
    }
    EXPECT_EQ(Tracked::live, 0);
}

// ---------------------------------------------------------------------
// Copy / move of the container itself
// (skipped automatically if the map doesn't support the operation)
// ---------------------------------------------------------------------

TEST_F(RobinHoodUnorderedMapTest, Container_CopyConstruction) {
    using Map = RobinHoodUnorderedMap<int, int>;
    if constexpr (std::is_copy_constructible_v<Map>) {
        Map a;
        for (int i = 0; i < 100; ++i) {
            a.insert(kv(i));
        }

        Map b(a);
        EXPECT_EQ(b.size(), 100u);
        EXPECT_EQ(collectPairsSorted(a), collectPairsSorted(b));

        // Copies are independent
        b.erase(b.find(5));
        EXPECT_NE(a.find(5), a.end());
        EXPECT_EQ(b.find(5), b.end());
    } else {
        GTEST_SKIP() << "RobinHoodUnorderedMap is not copy constructible";
    }
}

TEST_F(RobinHoodUnorderedMapTest, Container_MoveConstruction) {
    using Map = RobinHoodUnorderedMap<int, int>;
    if constexpr (std::is_move_constructible_v<Map>) {
        Map a;
        for (int i = 0; i < 100; ++i) {
            a.insert(kv(i));
        }

        Map b(std::move(a));
        EXPECT_EQ(b.size(), 100u);
        for (int i = 0; i < 100; ++i) {
            auto it = b.find(i);
            ASSERT_NE(it, b.end());
            EXPECT_EQ(it->second, valueOf(i));
        }
    } else {
        GTEST_SKIP() << "RobinHoodUnorderedMap is not move constructible";
    }
}

// ---------------------------------------------------------------------
// insertUnchecked
// (caller guarantees the key is NOT already in the map; every test
//  below respects that precondition)
// ---------------------------------------------------------------------

TEST_F(RobinHoodUnorderedMapTest, InsertUnchecked_SingleElement) {
    RobinHoodUnorderedMap<int, int> map;
    map.insertUnchecked(kv(7));

    EXPECT_FALSE(map.empty());
    EXPECT_EQ(map.size(), 1u);
    auto it = map.find(7);
    ASSERT_NE(it, map.end());
    EXPECT_EQ(it->first, 7);
    EXPECT_EQ(it->second, valueOf(7));
}

TEST_F(RobinHoodUnorderedMapTest, InsertUnchecked_TrivialStruct) {
    RobinHoodUnorderedMap<TestStructTrivial, int, TestPolicy<TestStructTrivial>> map;

    map.insertUnchecked(std::pair<TestStructTrivial, int>{TestStructTrivial{2}, 20});
    auto it = map.find(TestStructTrivial{2});
    ASSERT_NE(it, map.end());
    EXPECT_EQ(it->first, TestStructTrivial{2});
    EXPECT_EQ(it->second, 20);
}

TEST_F(RobinHoodUnorderedMapTest, InsertUnchecked_MultipleDistinctElements) {
    RobinHoodUnorderedMap<int, int> map;
    for (int i = 0; i < 10; ++i) {
        map.insertUnchecked(kv(i));
    }

    EXPECT_EQ(map.size(), 10u);
    for (int i = 0; i < 10; ++i) {
        auto it = map.find(i);
        ASSERT_NE(it, map.end()) << "missing " << i;
        EXPECT_EQ(it->first, i);
        EXPECT_EQ(it->second, valueOf(i));
    }
    EXPECT_EQ(map.find(10), map.end());
}

TEST_F(RobinHoodUnorderedMapTest, InsertUnchecked_NegativeAndExtremeValues) {
    RobinHoodUnorderedMap<int, int> map;
    const std::vector<int> keys = {0, -1, 1, INT32_MIN, INT32_MAX, -123456, 123456};
    for (int k : keys) {
        map.insertUnchecked(kv(k));
    }

    EXPECT_EQ(map.size(), keys.size());
    for (int k : keys) {
        auto it = map.find(k);
        ASSERT_NE(it, map.end()) << "missing " << k;
        EXPECT_EQ(it->second, valueOf(k));
    }
}

TEST_F(RobinHoodUnorderedMapTest, InsertUnchecked_Strings) {
    RobinHoodUnorderedMap<std::string, int, TestPolicy<std::string, StdStringHash>> map;

    map.insertUnchecked(std::pair<std::string, int>{std::string("hello"), 1});
    map.insertUnchecked(std::pair<std::string, int>{std::string("world"), 2});
    map.insertUnchecked(std::pair<std::string, int>{std::string(""), 3});
    map.insertUnchecked(std::pair<std::string, int>{
        std::string("a string long enough to avoid any small string optimisation"), 4});

    EXPECT_EQ(map.size(), 4u);
    ASSERT_NE(map.find("hello"), map.end());
    EXPECT_EQ(map.find("hello")->second, 1);
    ASSERT_NE(map.find("world"), map.end());
    EXPECT_EQ(map.find("world")->second, 2);
    ASSERT_NE(map.find(""), map.end());
    EXPECT_EQ(map.find("")->second, 3);
    ASSERT_NE(map.find("a string long enough to avoid any small string optimisation"), map.end());
    EXPECT_EQ(map.find("a string long enough to avoid any small string optimisation")->second, 4);
    EXPECT_EQ(map.find("hell"), map.end());
}

TEST_F(RobinHoodUnorderedMapTest, InsertUnchecked_LvalueArgument) {
    RobinHoodUnorderedMap<int, int> map;
    const std::pair<int, int> entry{42, 84};
    map.insertUnchecked(entry);

    EXPECT_EQ(map.size(), 1u);
    ASSERT_NE(map.find(42), map.end());
    EXPECT_EQ(map.find(42)->second, 84);
    EXPECT_EQ(entry.first, 42); // source untouched
    EXPECT_EQ(entry.second, 84);
}

// ---------------------------------------------------------------------
// insertUnchecked: growth / rehash
// ---------------------------------------------------------------------

TEST_F(RobinHoodUnorderedMapTest, InsertUnchecked_ManyInsertsSurviveRehash) {
    constexpr int N = 10000;
    RobinHoodUnorderedMap<int, int> map;

    for (int i = 0; i < N; ++i) {
        map.insertUnchecked(kv(i));
        ASSERT_EQ(map.size(), static_cast<size_t>(i + 1));
    }

    for (int i = 0; i < N; ++i) {
        auto it = map.find(i);
        ASSERT_NE(it, map.end()) << "missing " << i;
        EXPECT_EQ(it->first, i);
        EXPECT_EQ(it->second, valueOf(i));
    }
    EXPECT_EQ(map.find(N), map.end());
    EXPECT_EQ(map.find(-1), map.end());
}

TEST_F(RobinHoodUnorderedMapTest, InsertUnchecked_ElementsStillFoundAtEveryStep) {
    RobinHoodUnorderedMap<int, int> map;
    for (int i = 0; i < 300; ++i) {
        map.insertUnchecked(kv(i));
        for (int j = 0; j <= i; ++j) {
            auto it = map.find(j);
            ASSERT_NE(it, map.end()) << "lost " << j << " after inserting " << i;
            ASSERT_EQ(it->second, valueOf(j)) << "value corrupted for " << j << " after inserting " << i;
        }
    }
}

// ---------------------------------------------------------------------
// insertUnchecked: interaction with insert / erase / clear
// ---------------------------------------------------------------------

TEST_F(RobinHoodUnorderedMapTest, InsertUnchecked_ThenInsertDuplicateIsIgnored) {
    RobinHoodUnorderedMap<int, int> map;
    for (int i = 0; i < 100; ++i) {
        map.insertUnchecked(kv(i));
    }

    // Checked insert must see keys added through the unchecked path
    for (int i = 0; i < 100; ++i) {
        map.insert(kv(i));
    }

    EXPECT_EQ(map.size(), 100u);
    std::vector<int> expected(100);
    std::iota(expected.begin(), expected.end(), 0);
    EXPECT_EQ(collectSorted(map), expected);
}

TEST_F(RobinHoodUnorderedMapTest, InsertUnchecked_MixedWithInsert) {
    RobinHoodUnorderedMap<int, int> map;
    for (int i = 0; i < 1000; ++i) {
        if (i % 2 == 0) {
            map.insert(kv(i));
        } else {
            map.insertUnchecked(kv(i));
        }
    }

    EXPECT_EQ(map.size(), 1000u);
    for (int i = 0; i < 1000; ++i) {
        auto it = map.find(i);
        ASSERT_NE(it, map.end()) << "missing " << i;
        EXPECT_EQ(it->second, valueOf(i));
    }
}

TEST_F(RobinHoodUnorderedMapTest, InsertUnchecked_InsertThenEraseThenUncheckedReinsert) {
    // After erase the key is absent again, so insertUnchecked is legal for it
    RobinHoodUnorderedMap<int, int> map;
    map.insert(kv(10));
    map.erase(map.find(10));
    EXPECT_EQ(map.find(10), map.end());

    map.insertUnchecked(10, 999);
    EXPECT_EQ(map.size(), 1u);
    ASSERT_NE(map.find(10), map.end());
    EXPECT_EQ(map.find(10)->first, 10);
    EXPECT_EQ(map.find(10)->second, 999);
}

TEST_F(RobinHoodUnorderedMapTest, InsertUnchecked_EraseEvenElementsFromLargeMap) {
    constexpr int N = 5000;
    RobinHoodUnorderedMap<int, int> map;
    for (int i = 0; i < N; ++i) {
        map.insertUnchecked(kv(i));
    }

    for (int i = 0; i < N; i += 2) {
        auto it = map.find(i);
        ASSERT_NE(it, map.end());
        map.erase(it);
    }

    EXPECT_EQ(map.size(), static_cast<size_t>(N / 2));
    for (int i = 0; i < N; ++i) {
        if (i % 2 == 0) {
            EXPECT_EQ(map.find(i), map.end()) << "even " << i << " should be gone";
        } else {
            auto it = map.find(i);
            ASSERT_NE(it, map.end()) << "odd " << i << " should remain";
            EXPECT_EQ(it->second, valueOf(i));
        }
    }
}

TEST_F(RobinHoodUnorderedMapTest, InsertUnchecked_ChurnWithTombstones) {
    // Each key is unique, so the precondition holds, while tombstones pile up
    RobinHoodUnorderedMap<int, int> map;
    map.insertUnchecked(kv(-1)); // permanent resident

    for (int i = 0; i < 20000; ++i) {
        map.insertUnchecked(kv(i));
        ASSERT_NE(map.find(i), map.end());
        map.erase(map.find(i));
        ASSERT_EQ(map.find(i), map.end());
        ASSERT_EQ(map.size(), 1u);
    }

    ASSERT_NE(map.find(-1), map.end());
    EXPECT_EQ(map.find(-1)->second, valueOf(-1));
}

TEST_F(RobinHoodUnorderedMapTest, InsertUnchecked_RollingWindow) {
    constexpr int Window = 64;
    constexpr int Total = 10000;
    RobinHoodUnorderedMap<int, int> map;

    for (int i = 0; i < Total; ++i) {
        map.insertUnchecked(kv(i));
        if (i >= Window) {
            map.erase(map.find(i - Window));
        }
    }

    EXPECT_EQ(map.size(), static_cast<size_t>(Window));
    for (int i = Total - Window; i < Total; ++i) {
        auto it = map.find(i);
        ASSERT_NE(it, map.end());
        EXPECT_EQ(it->second, valueOf(i));
    }
    EXPECT_EQ(map.find(Total - Window - 1), map.end());
}

TEST_F(RobinHoodUnorderedMapTest, InsertUnchecked_ClearAndReuse) {
    RobinHoodUnorderedMap<int, int> map;
    for (int i = 0; i < 100; ++i) {
        map.insertUnchecked(kv(i));
    }
    map.clear();
    EXPECT_TRUE(map.empty());

    // Same keys again: legal because clear() removed them
    for (int i = 0; i < 100; ++i) {
        map.insertUnchecked(i, valueOf(i) + 1);
    }
    EXPECT_EQ(map.size(), 100u);
    for (int i = 0; i < 100; ++i) {
        auto it = map.find(i);
        ASSERT_NE(it, map.end());
        EXPECT_EQ(it->second, valueOf(i) + 1); // new values, not stale ones
    }
}

// ---------------------------------------------------------------------
// insertUnchecked: iteration
// ---------------------------------------------------------------------

TEST_F(RobinHoodUnorderedMapTest, InsertUnchecked_IterationVisitsEachElementExactlyOnce) {
    constexpr int N = 1000;
    RobinHoodUnorderedMap<int, int> map;
    for (int i = 0; i < N; ++i) {
        map.insertUnchecked(kv(i));
    }

    std::vector<int> expected(N);
    std::iota(expected.begin(), expected.end(), 0);

    EXPECT_EQ(collectSorted(map), expected);

    std::vector<std::pair<int, int>> expectedPairs;
    for (int i = 0; i < N; ++i) {
        expectedPairs.push_back(kv(i));
    }
    EXPECT_EQ(collectPairsSorted(map), expectedPairs);
}

TEST_F(RobinHoodUnorderedMapTest, InsertUnchecked_IterationSkipsErasedElements) {
    RobinHoodUnorderedMap<int, int> map;
    for (int i = 0; i < 100; ++i) {
        map.insertUnchecked(kv(i));
    }
    for (int i = 0; i < 100; i += 3) {
        map.erase(map.find(i));
    }

    std::vector<int> expected;
    for (int i = 0; i < 100; ++i) {
        if (i % 3 != 0) {
            expected.push_back(i);
        }
    }
    EXPECT_EQ(collectSorted(map), expected);
}

// ---------------------------------------------------------------------
// insertUnchecked: hash quality edge cases
// ---------------------------------------------------------------------

TEST_F(RobinHoodUnorderedMapTest, InsertUnchecked_AllKeysCollide) {
    RobinHoodUnorderedMap<TestStructTrivial, int, TestPolicy<TestStructTrivial, ConstantHash>> map;

    constexpr int N = 300;
    for (int i = 0; i < N; ++i) {
        map.insertUnchecked(std::pair<TestStructTrivial, int>{TestStructTrivial{i}, valueOf(i)});
    }
    EXPECT_EQ(map.size(), static_cast<size_t>(N));

    for (int i = 0; i < N; ++i) {
        auto it = map.find(TestStructTrivial{i});
        ASSERT_NE(it, map.end()) << "missing " << i;
        EXPECT_EQ(it->first.data, i);
        EXPECT_EQ(it->second, valueOf(i));
    }
    EXPECT_EQ(map.find(TestStructTrivial{N}), map.end());
}

TEST_F(RobinHoodUnorderedMapTest, InsertUnchecked_AllKeysCollideWithErase) {
    RobinHoodUnorderedMap<TestStructTrivial, int, TestPolicy<TestStructTrivial, ConstantHash>> map;

    constexpr int N = 200;
    for (int i = 0; i < N; ++i) {
        map.insertUnchecked(std::pair<TestStructTrivial, int>{TestStructTrivial{i}, valueOf(i)});
    }
    for (int i = 0; i < N; i += 2) {
        map.erase(map.find(TestStructTrivial{i}));
    }

    for (int i = 0; i < N; ++i) {
        auto it = map.find(TestStructTrivial{i});
        const bool present = it != map.end();
        EXPECT_EQ(present, i % 2 == 1) << "i=" << i;
        if (present) {
            EXPECT_EQ(it->second, valueOf(i)) << "i=" << i;
        }
    }
}

TEST_F(RobinHoodUnorderedMapTest, InsertUnchecked_OnlyHighBitsDiffer) {
    RobinHoodUnorderedMap<int, int, TestPolicy<int, HighBitsOnlyHash>> map;
    for (int i = 0; i < 500; ++i) {
        map.insertUnchecked(kv(i));
    }
    EXPECT_EQ(map.size(), 500u);
    for (int i = 0; i < 500; ++i) {
        auto it = map.find(i);
        ASSERT_NE(it, map.end()) << "missing " << i;
        EXPECT_EQ(it->second, valueOf(i));
    }
}

TEST_F(RobinHoodUnorderedMapTest, InsertUnchecked_OnlyLowBitsDiffer) {
    RobinHoodUnorderedMap<int, int, TestPolicy<int, LowBitsOnlyHash>> map;
    for (int i = 0; i < 500; ++i) {
        map.insertUnchecked(kv(i));
    }
    EXPECT_EQ(map.size(), 500u);
    for (int i = 0; i < 500; ++i) {
        auto it = map.find(i);
        ASSERT_NE(it, map.end()) << "missing " << i;
        EXPECT_EQ(it->second, valueOf(i));
    }
}

// ---------------------------------------------------------------------
// insertUnchecked: value category / type requirements
// ---------------------------------------------------------------------

TEST_F(RobinHoodUnorderedMapTest, InsertUnchecked_CopyOnlyElement) {
    RobinHoodUnorderedMap<TestStructCopyable, int, TestPolicy<TestStructCopyable>> map;

    for (int i = 0; i < 200; ++i) {
        std::pair<TestStructCopyable, int> v{TestStructCopyable{i}, valueOf(i)};
        map.insertUnchecked(v);
    }

    EXPECT_EQ(map.size(), 200u);
    for (int i = 0; i < 200; ++i) {
        auto it = map.find(TestStructCopyable{i});
        ASSERT_NE(it, map.end());
        EXPECT_EQ(it->second, valueOf(i));
    }
}

TEST_F(RobinHoodUnorderedMapTest, InsertUnchecked_MoveOnlyElement) {
    RobinHoodUnorderedMap<TestStructMovable, int, TestPolicy<TestStructMovable>> map;

    for (int i = 0; i < 200; ++i) {
        map.insertUnchecked(std::pair<TestStructMovable, int>{TestStructMovable{i}, valueOf(i)});
    }

    EXPECT_EQ(map.size(), 200u);
    for (int i = 0; i < 200; ++i) {
        auto it = map.find(TestStructMovable{i});
        ASSERT_NE(it, map.end());
        EXPECT_EQ(it->first.data, i);
        EXPECT_EQ(it->second, valueOf(i));
    }
}

TEST_F(RobinHoodUnorderedMapTest, InsertUnchecked_RvalueIsMovedFrom) {
    RobinHoodUnorderedMap<std::string, std::string, TestPolicy<std::string, StdStringHash>> map;

    const std::string longKey = "a key long enough to avoid any small string optimisation";
    const std::string longValue = "a value long enough to avoid any small string optimisation";

    std::pair<std::string, std::string> entry{longKey, longValue};
    map.insertUnchecked(std::move(entry));

    auto it = map.find(longKey);
    ASSERT_NE(it, map.end());
    EXPECT_EQ(it->second, longValue);
    EXPECT_TRUE(entry.first.empty()) << "heap-allocated key should have been moved from";
    EXPECT_TRUE(entry.second.empty()) << "heap-allocated value should have been moved from";
}

// ---------------------------------------------------------------------
// insertUnchecked: lifetime management
// ---------------------------------------------------------------------

TEST_F(RobinHoodUnorderedMapTest, InsertUnchecked_Lifetime_NoLeaksOrDoubleDestroyThroughGrowth) {
    Tracked::live = 0;
    {
        RobinHoodUnorderedMap<Tracked, int, TestPolicy<Tracked>> map;
        for (int i = 0; i < 500; ++i) {
            map.insertUnchecked(std::pair<Tracked, int>{Tracked{i}, valueOf(i)});
        }
        EXPECT_EQ(Tracked::live, 500);
    }
    EXPECT_EQ(Tracked::live, 0);
}

TEST_F(RobinHoodUnorderedMapTest, InsertUnchecked_Lifetime_EraseDestroysElement) {
    Tracked::live = 0;
    {
        RobinHoodUnorderedMap<Tracked, int, TestPolicy<Tracked>> map;
        for (int i = 0; i < 100; ++i) {
            map.insertUnchecked(std::pair<Tracked, int>{Tracked{i}, valueOf(i)});
        }
        for (int i = 0; i < 100; i += 2) {
            map.erase(map.find(Tracked{i}));
        }
        EXPECT_EQ(Tracked::live, 50);
    }
    EXPECT_EQ(Tracked::live, 0);
}

TEST_F(RobinHoodUnorderedMapTest, InsertUnchecked_Lifetime_ClearDestroysElements) {
    Tracked::live = 0;
    {
        RobinHoodUnorderedMap<Tracked, int, TestPolicy<Tracked>> map;
        for (int i = 0; i < 100; ++i) {
            map.insertUnchecked(std::pair<Tracked, int>{Tracked{i}, valueOf(i)});
        }
        map.clear();
        EXPECT_EQ(Tracked::live, 0);

        map.insertUnchecked(std::pair<Tracked, int>{Tracked{1}, 1});
        EXPECT_EQ(Tracked::live, 1);
    }
    EXPECT_EQ(Tracked::live, 0);
}

// ---------------------------------------------------------------------
// insertUnchecked: container copy / move
// ---------------------------------------------------------------------

TEST_F(RobinHoodUnorderedMapTest, InsertUnchecked_CopyConstructionPreservesElements) {
    using Map = RobinHoodUnorderedMap<int, int>;
    if constexpr (std::is_copy_constructible_v<Map>) {
        Map a;
        for (int i = 0; i < 100; ++i) {
            a.insertUnchecked(kv(i));
        }

        Map b(a);
        EXPECT_EQ(b.size(), 100u);
        EXPECT_EQ(collectPairsSorted(a), collectPairsSorted(b));

        // Copy stays usable with unchecked inserts of new keys
        b.insertUnchecked(kv(1000));
        ASSERT_NE(b.find(1000), b.end());
        EXPECT_EQ(b.find(1000)->second, valueOf(1000));
        EXPECT_EQ(a.find(1000), a.end());
    } else {
        GTEST_SKIP() << "RobinHoodUnorderedMap is not copy constructible";
    }
}

} // namespace