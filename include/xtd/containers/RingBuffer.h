#pragma once
#include "xtd/allocators/NewAllocators.h"
#include "xtd/allocators/Traits.h"
#include "xtd/debug/Checks.h"
#include "xtd/containers/Traits.h"
#include "xtd/memory/Lifetime.h"
#include "xtd/Macros.h"
#include "xtd/utility/Functions.h"

#include <concepts>
#include <type_traits>
#include <utility>

namespace xtd::containers {
    template<xtd::allocators::AllocatorT A>
    struct RingBufferPolicy {
        using Alloc = A;
    };

    template<typename A>
    concept RingBufferPolicyT = requires() {
        typename A::Alloc;
    };
    
    template<typename T, typename P = RingBufferPolicy<xtd::allocators::AllocatorNew>>
    class RingBuffer {
    public:
        using ValueType = T;
        using SizeType = size_t;
        using PointerType = ValueType*;
        using ConstPointerType = const ValueType*;
        using PolicyType = P;
        
        using AllocatorType = typename PolicyType::Alloc;

        using Self = RingBuffer<ValueType, PolicyType>;

        static constexpr size_t _initialCap = 16;

        struct Policy {
            XTD_NO_UNIQUE_ADDRESS AllocatorType alloc;
        };

    private:
        PointerType _data;
        SizeType _cap;
        SizeType _begin;
        SizeType _end;

        XTD_NO_UNIQUE_ADDRESS Policy _policy;

    public:
        RingBuffer() requires(std::is_default_constructible_v<Policy>) : _policy(Policy()) {
            init(alloc(_initialCap), _initialCap, 0, 0);
        }

        explicit RingBuffer(Policy&& policy) : _policy(std::move(policy)) {
            init(alloc(_initialCap), _initialCap, 0, 0);
        }

        RingBuffer(SizeType size) requires(std::is_default_constructible_v<Policy> && std::is_default_constructible_v<ValueType>) : _policy(Policy()) {
            _cap = xtd::utility::alignNextPowerOf2(size);
            init(alloc(_cap), _cap, 0, size);
            for(auto it = _data; it < _data + size; ++it) xtd::memory::constructAt(it);
        }

        explicit RingBuffer(SizeType size, Policy&& policy) requires(std::is_default_constructible_v<ValueType>) : _policy(std::move(policy)) {
            _cap = xtd::utility::alignNextPowerOf2(size);
            init(alloc(_cap), _cap, 0, size);
            for(auto it = _data; it < _data + size; ++it) xtd::memory::constructAt(it);
        }

        RingBuffer(const RingBuffer& other) requires (std::is_copy_constructible_v<ValueType>)
            : _policy({policyTypeCopyConstruction<AllocatorType>(other._policy.alloc)})
        {
            _data = alloc(other.capacity());
            _cap = other.capacity();
            copyFrom(other.data(), other._begin, other._end, other.capacity());
        }

        // The moved from allocator must have valid state
        RingBuffer(RingBuffer&& other) requires (std::move_constructible<Policy>) : 
            _policy(std::move(other._policy)),
            _data(std::exchange(other._data, other.alloc(_initialCap))),
            _cap(std::exchange(other._cap, _initialCap)),
            _begin(std::exchange(other._begin, 0)),
            _end(std::exchange(other._end, 0)) {}

        RingBuffer& operator=(const RingBuffer& other) {
            if(this == &other) return *this;
            auto size = other.size();
            clearData();
            if(size > capacity()) {
                dealloc();
                auto cap = growSize(capacity(), size);
                _data = alloc(cap);
                _cap = cap;
            }
            copyFrom(other.data(), other._begin, other._end, other._cap);
            return *this;
        }

        template<ArrayContainerType Other>
        RingBuffer& operator=(const Other& other) {
            auto size = other.size();
            clearData();
            if(size > capacity()) {
                dealloc();
                auto cap = growSize(capacity(), size);
                _data = alloc(cap);
                _cap = cap;
            }
            copyFrom(other.data(), other._begin, other._end, other._cap);
            return *this;
        }

        // The moved from allocator must have valid state
        RingBuffer& operator=(RingBuffer&& other) requires (std::is_move_assignable_v<Policy>) {
            if(this == &other) return *this;

            clearData();
            dealloc();

            _policy = std::move(other._policy);

            init(
                std::exchange(other._data, other.alloc(_initialCap)),
                std::exchange(other._cap, _initialCap),
                std::exchange(other._begin, 0),
                std::exchange(other._end, 0)
            );

            return *this;
        }

        ~RingBuffer() {
            clearData();
            dealloc();
        }

        inline ValueType& operator[](SizeType i) { return const_cast<ValueType&>(std::as_const(*this)[i]); }
        inline const ValueType& operator[](SizeType i) const {
            XTD_DEBUG_VERIFY(i < size(), "out of bounds access to RingBuffer data");
            return *getBegin(i);
        }

        inline SizeType size() const { return _end - _begin; }
        inline SizeType capacity() const { return _cap; }
        inline PointerType data() { return _data; }
        inline ConstPointerType data() const { return _data; }
        inline bool empty() const { return _end == _begin; }

