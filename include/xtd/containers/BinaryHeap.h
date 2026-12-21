#pragma once
#include "xtd/StdHeaders.h"

#include "xtd/allocators/NewAllocators.h"
#include "xtd/containers/Traits.h"
#include "xtd/containers/Span.h"
#include "xtd/containers/Traits.h"
#include "xtd/memory/Lifetime.h"

namespace xtd::containers {
    template<typename C, xtd::allocators::AllocatorT A = xtd::allocators::AllocatorNew, GrowthStrategyT G = GrowthPowerOfTwo>
    struct BinaryHeapPolicy {
        using Compare = C;
        using Alloc = A;
        using Growth = G;
    };

    template<typename P>
    concept BinaryHeapPolicyT = requires() {
        typename P::Compare;
        typename P::Alloc;
        typename P::Growth;
    };

    template<typename T, BinaryHeapPolicyT P = BinaryHeapPolicy<DefaultMoreComparator<T>, xtd::allocators::AllocatorNew, GrowthPowerOfTwo>> 
    class BinaryHeap : public SpanFunctionsFull<BinaryHeap<T, P>, T, size_t, T*, const T*, ContiguousContainerTag> {
    public:
        using ValueType = T;
        using SizeType = size_t;
        using PointerType = ValueType*;
        using ConstPointerType = const ValueType*;
        using PolicyType = P;
        
        using ComparatorType = typename PolicyType::Compare;
        using AllocatorType = typename PolicyType::Alloc;
        using GrowthType = typename PolicyType::Growth;

        using IteratorType = PointerType;
        using ConstIteratorType = ConstPointerType;
    
        using Self = BinaryHeap<ValueType, PolicyType>;
        using Base = SpanFunctionsFull<Self, ValueType, SizeType, IteratorType, ConstIteratorType>;

        using Node = PointerType;
        using ConstNode = ConstPointerType;

        struct Policy {
            XTD_NO_UNIQUE_ADDRESS ComparatorType cmp;
            XTD_NO_UNIQUE_ADDRESS AllocatorType alloc;
            XTD_NO_UNIQUE_ADDRESS GrowthType growth;
        };

    private:
        XTD_NO_UNIQUE_ADDRESS Policy _policy;
        PointerType _begin;
        PointerType _end;
        PointerType _cap;

    public:
        constexpr BinaryHeap() requires(std::is_default_constructible_v<Policy>) : _policy(Policy()) {
            init(alloc(0), 0, 0);
        }

        constexpr explicit BinaryHeap(Policy&& policy) : _policy(std::move(policy)) {
            init(alloc(0), 0, 0);
        }

        constexpr BinaryHeap(std::initializer_list<ValueType> data) requires(std::is_default_constructible_v<Policy>) : _policy(Policy()) {
            init(alloc(data.size()), data.size(), data.size());
            auto i = 0;
            for(auto it = _begin; it < _end; ++it, ++i) xtd::memory::constructAt(it, data.begin()[i]);
            heapify();
        }

        constexpr explicit BinaryHeap(Policy&& policy, std::initializer_list<ValueType> data) : _policy(std::move(policy)) {
            init(alloc(data.size()), data.size(), data.size());
            auto i = 0;
            for(auto it = _begin; it < _end; ++it, ++i) xtd::memory::constructAt(it, data.begin()[i]);
            heapify();
        }

        constexpr BinaryHeap(const BinaryHeap& other) requires (std::is_copy_constructible_v<ValueType>)
        : _policy({policyTypeCopyConstruction<ComparatorType>(other._policy.cmp),
            policyTypeCopyConstruction<AllocatorType>(other._policy.alloc),
            policyTypeCopyConstruction<GrowthType>(other._policy.growth)}) {
            auto size = other.size();
            init(alloc(size), size, size);
            copyFrom(other.data(), other.size());
        }

