#include <gtest/gtest.h>

#include "xtd/containers/Deque.h"

#include <algorithm>
#include <cstddef>
#include <deque>
#include <memory>
#include <random>
#include <string>
#include <type_traits>
#include <unordered_set>
#include <utility>
#include <vector>

using xtd::containers::Deque;

namespace {

// ---------------------------------------------------------------- helpers

// Counts live instances so leaks / double destruction show up as a nonzero balance.
struct Tracked {
    static inline int alive = 0;
    int value;
    Tracked(int v = 0) : value(v) { ++alive; }
    Tracked(const Tracked& o) : value(o.value) { ++alive; }
    Tracked(Tracked&& o) noexcept : value(o.value) { o.value = -999; ++alive; }
    Tracked& operator=(const Tracked&) = default;
    Tracked& operator=(Tracked&& o) noexcept { value = o.value; o.value = -999; return *this; }
    ~Tracked() { --alive; }
};

[[maybe_unused]] inline int val(int x) { return x; }
[[maybe_unused]] inline int val(const Tracked& t) { return t.value; }

template<typename D>
void expectSame(const D& d, const std::deque<int>& ref) {
    ASSERT_EQ(d.size(), ref.size());
    ASSERT_EQ(d.empty(), ref.empty());
    for(size_t i = 0; i < ref.size(); ++i) {
        ASSERT_EQ(val(d[i]), ref[i]) << "at index " << i;
    }
    if(!ref.empty()) {
        ASSERT_EQ(val(d.front()), ref.front());
        ASSERT_EQ(val(d.back()), ref.back());
    }
}

// Builds a deque whose begin is not block aligned and which contains elements on both sides of 0.
template<typename D>
std::deque<int> fillMixed(D& d, int n) {
    std::deque<int> ref;
    for(int i = 0; i < n; ++i) {
        d.pushBack(i);
        ref.push_back(i);
        if(i % 3 == 0) {
            d.pushFront(-i - 1);
            ref.push_front(-i - 1);
        }
    }
    for(int i = 0; i < n / 4; ++i) {
        d.popFront();
        ref.pop_front();
    }
    return ref;
}

// ------------------------------------------------- typed tests (block size)

template<typename N>
class DequeTyped : public ::testing::Test {
public:
    static constexpr size_t B = N::value;
    using D = Deque<int, B>;
};

using BlockSizes = ::testing::Types<std::integral_constant<size_t, 1>,
                                    std::integral_constant<size_t, 2>,
                                    std::integral_constant<size_t, 16>,
                                    std::integral_constant<size_t, 64>>;
TYPED_TEST_SUITE(DequeTyped, BlockSizes);

TYPED_TEST(DequeTyped, DefaultConstructedIsEmpty) {
    typename TestFixture::D d;
    EXPECT_TRUE(d.empty());
    EXPECT_EQ(d.size(), 0u);
}

TYPED_TEST(DequeTyped, PushBackKeepsOrder) {
    using D = typename TestFixture::D;
    constexpr size_t B = TestFixture::B;
    D d;
    std::deque<int> ref;
    for(size_t i = 0; i < B * 5 + 3; ++i) {
        d.pushBack(int(i));
        ref.push_back(int(i));
        expectSame(d, ref);
    }
}

TYPED_TEST(DequeTyped, PushFrontReversesOrder) {
    using D = typename TestFixture::D;
    constexpr size_t B = TestFixture::B;
    D d;
    std::deque<int> ref;
    for(size_t i = 0; i < B * 5 + 3; ++i) {
        d.pushFront(int(i));
        ref.push_front(int(i));
        expectSame(d, ref);
    }
}

TYPED_TEST(DequeTyped, AlternatingPushes) {
    using D = typename TestFixture::D;
    constexpr size_t B = TestFixture::B;
    D d;
    std::deque<int> ref;
    for(size_t i = 0; i < B * 8; ++i) {
        if(i & 1) { d.pushFront(int(i)); ref.push_front(int(i)); }
        else      { d.pushBack(int(i));  ref.push_back(int(i)); }
    }
    expectSame(d, ref);
}

TYPED_TEST(DequeTyped, PopFromBothEnds) {
    using D = typename TestFixture::D;
    constexpr size_t B = TestFixture::B;
    D d;
    std::deque<int> ref;
    for(size_t i = 0; i < B * 4 + 1; ++i) { d.pushBack(int(i)); ref.push_back(int(i)); }
    bool front = true;
    while(!ref.empty()) {
        if(front) { d.popFront(); ref.pop_front(); }
        else      { d.popBack();  ref.pop_back(); }
        front = !front;
        expectSame(d, ref);
    }
}

TYPED_TEST(DequeTyped, OperatorIndexIsMutable) {
    using D = typename TestFixture::D;
    constexpr size_t B = TestFixture::B;
    D d;
    for(size_t i = 0; i < B * 3; ++i) d.pushBack(0);
    for(size_t i = 0; i < d.size(); ++i) d[i] = int(i) * 2;
    for(size_t i = 0; i < d.size(); ++i) EXPECT_EQ(d[i], int(i) * 2);
    d.front() = -1;
    d.back() = -2;
    EXPECT_EQ(d[0], -1);
    EXPECT_EQ(d[d.size() - 1], -2);
}

// Drain the deque so that begin/end sit at every possible offset, then push again.
// This exercises the "empty but begin is mid-block / on a block boundary" states.
TYPED_TEST(DequeTyped, ReuseAfterDrainAtEveryOffset) {
    using D = typename TestFixture::D;
    constexpr size_t B = TestFixture::B;
    const std::vector<size_t> counts = {1, B, B + 1, 2 * B, 3 * B + 1};

    for(size_t off = 0; off <= 3 * B; ++off) {
        for(int variant = 0; variant < 2; ++variant) {
            D d;
            std::deque<int> ref;
            for(size_t i = 0; i < off; ++i) variant ? d.pushFront(int(i)) : d.pushBack(int(i));
            for(size_t i = 0; i < off; ++i) variant ? d.popBack() : d.popFront();
            ASSERT_TRUE(d.empty()) << "off=" << off;

            for(size_t n : counts) {
                for(int dir = 0; dir < 2; ++dir) {
                    for(size_t i = 0; i < n; ++i) {
                        if(dir) { d.pushFront(int(i)); ref.push_front(int(i)); }
                        else    { d.pushBack(int(i));  ref.push_back(int(i)); }
                    }
                    expectSame(d, ref);
                    if(::testing::Test::HasFatalFailure()) return;
                    // drain completely, leaves begin at a new offset for the next round
                    while(!ref.empty()) { d.popFront(); ref.pop_front(); }
                    ASSERT_TRUE(d.empty());
                }
            }
        }
    }
}

// Push one, pop one, repeat. Must never grow the slot ring.
TYPED_TEST(DequeTyped, SingleElementChurnDoesNotGrow) {
    using D = typename TestFixture::D;
    constexpr size_t B = TestFixture::B;
    for(int pattern = 0; pattern < 4; ++pattern) {
        D d;
        d.pushBack(0); // establish the initial allocation
        d.popBack();
        const size_t cap0 = d.capacity();
        for(int i = 0; i < 2000; ++i) {
            switch(pattern) {
                case 0: d.pushBack(i);  d.popBack();  break;
                case 1: d.pushBack(i);  d.popFront(); break;
                case 2: d.pushFront(i); d.popFront(); break;
                case 3: d.pushFront(i); d.popBack();  break;
            }
            ASSERT_LE(d.capacity(), std::max<size_t>(cap0, 4 * B)) << "pattern " << pattern << " iter " << i;
            ASSERT_TRUE(d.empty());
        }
    }
}

// Steady state queue with a few elements, the ring must settle on a fixed capacity.
TYPED_TEST(DequeTyped, QueueSteadyStateDoesNotGrowUnbounded) {
    using D = typename TestFixture::D;
    constexpr size_t B = TestFixture::B;
    D d;
    std::deque<int> ref;
    for(int i = 0; i < 3; ++i) { d.pushBack(i); ref.push_back(i); }
    for(int i = 3; i < 100000; ++i) {
        d.pushBack(i);  ref.push_back(i);
        d.popFront();   ref.pop_front();
        ASSERT_LE(d.capacity(), 16 * B) << "iter " << i;
    }
    expectSame(d, ref);
}

TYPED_TEST(DequeTyped, ReferencesSurviveGrowth) {
    using D = typename TestFixture::D;
    D d;
    std::vector<std::pair<const int*, int>> refs;
    for(int i = 0; i < 3000; ++i) {
        if(i & 1) { d.pushBack(i);  refs.emplace_back(&d.back(), i); }
        else      { d.pushFront(i); refs.emplace_back(&d.front(), i); }
    }
    std::unordered_set<const int*> live;
    for(size_t i = 0; i < d.size(); ++i) live.insert(&d[i]);
    ASSERT_EQ(live.size(), d.size()); // all addresses distinct
    for(auto& [p, v] : refs) {
        EXPECT_TRUE(live.count(p)) << "element " << v << " moved";
        EXPECT_EQ(*p, v);
    }
}

TYPED_TEST(DequeTyped, ReserveGuaranteesNoReallocation) {
    using D = typename TestFixture::D;
    constexpr size_t B = TestFixture::B;
    const std::vector<size_t> sizes = {0, 1, B - 1, B, B + 1, 2 * B, 3 * B + 1, 100, 1000};

    for(size_t off = 0; off <= B; ++off) {
        for(size_t n : sizes) {
            for(int dir = 0; dir < 3; ++dir) { // back, front, mixed
                D d;
                for(size_t i = 0; i < off; ++i) d.pushBack(0);
                for(size_t i = 0; i < off; ++i) d.popFront();

                d.reserve(n);
                ASSERT_GE(d.capacityGuaranteed(), n) << "off=" << off << " n=" << n;
                const size_t cap0 = d.capacity();
                for(size_t i = 0; i < n; ++i) {
                    bool front = dir == 1 || (dir == 2 && (i & 1));
                    front ? d.pushFront(int(i)) : d.pushBack(int(i));
                }
                ASSERT_EQ(d.size(), n);
                EXPECT_EQ(d.capacity(), cap0) << "reallocated, off=" << off << " n=" << n << " dir=" << dir;
            }
        }
    }
}

TYPED_TEST(DequeTyped, ReserveNeverShrinksAndIsIdempotent) {
    using D = typename TestFixture::D;
    constexpr size_t B = TestFixture::B;
    D d;
    d.reserve(10 * B);
    const size_t cap = d.capacity();
    d.reserve(1);
    EXPECT_EQ(d.capacity(), cap);
    d.reserve(10 * B);
    EXPECT_EQ(d.capacity(), cap);
    EXPECT_GE(d.capacityGuaranteed(), 10 * B);
}

TYPED_TEST(DequeTyped, ReservePreservesContents) {
    using D = typename TestFixture::D;
    D d;
    auto ref = fillMixed(d, 100);
    d.reserve(5000);
    expectSame(d, ref);
    d.pushBack(7); ref.push_back(7);
    d.pushFront(8); ref.push_front(8);
    expectSame(d, ref);
}

// capacityFront() must equal the size at which a pushFront actually reallocates.
TYPED_TEST(DequeTyped, CapacityFrontMatchesActualGrowth) {
    using D = typename TestFixture::D;
    constexpr size_t B = TestFixture::B;
    for(size_t pushed = 1; pushed <= 3 * B + 2; ++pushed) {
        for(size_t popped = 0; popped < pushed; ++popped) {
            D d;
            for(size_t i = 0; i < pushed; ++i) d.pushBack(int(i));
            for(size_t i = 0; i < popped; ++i) d.popFront();

            const size_t expected = d.capacityFront();
            const size_t cap0 = d.capacity();
            size_t before = 0;
            while(d.capacity() == cap0) {
                before = d.size();
                ASSERT_LE(before, cap0) << "size exceeded capacity without growing";
                d.pushFront(0);
            }
            EXPECT_EQ(before, expected) << "pushed=" << pushed << " popped=" << popped;
        }
    }
}

TYPED_TEST(DequeTyped, CapacityBackMatchesActualGrowth) {
    using D = typename TestFixture::D;
    constexpr size_t B = TestFixture::B;
    for(size_t pushed = 1; pushed <= 3 * B + 2; ++pushed) {
        for(size_t popped = 0; popped < pushed; ++popped) {
            D d;
            for(size_t i = 0; i < pushed; ++i) d.pushBack(int(i));
            for(size_t i = 0; i < popped; ++i) d.popFront();

            const size_t expected = d.capacityBack();
            const size_t cap0 = d.capacity();
            size_t before = 0;
            while(d.capacity() == cap0) {
                before = d.size();
                ASSERT_LE(before, cap0) << "size exceeded capacity without growing";
                d.pushBack(0);
            }
            EXPECT_EQ(before, expected) << "pushed=" << pushed << " popped=" << popped;
        }
    }
}

TYPED_TEST(DequeTyped, GuaranteedCapacityIsLowerBound) {
    using D = typename TestFixture::D;
    constexpr size_t B = TestFixture::B;
    for(size_t pushed = 1; pushed <= 4 * B; ++pushed) {
        for(size_t popped = 0; popped < pushed; ++popped) {
            D d;
            for(size_t i = 0; i < pushed; ++i) d.pushBack(int(i));
            for(size_t i = 0; i < popped; ++i) d.popFront();
            EXPECT_LE(d.capacityGuaranteed(), d.capacityFront());
            EXPECT_LE(d.capacityGuaranteed(), d.capacityBack());
            EXPECT_LE(d.capacityFront(), d.capacity());
            EXPECT_LE(d.capacityBack(), d.capacity());
        }
    }
}

TYPED_TEST(DequeTyped, ClearThenReuse) {
    using D = typename TestFixture::D;
    D d;
    fillMixed(d, 200);
    d.clear();
    EXPECT_TRUE(d.empty());
    EXPECT_EQ(d.size(), 0u);
    std::deque<int> ref;
    for(int i = 0; i < 100; ++i) { d.pushBack(i); ref.push_back(i); d.pushFront(-i); ref.push_front(-i); }
    expectSame(d, ref);
    d.clear();
    d.clear(); // clearing an empty deque is fine
    EXPECT_TRUE(d.empty());
}

TYPED_TEST(DequeTyped, CopyConstructedMatchesAndIsIndependent) {
    using D = typename TestFixture::D;
    D a;
    auto ref = fillMixed(a, 150);
    D b(a);
    expectSame(b, ref);
    a[0] = 123456;
    a.pushBack(1);
    a.pushFront(2);
    expectSame(b, ref);
    b.pushBack(9); ref.push_back(9);
    expectSame(b, ref);
}

TYPED_TEST(DequeTyped, CopyOfEmptyIsEmptyAndUsable) {
    using D = typename TestFixture::D;
    D a;
    D b(a);
    EXPECT_TRUE(b.empty());
    b.pushBack(1);
    b.pushFront(0);
    EXPECT_EQ(b.size(), 2u);

    D c;
    c.pushBack(1);
    c.popBack();
    D e(c);
    EXPECT_TRUE(e.empty());
}

TYPED_TEST(DequeTyped, RandomOpsMatchStdDeque) {
    using D = typename TestFixture::D;
    constexpr size_t B = TestFixture::B;
    std::mt19937 rng(12345u + unsigned(B));
    D d;
    std::deque<int> ref;
    int next = 0;

    for(int step = 0; step < 30000; ++step) {
        const bool growing = (step / 2000) % 2 == 0;
        const unsigned pushChance = growing ? 70 : 30;

        if(rng() % 3000 == 0) {
            d.clear(); ref.clear();
        } else if(rng() % 700 == 0) {
            d.reserve(rng() % 300);
        } else if(rng() % 100 < pushChance || ref.empty()) {
            if(rng() & 1) { d.pushBack(next);  ref.push_back(next); }
            else          { d.pushFront(next); ref.push_front(next); }
            ++next;
        } else {
            if(rng() & 1) { d.popBack();  ref.pop_back(); }
            else          { d.popFront(); ref.pop_front(); }
        }

        ASSERT_EQ(d.size(), ref.size()) << "step " << step;
        if(!ref.empty()) {
            ASSERT_EQ(d.front(), ref.front()) << "step " << step;
            ASSERT_EQ(d.back(), ref.back()) << "step " << step;
        }
        if(step % 64 == 0) {
            expectSame(d, ref);
            if(::testing::Test::HasFatalFailure()) return;
        }
    }
    expectSame(d, ref);
}

// ------------------------------------------- lifetime / ownership (non typed)

class DequeLifetime : public ::testing::Test {
protected:
    void SetUp() override { ASSERT_EQ(Tracked::alive, 0); }
    void TearDown() override { EXPECT_EQ(Tracked::alive, 0) << "leaked or double destroyed elements"; }
};

using TD = Deque<Tracked, 4>;

TEST_F(DequeLifetime, DestructorDestroysAllElements) {
    {
        TD d;
        fillMixed(d, 50);
        EXPECT_GT(Tracked::alive, 0);
    }
    EXPECT_EQ(Tracked::alive, 0);
}

TEST_F(DequeLifetime, EmptyDequeDestructsCleanly) {
    { TD d; }
    {
        TD d;
        d.pushBack(1);
        d.popBack();
    }
    {
        TD d;
        for(int i = 0; i < 3; ++i) d.pushBack(i);
        for(int i = 0; i < 3; ++i) d.popFront(); // empty, begin mid block
    }
    {
        TD d;
        for(int i = 0; i < 3; ++i) d.pushFront(i);
        for(int i = 0; i < 3; ++i) d.popBack(); // empty, begin mid block (front side)
    }
}

TEST_F(DequeLifetime, PopsDestroyElements) {
    TD d;
    for(int i = 0; i < 20; ++i) d.pushBack(i);
    EXPECT_EQ(Tracked::alive, 20);
    d.popBack();
    d.popFront();
    EXPECT_EQ(Tracked::alive, 18);
}

TEST_F(DequeLifetime, ClearDestroysElements) {
    TD d;
    fillMixed(d, 40);
    d.clear();
    EXPECT_EQ(Tracked::alive, 0);
    EXPECT_TRUE(d.empty());
}

TEST_F(DequeLifetime, CopyConstructorDuplicatesElements) {
    TD a;
    auto ref = fillMixed(a, 40);
    const int before = Tracked::alive;
    {
        TD b(a);
        EXPECT_EQ(Tracked::alive, before * 2);
        expectSame(b, ref);
    }
    EXPECT_EQ(Tracked::alive, before);
}

TEST_F(DequeLifetime, CopyAssignment) {
    TD a, b;
    auto refA = fillMixed(a, 40);
    fillMixed(b, 10);
    b = a;
    expectSame(b, refA);
    EXPECT_EQ(Tracked::alive, int(refA.size()) * 2);

    // assign from empty
    TD empty;
    b = empty;
    EXPECT_TRUE(b.empty());
    EXPECT_EQ(Tracked::alive, int(refA.size()));

    // assign smaller over bigger and bigger over smaller
    TD small;
    small.pushBack(1);
    a = small;
    EXPECT_EQ(a.size(), 1u);
    b = a;
    EXPECT_EQ(b.size(), 1u);
}

TEST_F(DequeLifetime, SelfCopyAssignmentIsNoOp) {
    TD a;
    auto ref = fillMixed(a, 30);
    TD& alias = a;
    a = alias;
    expectSame(a, ref);
}

TEST_F(DequeLifetime, MoveConstructorStealsAndLeavesSourceUsable) {
    TD a;
    auto ref = fillMixed(a, 40);
    const int before = Tracked::alive;
    TD b(std::move(a));
    EXPECT_EQ(Tracked::alive, before); // nothing copied or destroyed
    expectSame(b, ref);

    EXPECT_TRUE(a.empty());
    EXPECT_EQ(a.size(), 0u);
    a.pushBack(5);
    a.pushFront(4);
    EXPECT_EQ(a.size(), 2u);
    EXPECT_EQ(a.front().value, 4);
    EXPECT_EQ(a.back().value, 5);
}

TEST_F(DequeLifetime, MoveAssignmentReplacesAndLeavesSourceUsable) {
    TD a, b;
    auto ref = fillMixed(a, 40);
    fillMixed(b, 25);
    b = std::move(a);
    expectSame(b, ref);
    EXPECT_EQ(Tracked::alive, int(ref.size())); // b's old elements are gone
    EXPECT_TRUE(a.empty());
    a.pushBack(1);
    EXPECT_EQ(a.size(), 1u);
}

TEST_F(DequeLifetime, MovedFromCanBeDestroyedWithoutUse) {
    TD a;
    fillMixed(a, 10);
    TD b(std::move(a));
}

TEST_F(DequeLifetime, MoveSelfAssignmentIsNoOp) {
    TD a;
    auto ref = fillMixed(a, 20);
    TD& alias = a;
    a = std::move(alias);
    expectSame(a, ref);
}

TEST(DequeTypes, MoveOnlyElements) {
    Deque<std::unique_ptr<int>, 4> d;
    for(int i = 0; i < 30; ++i) {
        d.pushBack(std::make_unique<int>(i));
        d.pushFront(std::make_unique<int>(-i));
    }
    EXPECT_EQ(d.size(), 60u);
    EXPECT_EQ(*d.front(), -29);
    EXPECT_EQ(*d.back(), 29);
    d.popFront();
    d.popBack();

    auto moved = std::move(d);
    EXPECT_EQ(moved.size(), 58u);
    EXPECT_EQ(*moved.front(), -28);
}

TEST(DequeTypes, EmplaceConstructsInPlace) {
    Deque<std::pair<int, std::string>, 4> d;
    d.pushBack(1, "one");
    d.pushFront(0, "zero");
    EXPECT_EQ(d.front().second, "zero");
    EXPECT_EQ(d.back().second, "one");
}

TEST(DequeTypes, Strings) {
    Deque<std::string, 4> d;
    std::deque<std::string> ref;
    for(int i = 0; i < 100; ++i) {
        std::string s = "a rather long string that defeats SSO #" + std::to_string(i);
        if(i & 1) { d.pushBack(s);  ref.push_back(s); }
        else      { d.pushFront(s); ref.push_front(s); }
    }
    ASSERT_EQ(d.size(), ref.size());
    for(size_t i = 0; i < ref.size(); ++i) EXPECT_EQ(d[i], ref[i]);

    Deque<std::string, 4> copy(d);
    for(size_t i = 0; i < ref.size(); ++i) EXPECT_EQ(copy[i], ref[i]);
}

TEST(DequeTypes, AllocatorAccessor) {
    Deque<int> d;
    auto& a = d.allocator();
    const auto& ca = std::as_const(d).allocator();
    EXPECT_EQ(&a, &ca);
}

} // namespace