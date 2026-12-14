#pragma once
#include "xtd/allocators/NewAllocators.h"
#include "xtd/allocators/Traits.h"
#include "xtd/debug/Checks.h"
#include "xtd/containers/Traits.h"
#include "xtd/memory/Lifetime.h"
#include "xtd/Macros.h"
#include "xtd/utility/Functions.h"

#include <concepts>
#include <cstddef>
#include <type_traits>
#include <utility>

namespace xtd::containers {
    template<xtd::allocators::AllocatorT A>
    struct DequePolicy {
        using Alloc = A;
    };

    template<typename A>
    concept DequePolicyT = requires() {
        typename A::Alloc;
    };

    // A deque built as a ring buffer of fixed size blocks.
    //
    //  - `_data` is a ring of block pointers ("slots"), its length `_cap` is always a power of 2 (or 0 when
    //    nothing has been allocated yet, which is also the state of a moved from Deque).
    //  - Every block holds `_blockCap` elements (a power of 2).
    //  - `_begin` and `_end` are *absolute* element indices that are allowed to wrap around size_t.
    //    For any absolute index `i`:
    //        slot  = (i >> _blockPow) & (_cap - 1)
    //        index = i & (_blockCap - 1)
    //    Because _cap and _blockCap are powers of 2 this stays consistent when the indices wrap, so
    //    pushFront on an empty Deque (which decrements _begin below 0) just works.
    //  - Only the blocks that are touched by [_begin, _end) are allocated, all other slots are nullptr.
    //    A block is allocated when an element is pushed into it for the first time and freed as soon as
    //    the last element in it is popped.
    //  - Growing only reallocates and remaps the slot ring, the blocks (and therefore the elements)
    //    never move, so references/pointers to elements stay valid across growth.
    template<typename T, size_t blockCap = 16, typename P = DequePolicy<xtd::allocators::AllocatorNew>>
    class Deque {
    public:
        static constexpr size_t _initialCap = 2; // initial number of block slots
        static constexpr size_t _blockCap = blockCap;
        static constexpr size_t _blockPow = xtd::utility::log2(_blockCap);

        static_assert((_blockCap & (_blockCap - 1)) == 0 && _blockCap != 0, "blockCap must be a power of 2");

        using ValueType = T;
        using SizeType = size_t;
        using PointerType = ValueType*;
        using ConstPointerType = const ValueType*;
        using PolicyType = P;

        using AllocatorType = typename PolicyType::Alloc;

        using Self = Deque<ValueType, _blockCap, PolicyType>;

        struct Policy {
            XTD_NO_UNIQUE_ADDRESS AllocatorType alloc;
        };

    private:
        XTD_NO_UNIQUE_ADDRESS Policy _policy;
        PointerType* _data;       // ring of block pointers
        SizeType _cap;            // number of slots in _data, power of 2 (or 0)
        SizeType _begin;          // absolute index of the first element
        SizeType _end;            // absolute index one past the last element

    public:
        Deque() requires(std::is_default_constructible_v<Policy>) : _policy(Policy()),
            _data(allocSlots(_initialCap)), _cap(_initialCap), _begin(0), _end(0) {}
        explicit Deque(Policy&& policy) : _policy(std::move(policy)),
            _data(allocSlots(_initialCap)), _cap(_initialCap), _begin(0), _end(0) {}

        Deque(const Deque& other) requires (std::is_copy_constructible_v<ValueType>)
            : _policy({policyTypeCopyConstruction<AllocatorType>(other._policy.alloc)}) {
            if(other.empty()) {
                _cap = _initialCap;
                _data = allocSlots(_initialCap);
                _begin = 0; _end = 0;
                return;
            }
            _cap = xtd::utility::alignNextPowerOf2(other.blockCount());
            _data = allocSlots(_cap);
            copyFrom(other._data, other._begin, other._end, other._cap);
        }

        // The moved from Deque is left empty and holds no allocation (it stays usable)
        // The moved from allocator must stay valid
        Deque(Deque&& other) noexcept requires (std::move_constructible<Policy>) :
            _policy(std::move(other._policy)),
            _data(std::exchange(other._data, other.allocSlots(_initialCap))),
            _cap(std::exchange(other._cap, _initialCap)),
            _begin(std::exchange(other._begin, 0)),
            _end(std::exchange(other._end, 0)) {}
            

        Deque& operator=(const Deque& other) requires (std::is_copy_constructible_v<ValueType>) {
            if(this == &other) return *this;
            _policy = {policyTypeCopyConstruction<AllocatorType>(other._policy.alloc)};
            clearData();
            if(other.empty()) {
                _begin = 0; _end = 0;
                return *this;
            }
            if(_cap < other.blockCount()) {
                deallocSlots(_data, _cap);
                _cap = xtd::utility::alignNextPowerOf2(other.blockCount());
                _data = allocSlots(_cap);
            }
            copyFrom(other._data, other._begin, other._end, other._cap);
            return *this;
        }