        template<ArrayContainerType Other>
        constexpr BinaryHeap(const Other& other) requires (std::is_copy_constructible_v<ValueType>)
        : _policy({policyTypeCopyConstruction<ComparatorType>(other._policy.cmp),
            policyTypeCopyConstruction<AllocatorType>(other._policy.alloc),
            policyTypeCopyConstruction<GrowthType>(other._policy.growth)}) {
            auto size = other.size();
            init(alloc(size), size, size);
            copyFrom(other.data(), other.size());
            heapify();
        }

        // The moved from allocator must have valid state
        constexpr BinaryHeap(BinaryHeap&& other) requires (std::move_constructible<Policy>) : _policy(std::move(other._policy)) {
            _begin = std::exchange(other._begin, other.alloc(0));
            _end = std::exchange(other._end, other._begin);
            _cap = std::exchange(other._cap, other._begin);
        }

        constexpr BinaryHeap& operator=(const BinaryHeap& other) requires (std::is_copy_constructible_v<ValueType>) {
            if(this == &other) return *this;
            copyContainer(other);
            heapify();
            return *this;
        }

        template<ArrayContainerType Other> requires (std::is_copy_constructible_v<ValueType>)
        constexpr BinaryHeap& operator=(const Other& other) {
            copyContainer(other);
            heapify();
            return *this;
        }

        // The moved from allocator must have valid state
        constexpr BinaryHeap& operator=(BinaryHeap&& other) requires (std::is_move_assignable_v<Policy>) {
            if(this == &other) return *this;

            clearData();
            dealloc();

            _policy = std::move(other._policy);

            _begin = std::exchange(other._begin, other.alloc(0));
            _end = std::exchange(other._end, other._begin);
            _cap = std::exchange(other._cap, other._begin);

            return *this;
        }

        constexpr ~BinaryHeap() {
            clearData();
            dealloc();
        }

        constexpr inline ValueType& operator[](SizeType i) { return const_cast<ValueType&>(std::as_const(*this)[i]); }
        constexpr inline const ValueType& operator[](SizeType i) const {
            XTD_DEBUG_VERIFY(_begin + i < _end, "out of bounds access to BinaryHeap data");
            return _begin[i];
        }

        constexpr inline ValueType& at(SizeType i) { return const_cast<ValueType&>(std::as_const(*this).at(i)); }
        constexpr inline const ValueType& at(SizeType i) const {
            XTD_DEBUG_REQUIRE(_begin + i < _end, "out of bounds access to BinaryHeap data", std::out_of_range);
            return _begin[i];
        }

        constexpr inline IteratorType begin() { return IteratorType(_begin); }
        constexpr inline IteratorType end() { return IteratorType(_end); }
        constexpr inline ConstIteratorType begin() const { return ConstIteratorType(_begin); }
        constexpr inline ConstIteratorType end() const { return ConstIteratorType(_end); }
        constexpr inline ConstIteratorType cbegin() const { return begin(); }
        constexpr inline ConstIteratorType cend() const { return end(); }
        
        constexpr inline SizeType size() const { return _end - _begin; }
        constexpr inline SizeType capacity() const { return _cap - _begin; }
        constexpr inline PointerType data() { return _begin; }
        constexpr inline ConstPointerType data() const { return _begin; }
        constexpr inline bool empty() const { return _end == _begin; }

        constexpr ValueType& back() { return _end[-1]; }
        constexpr const ValueType& back() const { return _end[-1]; }

        constexpr ValueType& front() { return _begin[0]; }
        constexpr const ValueType& front() const { return _begin[0]; }

        constexpr Policy& policy() { return _policy; }
        constexpr const Policy& policy() const { return _policy; }

        template<typename... Args>
        constexpr void push(Args&&... args) {
            if(_end >= _cap) {
                ValueType val(std::forward<Args>(args)...);
                auto s = size();
                auto newCap = growSize(s, s + 1);
                auto newBegin = migrate(newCap);
                dealloc();
                _begin = newBegin;
                _end = _begin + s;
                _cap = _begin + newCap;
                xtd::memory::moveOrCopyTo(_end, val);
            }
            else xtd::memory::constructAt(_end, std::forward<Args>(args)...);
            siftUp(_end++);
        }