        ValueType& back() { return *getEnd(-1); }
        const ValueType& back() const { return *getEnd(-1); }

        ValueType& front() { return *getBegin(); }
        const ValueType& front() const { return *getBegin(); }

        AllocatorType& allocator() { return _policy.alloc; }
        const AllocatorType& allocator() const { return _policy.alloc; }

        template<typename... Args>
        void pushBack(Args&&... args) {
            if(size() >= _cap) {
                ValueType val(std::forward<Args>(args)...);
                auto newBegin = migrate(_cap * 2);
                xtd::memory::moveOrCopyTo(newBegin + size(), val);
                dealloc();
                init(newBegin, _cap * 2, 0, size() + 1);
            }
            else {
                xtd::memory::constructAt(getEnd(), std::forward<Args>(args)...);
                ++_end;
            }
        }

        template<typename... Args>
        void pushFront(Args&&... args) {
            if(size() >= _cap) {
                ValueType val(std::forward<Args>(args)...);
                auto newBegin = migrate(_cap * 2, 1);
                xtd::memory::moveOrCopyTo(newBegin, val);
                dealloc();
                init(newBegin, _cap * 2, 0, size() + 1);
            }
            else {
                xtd::memory::constructAt(getBegin(-1), std::forward<Args>(args)...);
                --_begin;
            }
        }

        // Push without checking for capacity, used when the caller can guarantee the addition will fit
        // This also doesn't invalidate prior iterators
        template<typename... Args>
        void pushBackUnchecked(Args&&... args) {
            XTD_DEBUG_VERIFY(size() < _cap, "call to RingBuffer::pushBackUnchecked with no capacity to spare");
            xtd::memory::constructAt(getEnd(), std::forward<Args>(args)...);
            ++_end;
        }

        // Push without checking for capacity, used when the caller can guarantee the addition will fit
        // This also doesn't invalidate prior iterators
        template<typename... Args>
        void pushFrontUnchecked(Args&&... args) {
            XTD_DEBUG_VERIFY(size() < _cap, "call to RingBuffer::pushFrontUnchecked with no capacity to spare");
            xtd::memory::constructAt(getBegin(-1), std::forward<Args>(args)...);
            --_begin;
        }

        void popBack() {
            XTD_DEBUG_VERIFY(!empty(), "call to RingBuffer::popBack with zero size");
            xtd::memory::destroyAt(getEnd(-1));
            --_end;
        }

        void popFront() {
            XTD_DEBUG_VERIFY(!empty(), "call to RingBuffer::popFront with zero size");
            xtd::memory::destroyAt(getBegin());
            ++_begin;
        }

        void clear() {
            clearData();
            _begin = 0;
            _end = 0;
        }

        void reserve(SizeType cap) {
            if(cap <= capacity()) return;
            auto newCap = xtd::utility::alignNextPowerOf2(cap);
            auto newBegin = migrate(newCap);
            dealloc();
            init(newBegin, newCap, 0, size());
        }

    private:
        inline void init(PointerType ptr, SizeType cap, SizeType begin, SizeType end) {
            _data = ptr;
            _cap = cap;
            _begin = begin;
            _end = end;
        }
        inline PointerType alloc(SizeType size) {
            return reinterpret_cast<PointerType>(_policy.alloc.allocate(size * sizeof(ValueType), alignof(ValueType)));
        }
        inline void dealloc() {
            return _policy.alloc.deallocate(_data, capacity() * sizeof(ValueType), alignof(ValueType));
        }
        inline SizeType growSize(SizeType current, SizeType req) {
            while(current < req) current *= 2;
            return current;
        }
        inline PointerType migrate(SizeType cap, SizeType newBeginOffset = 0) {
            auto newBegin = alloc(cap);
            auto s = size();
            for(size_t i = 0; i < s; ++i) {
                xtd::memory::moveOrCopyTo(newBegin + i + newBeginOffset, *getBegin(i));
                xtd::memory::destroyAt(getBegin(i));
            }
            return newBegin;
        }

        inline void clearData() {
            for(auto i = _begin; i != _end; ++i) xtd::memory::destroyAt(_data + bound(i));
        }

        inline void copyFrom(ConstPointerType src, size_t srcBegin, size_t srcEnd, size_t srcCap) {
            auto size = srcEnd - srcBegin;
            _begin = 0; _end = size;
            for(SizeType i = 0; i < size; ++i)
                xtd::memory::copyTo(_data + i, *(src + boundStatic(srcBegin + i, srcCap)));
        }

        // Index can be negative, wraps around correctly
        inline PointerType getBegin(size_t index = 0) { return _data + bound(_begin + index); }
        inline ConstPointerType getBegin(size_t index = 0) const { return _data + bound(_begin + index); }
        inline PointerType getEnd(size_t index = 0) { return _data + bound(_end + index); }
        inline ConstPointerType getEnd(size_t index = 0) const { return _data + bound(_end + index); }
        inline SizeType bound(size_t index) const { return boundStatic(index, _cap); }
        static inline SizeType boundStatic(size_t index, size_t cap) { return index & (cap - 1); }
    };
}