        // The moved from allocator must stay valid
        Deque& operator=(Deque&& other) noexcept requires (std::is_move_assignable_v<Policy>) {
            if(this == &other) return *this;

            clearData();
            deallocSlots(_data, _cap);

            _policy = std::move(other._policy);

            _data = std::exchange(other._data, other.allocSlots(_initialCap));
            _cap = std::exchange(other._cap, _initialCap);
            _begin = std::exchange(other._begin, 0);
            _end = std::exchange(other._end, 0);

            return *this;
        }

        ~Deque() {
            clearData();
            deallocSlots(_data, _cap);
        }

        inline ValueType& operator[](SizeType i) { return const_cast<ValueType&>(std::as_const(*this)[i]); }
        inline const ValueType& operator[](SizeType i) const {
            XTD_DEBUG_VERIFY(i < size(), "out of bounds access to Deque data");
            return *ptrAt(_begin + i);
        }

        inline SizeType size() const { return _end - _begin; }
        inline bool empty() const { return _end == _begin; }

        // Capacity assuming the data is perfectly aligned to fill all slots
        inline SizeType capacity() const { return _cap * _blockCap; }

        // Capacities assuming we keep growing in either direction until reallocation
        // These are different from the ideal capacity because back and front cannot occupy the same slot after wrap around
        inline SizeType capacityFront() const { return capacity() - (_blockCap - blockIndex(_end - 1) - 1); }
        inline SizeType capacityBack() const { return capacity() - blockIndex(_begin); }

        // Smallest size for which a push in either direction is guaranteed not to
        // reallocate. This is a lower bound, not a limit: size() may legitimately
        // exceed it, in which case a push may or may not reallocate depending on
        // direction and block alignment. See capacityFront()/capacityBack().
        inline SizeType capacityGuaranteed() const { return capacity() - _blockCap; }

        ValueType& back() { return const_cast<ValueType&>(std::as_const(*this).back()); }
        const ValueType& back() const {
            XTD_DEBUG_VERIFY(!empty(), "call to Deque::back with zero size");
            return *ptrAt(_end - 1);
        }

        ValueType& front() { return const_cast<ValueType&>(std::as_const(*this).front()); }
        const ValueType& front() const {
            XTD_DEBUG_VERIFY(!empty(), "call to Deque::front with zero size");
            return *ptrAt(_begin);
        }

        AllocatorType& allocator() { return _policy.alloc; }
        const AllocatorType& allocator() const { return _policy.alloc; }

        template<typename... Args>
        void pushBack(Args&&... args) {
            auto slot = slotIndex(_end);
            auto block = blockIndex(_end);
            //Allocate new block
            if(block == 0) {
                if(size() >= capacityBack()) {
                    grow(_cap * 2);
                    slot = slotIndex(_end); // Recalculate slot because growing realigns
                }
                allocBlock(slot);
            }
            xtd::memory::constructAt(_data[slot] + block, std::forward<Args>(args)...);
            ++_end;
        }

        template<typename... Args>
        void pushFront(Args&&... args) {
            auto slot = slotIndex(_begin - 1);
            auto block = blockIndex(_begin - 1);
            //Allocate new block
            if(block == _blockCap - 1) {
                if(size() >= capacityFront()) {
                    grow(_cap * 2);
                    slot = slotIndex(_begin - 1); // Recalculate slot because growing realigns
                }
                allocBlock(slot);
            }
            xtd::memory::constructAt(_data[slot] + block, std::forward<Args>(args)...);
            --_begin;
        }

        // Push without growing the slot ring, used when the caller can guarantee the addition will fit (see reserve)
        // A new block may still be allocated. Element addresses are never invalidated by any push anyway.
        template<typename... Args>
        void pushBackUnchecked(Args&&... args) {
            auto slot = slotIndex(_end);
            auto block = blockIndex(_end);
            //Allocate new block
            if(block == 0) {
                XTD_DEBUG_VERIFY(size() < capacityBack(), "Call to Deque::pushBackUnchecked with no capacity to spare");
                allocBlock(slot);
            }
            xtd::memory::constructAt(_data[slot] + block, std::forward<Args>(args)...);
            ++_end;
        }

        template<typename... Args>
        void pushFrontUnchecked(Args&&... args) {
            auto slot = slotIndex(_begin - 1);
            auto block = blockIndex(_begin - 1);
            //Allocate new block
            if(block == _blockCap - 1) {
                XTD_DEBUG_VERIFY(size() < capacityFront(), "Call to Deque::pushFrontUnchecked with no capacity to spare");
                allocBlock(slot);
            }
            xtd::memory::constructAt(_data[slot] + block, std::forward<Args>(args)...);
            --_begin;
        }