        constexpr ValueType pop() {
            ValueType top(std::move(*root()));
            --_end;
            if (_end != root()) {
                xtd::memory::destroyAt(root());
                xtd::memory::moveOrCopyTo(root(), *_end);
                siftDown(root());
            }
            xtd::memory::destroyAt(_end);
            return top;
        }

        constexpr ConstNode top() const noexcept { return root(); }

        // O(n) bottom-up build over data already sitting in [_begin, _end)
        constexpr void heapify() {
            for (SizeType i = size() >> 1; i-- > 0; ) siftDown(_begin + i);
        }

        // Replace/remove at arbitrary node (needed for decrease-key etc.).
        // Caller must already know the node; heaps can't search.
        constexpr void update(Node n, ValueType v) {
            xtd::memory::destroyAt(n);
            xtd::memory::moveOrCopyTo(n, v);
            if (n != root() && _policy.cmp(*n, *parent(n))) siftUp(n);
            else siftDown(n);
        }

        constexpr void erase(Node n) {
            --_end;
            if (n != _end) {
                xtd::memory::destroyAt(n);
                xtd::memory::moveOrCopyTo(n, *_end);
                xtd::memory::destroyAt(_end);
                if (n != root() && _policy.cmp(*n, *parent(n))) siftUp(n);
                else siftDown(n);
            } else {
                xtd::memory::destroyAt(_end);
            }
        }

        constexpr void swap(BinaryHeap& other) {
            xtd::utility::swap(_policy, other._policy);
            xtd::utility::swap(_begin, other._begin);
            xtd::utility::swap(_end, other._end);
            xtd::utility::swap(_cap, other._cap);
        }

        constexpr void reserve(SizeType newCap) {
            if(newCap == capacity()) return;
            if(newCap < size()) shrinkToFit();
            else reserveMore(newCap);
        }

        constexpr void shrinkToFit() { 
            auto s = size();
            auto newBegin = migrate(s);
            dealloc();
            _begin = newBegin;
            _cap = _end = _begin + s;
        }

        constexpr void reserveMore(SizeType newCap) {
            auto s = size();
            auto newBegin = migrate(newCap);
            dealloc();
            _begin = newBegin;
            _cap = _begin + newCap;
            _end = _begin + s;
        }

        constexpr void clear() {
            clearData();
            _end = _begin;
        }

    private:
        // Move node up until its parent is not worse than it.
        // "Hole" technique: lift the value out once, shift parents down, drop it in at the end.
        // That's 1 move per level instead of the 3 moves of a swap.
        constexpr void siftUp(Node n) {
            ValueType v(std::move(*n));
            while (n != root()) {
                Node p = parent(n);
                if (!_policy.cmp(v, *p)) break;
                xtd::memory::destroyAt(n);
                xtd::memory::moveOrCopyTo(n, *p);
                n = p;
            }
            xtd::memory::destroyAt(n);
            xtd::memory::moveOrCopyTo(n, v);
        }
        
        // Move node down, always promoting the better child, until neither child beats it.
        constexpr void siftDown(Node n) {
            ValueType v = std::move(*n);
            const size_t s = size();
            // Use indices to avoid UB
            size_t i = n - _begin;
            for (;;) {
                i = childL(i);
                if (i >= s) break;                       // no children: leaf
                Node best = _begin + i;
                Node r = siblingR(best);
                if(r < _end && _policy.cmp(*r, *best)) {
                    best = r;
                    ++i;
                }
                if (!_policy.cmp(*best, v)) break;          // heap property holds
                xtd::memory::destroyAt(n);
                xtd::memory::moveOrCopyTo(n, *best);
                n = best;
            }
            xtd::memory::destroyAt(n);
            xtd::memory::moveOrCopyTo(n, v);
        }

