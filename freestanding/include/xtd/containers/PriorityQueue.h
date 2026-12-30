#pragma once
#include "xtd/StdHeaders.h"
#include "xtd/containers/BinaryHeap.h"

namespace xtd::containers {
    // Thin adapter: exposes only the queue interface. The comparator decides what "top" means
    // (default BinaryHeap comparator is "more", i.e. max-first, like std::priority_queue).
    template<typename T, typename Heap = BinaryHeap<T>>
    class PriorityQueue {
        static_assert(std::is_same_v<T, typename Heap::ValueType>, "PriorityQueue value type must match heap value type");

    public:
        using ValueType = T;
        using HeapType = Heap;
        using SizeType = typename Heap::SizeType;

    private:
        Heap _heap;

    public:
        constexpr PriorityQueue() requires std::default_initializable<Heap> = default;
        constexpr explicit PriorityQueue(Heap&& heap) : _heap(std::move(heap)) {}
        constexpr PriorityQueue(std::initializer_list<ValueType> data) : _heap(data) {}

        template<typename... Args>
        constexpr void push(Args&&... args) { _heap.push(std::forward<Args>(args)...); }

        // Removes and returns the best element.
        constexpr ValueType pop() {
            XTD_DEBUG_VERIFY(!empty(), "pop on empty PriorityQueue");
            return _heap.pop();
        }

        // Best element, read-only: mutating it in place would break the heap invariant.
        constexpr const ValueType& top() const {
            XTD_DEBUG_VERIFY(!empty(), "top on empty PriorityQueue");
            return std::as_const(_heap).front();
        }

        constexpr bool empty() const noexcept { return _heap.empty(); }
        constexpr SizeType size() const noexcept { return _heap.size(); }
        constexpr SizeType capacity() const noexcept { return _heap.capacity(); }

        constexpr void reserve(SizeType n) { _heap.reserve(n); }
        constexpr void shrinkToFit() { _heap.shrinkToFit(); }
        constexpr void clear() { _heap.clear(); }
        constexpr void swap(PriorityQueue& other) { _heap.swap(other._heap); }

        // Escape hatch for update/erase by node, policy access, etc.
        constexpr const Heap& heap() const noexcept { return _heap; }
        constexpr Heap& heap() noexcept { return _heap; }
    };
}