        void popBack() {
            XTD_DEBUG_VERIFY(size() > 0, "Call to Deque::popBack with no elements to pop");
            auto slot = slotIndex(_end - 1);
            auto block = blockIndex(_end - 1);
            xtd::memory::destroyAt(_data[slot] + block);
            if(block == 0) deallocBlock(slot);
            --_end;
        }

        void popFront() {
            XTD_DEBUG_VERIFY(size() > 0, "Call to Deque::popFront with no elements to pop");
            auto slot = slotIndex(_begin);
            auto block = blockIndex(_begin);
            xtd::memory::destroyAt(_data[slot] + block);
            if(block == _blockCap - 1) deallocBlock(slot);
            ++_begin;
        }

        void reserve(SizeType newCap) {
            XTD_DEBUG_VERIFY(newCap < (std::numeric_limits<SizeType>::max() >> _blockPow),
                "Passing absurd capacities is not covered by the warranty");
            auto slots = ((newCap + _blockCap - 1) >> _blockPow) + 1;
            if(slots <= _cap) return;
            grow(xtd::utility::alignNextPowerOf2(slots));
        }

        void clear() { clearData(); }

        inline SizeType blockCount() const {   // blocks touched by [_begin,_end), also 1 for "empty but mid-block"
            return (blockIndex(_begin) + size() + _blockCap - 1) >> _blockPow;
        }

    private:
        void copyFrom(PointerType* src, SizeType srcBegin, SizeType srcEnd, SizeType srcCap) {
            auto srcSize = srcEnd - srcBegin;
            auto it = srcBegin;
            auto slot = 0;
            for(; it != srcEnd; ++slot) {
                allocBlock(slot);
                for(size_t block = 0; block < _blockCap && it != srcEnd; ++it, ++block) {
                    auto srcSlot = slotIndexStatic(it, srcCap);
                    auto srcBlock = blockIndex(it);
                    xtd::memory::copyTo(_data[slot] + block, src[srcSlot][srcBlock]);
                }
            }
            _begin = 0;
            _end = srcSize;
        }

        void clearData() {
            auto begin = blockIndex(_begin);
            auto slot = slotIndex(_begin);

            if(empty()) {
                if(begin != 0) deallocBlock(slot);
                _begin = 0; _end = 0;
                return;
            }

            auto end = blockIndex(_end - 1) + 1;

            for(; slot != slotIndex(_end - 1); slot = (slot + 1) & (_cap - 1)) {
                for(auto block = begin; block < _blockCap; ++block) {
                    xtd::memory::destroyAt(_data[slot] + block);
                }
                deallocBlock(slot);
                begin = 0;
            }
            for(auto block = begin; block < end; ++block) {
                xtd::memory::destroyAt(_data[slot] + block);
            }
            deallocBlock(slot);
            _begin = 0; _end = 0;
        }

        void grow(SizeType newCap) {
            auto newSlots = allocSlots(newCap);
            auto slots = blockCount();
            auto s = size();
            SizeType begin = slotIndex(_begin);
            for(SizeType i = 0; i < slots; ++i) {
                newSlots[i] = _data[(begin + i) & (_cap - 1)];
            }
            deallocSlots(_data, _cap);
            _begin = blockIndex(_begin);
            _end = _begin + s;
            _cap = newCap;
            _data = newSlots;
        }

        inline PointerType* allocSlots(SizeType size) {
            return reinterpret_cast<PointerType*>(_policy.alloc.allocate(size * sizeof(PointerType), alignof(PointerType)));
        }
        inline void deallocSlots(PointerType* slots, SizeType size) {
            _policy.alloc.deallocate(slots, size * sizeof(PointerType), alignof(PointerType));
        }

        // ---- blocks ----
        inline void allocBlock(SizeType slot) {
            _data[slot] = reinterpret_cast<PointerType>(_policy.alloc.allocate(_blockCap * sizeof(ValueType), alignof(ValueType)));
        }
        inline void deallocBlock(SizeType slot) {
            _policy.alloc.deallocate(_data[slot], _blockCap * sizeof(ValueType), alignof(ValueType));
        }

        // ---- index math ----
        // Pointer to the element at an absolute index
        inline PointerType ptrAt(SizeType index) const { return _data[slotIndex(index)] + blockIndex(index); }

        // Higher bits store the slot position, lower bits store the position inside the block
        inline SizeType slotIndex(SizeType index) const { return slotIndexStatic(index, _cap); }
        static inline SizeType slotIndexStatic(SizeType index, SizeType cap) { return (index >> _blockPow) & (cap - 1); }
        static inline SizeType blockIndex(SizeType index) { return index & (_blockCap - 1); }
    };

}