        constexpr inline PointerType alloc(SizeType size) {
            return _policy.alloc.template allocate<ValueType>(size, alignof(ValueType));
        }
        constexpr inline void dealloc() {
            return _policy.alloc.template deallocate<ValueType>(_begin, capacity(), alignof(ValueType));
        }
        constexpr inline SizeType growSize(SizeType current, SizeType req) {
            while(current < req) current = _policy.growth.grow(current);
            return current;
        }
        constexpr inline PointerType migrate(SizeType cap) {
            PointerType newBegin = alloc(cap);
            PointerType itNew = newBegin;
            PointerType it = _begin;
            for(; it < _end; ++it, ++itNew) {
                xtd::memory::moveOrCopyTo(itNew, *it);
                xtd::memory::destroyAt(it);
            }
            return newBegin;
        }

        constexpr inline void init(PointerType ptr, SizeType size, SizeType cap) {
            _begin = ptr;
            _end = _begin + size;
            _cap = _begin + cap;
        }

        constexpr inline void clearData() {
            for(auto* it = _begin; it < _end; ++it) { xtd::memory::destroyAt(it); }
        }

        constexpr inline void copyFrom(ConstPointerType src, size_t size) {
            for(PointerType it = _begin; it < _begin + size; ++it, ++src) xtd::memory::copyTo(it, *src);
        }

        template<typename Other>
        constexpr void copyContainer(const Other& other) {
            auto size = other.size();
            clearData();
            if(size > capacity()) {
                auto cap = growSize(capacity(), size);
                dealloc();
                _begin = alloc(cap);
                _cap = _begin + cap;
            }
            copyFrom(other.data(), size);
            _end = _begin + size;
        }

        inline constexpr Node root() noexcept { return _begin; }
        inline constexpr ConstNode root() const noexcept { return _begin; }

        inline constexpr Node parent(Node n) noexcept { return const_cast<Node>(std::as_const(*this).parent(const_cast<ConstNode>(n))); }
        inline constexpr Node childL(Node n) noexcept { return const_cast<Node>(std::as_const(*this).childL(const_cast<ConstNode>(n))); }
        inline constexpr Node childR(Node n) noexcept { return const_cast<Node>(std::as_const(*this).childR(const_cast<ConstNode>(n))); }
        inline constexpr Node siblingL(Node n) noexcept { return const_cast<Node>(std::as_const(*this).siblingL(const_cast<ConstNode>(n))); }
        inline constexpr Node siblingR(Node n) noexcept { return const_cast<Node>(std::as_const(*this).siblingR(const_cast<ConstNode>(n))); }

        inline constexpr ConstNode parent(ConstNode n) noexcept { return std::as_const(*this).parent(n); }
        inline constexpr ConstNode childL(ConstNode n) noexcept { return std::as_const(*this).childL(n); }
        inline constexpr ConstNode childR(ConstNode n) noexcept { return std::as_const(*this).childR(n); }
        inline constexpr ConstNode siblingL(ConstNode n) noexcept { return std::as_const(*this).siblingL(n); }
        inline constexpr ConstNode siblingR(ConstNode n) noexcept { return std::as_const(*this).siblingR(n); }

        inline constexpr ConstNode parent(ConstNode n) const noexcept { return _begin + parent(n - _begin); }
        inline constexpr ConstNode childL(ConstNode n) const noexcept { return _begin + childL(n - _begin); }
        inline constexpr ConstNode childR(ConstNode n) const noexcept { return _begin + childR(n - _begin); }
        inline constexpr ConstNode siblingL(ConstNode n) const noexcept { return n - 1; }
        inline constexpr ConstNode siblingR(ConstNode n) const noexcept { return n + 1; }

        static inline constexpr SizeType parent(SizeType n) noexcept { return ((n - 1) >> 1); }
        static inline constexpr SizeType childL(SizeType n) noexcept { return (n << 1) + 1; }
        static inline constexpr SizeType childR(SizeType n) noexcept { return (n << 1) + 2; }
        static inline constexpr SizeType siblingL(SizeType n) noexcept { return n - 1; }
        static inline constexpr SizeType siblingR(SizeType n) noexcept { return n + 1; }
    };
}