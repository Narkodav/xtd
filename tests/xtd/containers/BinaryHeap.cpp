#include <gtest/gtest.h>

#include <algorithm>
#include <functional>
#include <random>
#include <set>
#include <vector>

#include "xtd/containers/BinaryHeap.h"
#include "xtd/containers/Traits.h"

using namespace xtd::containers;

namespace {

// ---------------------------------------------------------------------------
// Heap flavours. Comparator convention: cmp(a, b) == true  =>  a is closer to the root.
// std::less => min-heap, std::greater => max-heap.
// ---------------------------------------------------------------------------
template<typename T, typename C>
using HeapWith = BinaryHeap<T, BinaryHeapPolicy<C, xtd::allocators::AllocatorDefault, GrowthPowerOfTwo>>;

using MinHeap = HeapWith<int, std::less<int>>;
using MaxHeap = HeapWith<int, std::greater<int>>;

// ---------------------------------------------------------------------------
// Helpers
// ---------------------------------------------------------------------------

// Heap property: no child is better than its parent.
template<typename H, typename Cmp>
bool isHeap(const H& h, Cmp cmp) {
    for (size_t i = 1; i < h.size(); ++i)
        if (cmp(h[i], h[(i - 1) / 2])) return false;
    return true;
}

template<typename H>
std::vector<int> drain(H& h) {
    std::vector<int> out;
    while (!h.empty()) out.push_back(h.pop());
    return out;
}

std::vector<int> randomInts(size_t n, unsigned seed, int mod = 1000) {
    std::mt19937 rng(seed);
    std::vector<int> v(n);
    for (auto& x : v) x = static_cast<int>(rng() % mod);
    return v;
}

std::vector<int> sortedAsc(std::vector<int> v) { std::sort(v.begin(), v.end()); return v; }
std::vector<int> sortedDesc(std::vector<int> v) { std::sort(v.begin(), v.end(), std::greater<int>()); return v; }

// Counts live instances, to catch leaks / double destruction / missing constructs.
struct Tracked {
    static inline int live = 0;
    int v;
    Tracked(int x = 0) : v(x) { ++live; }
    Tracked(const Tracked& o) : v(o.v) { ++live; }
    Tracked(Tracked&& o) noexcept : v(o.v) { ++live; }
    Tracked& operator=(const Tracked&) = default;
    Tracked& operator=(Tracked&&) noexcept = default;
    ~Tracked() { --live; }
    bool operator<(const Tracked& o) const { return v < o.v; }
    bool operator>(const Tracked& o) const { return v > o.v; }
};

// Comparator with state, to check that copies carry it over.
struct FlagCmp {
    bool reversed = false;
    bool operator()(int a, int b) const { return reversed ? a > b : a < b; }
};

class BinaryHeapTest : public ::testing::Test {
protected:
    void SetUp() override { Tracked::live = 0; }
    void TearDown() override { EXPECT_EQ(Tracked::live, 0) << "Tracked objects leaked or double destroyed"; }
};

// ---------------------------------------------------------------------------
// Construction
// ---------------------------------------------------------------------------

TEST_F(BinaryHeapTest, DefaultConstructedIsEmpty) {
    MinHeap h;
    EXPECT_TRUE(h.empty());
    EXPECT_EQ(h.size(), 0u);
}

TEST_F(BinaryHeapTest, EmptyInitializerList) {
    // Regression: heapify on an empty range must not touch any element.
    MinHeap h{};
    MinHeap h2(MinHeap::Policy{}, {});
    EXPECT_TRUE(h2.empty());
}

TEST_F(BinaryHeapTest, InitializerListIsHeapified) {
    MinHeap h{9, 4, 7, 1, 8, 2, 6, 3, 5};
    EXPECT_EQ(h.size(), 9u);
    EXPECT_TRUE(isHeap(h, std::less<int>()));
    EXPECT_EQ(*h.top(), 1);
}

TEST_F(BinaryHeapTest, SingleElement) {
    MinHeap h{42};
    EXPECT_EQ(*h.top(), 42);
    EXPECT_EQ(h.pop(), 42);
    EXPECT_TRUE(h.empty());
}

// ---------------------------------------------------------------------------
// Push / pop ordering
// ---------------------------------------------------------------------------

TEST_F(BinaryHeapTest, MinHeapPopsAscending) {
    MinHeap h;
    for (int x : {5, 3, 8, 1, 9, 2, 7}) h.push(x);
    EXPECT_EQ(drain(h), (std::vector<int>{1, 2, 3, 5, 7, 8, 9}));
}

TEST_F(BinaryHeapTest, MaxHeapPopsDescending) {
    MaxHeap h;
    for (int x : {5, 3, 8, 1, 9, 2, 7}) h.push(x);
    EXPECT_EQ(drain(h), (std::vector<int>{9, 8, 7, 5, 3, 2, 1}));
}

TEST_F(BinaryHeapTest, DefaultPolicyBehavesAsMaxFirst) {
    // The default comparator is DefaultMoreComparator; adjust if you intend otherwise.
    BinaryHeap<int> h;
    for (int x : {2, 9, 4}) h.push(x);
    EXPECT_EQ(h.pop(), 9);
}

TEST_F(BinaryHeapTest, InvariantHoldsAfterEveryPushAndPop) {
    MinHeap h;
    for (int x : randomInts(300, 1)) {
        h.push(x);
        ASSERT_TRUE(isHeap(h, std::less<int>()));
    }
    while (!h.empty()) {
        h.pop();
        ASSERT_TRUE(isHeap(h, std::less<int>()));
    }
}

TEST_F(BinaryHeapTest, TopMatchesNextPop) {
    MinHeap h{5, 2, 8, 1};
    while (!h.empty()) {
        int t = *h.top();
        EXPECT_EQ(h.pop(), t);
    }
}

TEST_F(BinaryHeapTest, Duplicates) {
    MinHeap h{3, 1, 3, 1, 2, 2, 3};
    EXPECT_EQ(drain(h), (std::vector<int>{1, 1, 2, 2, 3, 3, 3}));
}

TEST_F(BinaryHeapTest, AlreadySortedAndReverseSortedInput) {
    MinHeap asc, desc;
    for (int i = 0; i < 200; ++i) { asc.push(i); desc.push(199 - i); }
    std::vector<int> expected(200);
    for (int i = 0; i < 200; ++i) expected[i] = i;
    EXPECT_EQ(drain(asc), expected);
    EXPECT_EQ(drain(desc), expected);
}

TEST_F(BinaryHeapTest, RandomizedAgainstSortReference) {
    for (unsigned seed = 0; seed < 20; ++seed) {
        auto data = randomInts(500, seed, 100);  // small range => many duplicates
        MinHeap mn;
        MaxHeap mx;
        for (int x : data) { mn.push(x); mx.push(x); }
        EXPECT_EQ(drain(mn), sortedAsc(data)) << "seed " << seed;
        EXPECT_EQ(drain(mx), sortedDesc(data)) << "seed " << seed;
    }
}

TEST_F(BinaryHeapTest, InterleavedPushPop) {
    MinHeap h;
    std::multiset<int> ref;
    std::mt19937 rng(7);
    for (int i = 0; i < 2000; ++i) {
        if (ref.empty() || rng() % 3 != 0) {
            int x = static_cast<int>(rng() % 500);
            h.push(x);
            ref.insert(x);
        } else {
            ASSERT_EQ(h.pop(), *ref.begin());
            ref.erase(ref.begin());
        }
        ASSERT_EQ(h.size(), ref.size());
    }
}

// ---------------------------------------------------------------------------
// Growth / capacity
// ---------------------------------------------------------------------------

TEST_F(BinaryHeapTest, GrowsPastInitialCapacityPreservingContents) {
    MinHeap h;
    auto data = randomInts(1000, 3);
    for (size_t i = 0; i < data.size(); ++i) {
        h.push(data[i]);
        ASSERT_GE(h.capacity(), h.size());
    }
    EXPECT_EQ(drain(h), sortedAsc(data));
}

TEST_F(BinaryHeapTest, PushWhenFullPlacesNewElementCorrectly) {
    // Pushing the new global best at exactly the moment of reallocation.
    MinHeap h;
    h.reserve(4);
    for (int x : {10, 20, 30, 40}) h.push(x);
    ASSERT_EQ(h.size(), h.capacity());
    h.push(1);
    EXPECT_EQ(*h.top(), 1);
    EXPECT_TRUE(isHeap(h, std::less<int>()));
}

TEST_F(BinaryHeapTest, ReserveKeepsContents) {
    MinHeap h{5, 3, 9, 1};
    h.reserve(64);
    EXPECT_GE(h.capacity(), 64u);
    EXPECT_EQ(h.size(), 4u);
    EXPECT_EQ(drain(h), (std::vector<int>{1, 3, 5, 9}));
}

TEST_F(BinaryHeapTest, ShrinkToFitKeepsContents) {
    MinHeap h;
    for (int i = 0; i < 100; ++i) h.push(100 - i);
    for (int i = 0; i < 60; ++i) h.pop();
    h.shrinkToFit();
    EXPECT_EQ(h.capacity(), h.size());
    EXPECT_TRUE(isHeap(h, std::less<int>()));
    std::vector<int> dat; dat.reserve(40);
    for(int i = 61; i < 101; ++i) dat.push_back(i);
    EXPECT_EQ(drain(h), dat);
}

TEST_F(BinaryHeapTest, ClearEmptiesButIsReusable) {
    MinHeap h{3, 2, 1};
    auto cap = h.capacity();
    h.clear();
    EXPECT_TRUE(h.empty());
    EXPECT_EQ(h.capacity(), cap);
    h.push(5);
    h.push(4);
    EXPECT_EQ(h.pop(), 4);
}

// ---------------------------------------------------------------------------
// heapify
// ---------------------------------------------------------------------------

TEST_F(BinaryHeapTest, HeapifyRestoresInvariantAfterRawWrites) {
    MinHeap h;
    for (int i = 0; i < 100; ++i) h.push(i);
    auto scrambled = randomInts(100, 11);
    std::copy(scrambled.begin(), scrambled.end(), h.data());  // bypasses invariant
    h.heapify();
    EXPECT_TRUE(isHeap(h, std::less<int>()));
    EXPECT_EQ(drain(h), sortedAsc(scrambled));
}

TEST_F(BinaryHeapTest, HeapifyOnEmptyAndSingle) {
    MinHeap e;
    e.heapify();
    EXPECT_TRUE(e.empty());

    MinHeap s{7};
    s.heapify();
    EXPECT_EQ(*s.top(), 7);
}

TEST_F(BinaryHeapTest, HeapifyAllSizesUpTo64) {
    for (size_t n = 0; n <= 64; ++n) {
        auto data = randomInts(n, static_cast<unsigned>(n));
        MinHeap h;
        for (size_t i = 0; i < n; ++i) h.push(0);
        // GCC can throw out of bounds access errors here because heap can be zero instantiated
        if(n > 0) std::copy(data.begin(), data.end(), h.data());
        h.heapify();
        ASSERT_TRUE(isHeap(h, std::less<int>())) << "n = " << n;
    }
}

// ---------------------------------------------------------------------------
// update / erase
// ---------------------------------------------------------------------------

TEST_F(BinaryHeapTest, UpdateAtEveryIndexBothDirections) {
    auto base = randomInts(40, 5, 100);
    for (int newVal : {-1, 50, 1000}) {  // better than all, middle, worse than all
        for (size_t idx = 0; idx < base.size(); ++idx) {
            MinHeap h;
            for (int x : base) h.push(x);

            int old = h[idx];
            auto expected = base;
            expected.erase(std::find(expected.begin(), expected.end(), old));
            expected.push_back(newVal);

            h.update(h.data() + idx, newVal);
            ASSERT_TRUE(isHeap(h, std::less<int>())) << "idx " << idx << " newVal " << newVal;
            ASSERT_EQ(drain(h), sortedAsc(expected)) << "idx " << idx << " newVal " << newVal;
        }
    }
}

TEST_F(BinaryHeapTest, UpdateRoot) {
    MinHeap h{1, 5, 3, 7, 9};
    h.update(h.data(), 100);
    EXPECT_EQ(*h.top(), 3);
    EXPECT_TRUE(isHeap(h, std::less<int>()));
}

TEST_F(BinaryHeapTest, EraseAtEveryIndex) {
    auto base = randomInts(50, 9, 100);
    for (size_t idx = 0; idx < base.size(); ++idx) {
        MinHeap h;
        for (int x : base) h.push(x);

        int victim = h[idx];
        auto expected = base;
        expected.erase(std::find(expected.begin(), expected.end(), victim));

        h.erase(h.data() + idx);
        ASSERT_EQ(h.size(), base.size() - 1);
        ASSERT_TRUE(isHeap(h, std::less<int>())) << "idx " << idx;
        ASSERT_EQ(drain(h), sortedAsc(expected)) << "idx " << idx;
    }
}

TEST_F(BinaryHeapTest, EraseLastAndOnlyElement) {
    MinHeap h{1, 2, 3};
    h.erase(h.data() + h.size() - 1);
    EXPECT_EQ(h.size(), 2u);
    EXPECT_TRUE(isHeap(h, std::less<int>()));

    MinHeap one{5};
    one.erase(one.data());
    EXPECT_TRUE(one.empty());
}

// The erase moved-in element can need to go UP, not just down. Build a case for it.
TEST_F(BinaryHeapTest, EraseRequiringSiftUp) {
    //         1            |
    //       /   \          |
    //     50     2         |
    //    /  \   / \        |
    //  60   70 3   4     erase 60 => last element (4) moves to its slot, must go up past 50
    MinHeap h;
    for (int i = 0; i < 7; ++i) h.push(0);
    int shape[] = {1, 50, 2, 60, 70, 3, 4};
    std::copy(std::begin(shape), std::end(shape), h.data());
    ASSERT_TRUE(isHeap(h, std::less<int>()));

    h.erase(h.data() + 3);
    EXPECT_TRUE(isHeap(h, std::less<int>()));
    EXPECT_EQ(drain(h), (std::vector<int>{1, 2, 3, 4, 50, 70}));
}

// ---------------------------------------------------------------------------
// Copy / move / swap
// ---------------------------------------------------------------------------

TEST_F(BinaryHeapTest, CopyConstructorIsIndependent) {
    MinHeap a{5, 1, 3};
    MinHeap b(a);
    b.push(0);
    EXPECT_EQ(a.size(), 3u);
    EXPECT_EQ(b.size(), 4u);
    EXPECT_EQ(drain(a), (std::vector<int>{1, 3, 5}));
    EXPECT_EQ(drain(b), (std::vector<int>{0, 1, 3, 5}));
}

TEST_F(BinaryHeapTest, CopyAssignment) {
    MinHeap a{5, 1, 3};
    MinHeap b{9, 8};
    b = a;
    EXPECT_EQ(drain(b), (std::vector<int>{1, 3, 5}));
    EXPECT_EQ(a.size(), 3u);

    MinHeap big;
    for (int i = 0; i < 100; ++i) big.push(i);
    MinHeap small{1};
    small = big;  // forces reallocation path
    EXPECT_EQ(small.size(), 100u);
    EXPECT_TRUE(isHeap(small, std::less<int>()));
}

TEST_F(BinaryHeapTest, SelfCopyAssignment) {
    MinHeap a{3, 1, 2};
    auto& ref = a;
    a = ref;
    EXPECT_EQ(drain(a), (std::vector<int>{1, 2, 3}));
}

TEST_F(BinaryHeapTest, MoveConstructorLeavesSourceUsable) {
    MinHeap a{5, 1, 3};
    MinHeap b(std::move(a));
    EXPECT_EQ(drain(b), (std::vector<int>{1, 3, 5}));
    EXPECT_TRUE(a.empty());
    a.push(7);  // moved-from heap must still be valid
    EXPECT_EQ(a.pop(), 7);
}

TEST_F(BinaryHeapTest, MoveAssignment) {
    MinHeap a{5, 1, 3};
    MinHeap b{9};
    b = std::move(a);
    EXPECT_EQ(drain(b), (std::vector<int>{1, 3, 5}));
    EXPECT_TRUE(a.empty());
    a.push(2);
    EXPECT_EQ(a.pop(), 2);
}

TEST_F(BinaryHeapTest, SelfMoveAssignment) {
    MinHeap a{3, 1, 2};
    auto& ref = a;
    a = std::move(ref);
    EXPECT_EQ(a.size(), 3u);
    EXPECT_EQ(drain(a), (std::vector<int>{1, 2, 3}));
}

TEST_F(BinaryHeapTest, Swap) {
    MinHeap a{3, 1, 2};
    MinHeap b{10, 20};
    a.swap(b);
    EXPECT_EQ(drain(a), (std::vector<int>{10, 20}));
    EXPECT_EQ(drain(b), (std::vector<int>{1, 2, 3}));
}

// This is not a requirement, stateful policy members are only copied on construction, copy assignment policy is only mutated on move
// TEST_F(BinaryHeapTest, CopyPreservesStatefulComparator) {
//     using H = HeapWith<int, FlagCmp>;
//     H a(H::Policy{{}, {}, FlagCmp{true}}, {1, 5, 3});  // reversed => max-first
//     ASSERT_EQ(a.pop(), 5);
//     a.push(9);

//     H b(a);
//     EXPECT_EQ(b.pop(), 9);
//     EXPECT_EQ(b.pop(), 3);

//     H c(H::Policy{{}, {}, FlagCmp{false}});
//     c = a;
//     c.push(100);
//     EXPECT_EQ(c.pop(), 100);
// }

// ---------------------------------------------------------------------------
// Object lifetime
// ---------------------------------------------------------------------------

using TrackedMin = HeapWith<Tracked, std::less<Tracked>>;

TEST_F(BinaryHeapTest, LifetimePushPopBalanced) {
    {
        TrackedMin h;
        for (int x : randomInts(200, 2)) h.push(x);
        EXPECT_EQ(Tracked::live, 200);
        for (int i = 0; i < 100; ++i) h.pop();
        EXPECT_EQ(Tracked::live, 100);
    }
    EXPECT_EQ(Tracked::live, 0);
}

TEST_F(BinaryHeapTest, LifetimeAcrossReallocation) {
    TrackedMin h;
    for (int i = 0; i < 129; ++i) {
        h.push(i);
        ASSERT_EQ(Tracked::live, static_cast<int>(h.size()));
    }
    h.reserve(1000);  // regression: reserveMore used to leak the old buffer
    EXPECT_EQ(Tracked::live, 129);
    h.shrinkToFit();
    EXPECT_EQ(Tracked::live, 129);
}

TEST_F(BinaryHeapTest, LifetimeEraseUpdateClear) {
    TrackedMin h;
    for (int i = 0; i < 20; ++i) h.push(i);
    h.erase(h.data() + 5);
    EXPECT_EQ(Tracked::live, 19);
    h.erase(h.data() + h.size() - 1);
    EXPECT_EQ(Tracked::live, 18);
    h.update(h.data() + 2, Tracked(1000));
    EXPECT_EQ(Tracked::live, 18);
    h.clear();
    EXPECT_EQ(Tracked::live, 0);
}

TEST_F(BinaryHeapTest, LifetimeCopyMoveAssign) {
    {
        TrackedMin a;
        for (int i = 0; i < 10; ++i) a.push(i);
        TrackedMin b(a);
        EXPECT_EQ(Tracked::live, 20);
        TrackedMin c(std::move(b));
        EXPECT_EQ(Tracked::live, 20);
        TrackedMin d;
        d = a;
        EXPECT_EQ(Tracked::live, 30);
        d = std::move(c);
        EXPECT_EQ(Tracked::live, 20);
    }
    EXPECT_EQ(Tracked::live, 0);
}

TEST_F(BinaryHeapTest, LifetimeInitializerListAndHeapify) {
    {
        TrackedMin h{Tracked(3), Tracked(1), Tracked(2)};
        EXPECT_EQ(Tracked::live, 3);
        EXPECT_EQ(h.pop().v, 1);
        EXPECT_EQ(Tracked::live, 2);
    }
    EXPECT_EQ(Tracked::live, 0);
}

}  // namespace