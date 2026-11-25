#pragma once
#include "xtd/allocators/NewAllocators.h"
#include "xtd/allocators/Traits.h"
#include "xtd/debug/Checks.h"
#include "xtd/containers/Traits.h"
#include "xtd/containers/PointerIterators.h"
#include "xtd/containers/Span.h"
#include "xtd/memory/Lifetime.h"
#include "xtd/Macros.h"
#include "xtd/utility/Functions.h"

#include <concepts>
#include <initializer_list>
#include <stdexcept>
#include <type_traits>
#include <utility>

namespace xtd::containers {
    template<xtd::allocators::AllocatorT A, GrowthStrategyT G>
    struct VectorPolicy {
        using Alloc = A;
        using Growth = G;
    };

    template<typename A>
    concept VectorPolicyT = requires() {
        typename A::Alloc;
        typename A::Growth;
    };
    
    template<typename T, typename P = VectorPolicy<xtd::allocators::AllocatorNew, GrowthPowerOfTwo>>
    class Vector : public SpanFunctions<Vector<T, P>, T, size_t, ContiguousIteratorBase<const T>> {
    public:
        using ValueType = T;
        using SizeType = size_t;
        using PointerType = ValueType*;
        using ConstPointerType = const ValueType*;
        using PolicyType = P;
        
        using AllocatorType = typename PolicyType::Alloc;
        using GrowthType = typename PolicyType::Growth;
        using IteratorType = ContiguousIteratorBase<ValueType>;
        using ConstIteratorType = ContiguousIteratorBase<const ValueType>;

        using Self = Vector<ValueType, PolicyType>;
        using Base = SpanFunctions<Self, ValueType, SizeType, ConstIteratorType>;

        struct Policy {
            XTD_NO_UNIQUE_ADDRESS AllocatorType alloc;
            XTD_NO_UNIQUE_ADDRESS GrowthType growth;
        };

        struct RawParts {
            PointerType begin;
            PointerType end;
            PointerType cap;

            XTD_NO_UNIQUE_ADDRESS Policy policy;

            constexpr void cleanup() {
                for(auto* it = begin; it < end; ++it) xtd::memory::destroyAt(it);
                policy.alloc.template deallocate<ValueType>(begin, cap - begin, alignof(ValueType));
            }
        };

    private:
        XTD_NO_UNIQUE_ADDRESS Policy _policy;
        PointerType _begin;
        PointerType _end;
        PointerType _cap;

    public:
        constexpr Vector() requires(std::is_default_constructible_v<Policy>) : _policy(Policy()) {
            init(alloc(0), 0, 0);
        }

        constexpr explicit Vector(Policy&& policy) : _policy(std::move(policy)) {
            init(alloc(0), 0, 0);
        }

        constexpr Vector(SizeType size) requires(std::is_default_constructible_v<Policy> && std::is_default_constructible_v<ValueType>) : _policy(Policy()) {
            init(alloc(size), size, size);
            for(auto it = _begin; it < _end; ++it) xtd::memory::constructAt(it);
        }

        constexpr explicit Vector(Policy&& policy, SizeType size) requires(std::is_default_constructible_v<ValueType>) : _policy(std::move(policy)) {
            init(alloc(size), size, size);
            for(auto it = _begin; it < _end; ++it) xtd::memory::constructAt(it);
        }

        constexpr Vector(std::initializer_list<ValueType> data) requires(std::is_default_constructible_v<Policy>) : _policy(Policy()) {
            init(alloc(data.size()), data.size(), data.size());
            auto i = 0;
            for(auto it = _begin; it < _end; ++it, ++i) xtd::memory::constructAt(it, data.begin()[i]);
        }

        constexpr explicit Vector(Policy&& policy, std::initializer_list<ValueType> data) : _policy(std::move(policy)) {
            init(alloc(data.size()), data.size(), data.size());
            auto i = 0;
            for(auto it = _begin; it < _end; ++it, ++i) xtd::memory::constructAt(it, data.begin()[i]);
        }

        template<typename... Args>
        constexpr Vector(SizeType size, Args&&... args) requires(std::is_default_constructible_v<Policy>) : _policy(Policy()) {
            ValueType val(std::forward<Args>(args)...);
            _begin = alloc(size);
            _cap = _begin + size;
            fillImpl(size, val);
        }

        template<typename... Args>
        constexpr explicit Vector(Policy&& policy, SizeType size, Args&&... args) : _policy(std::move(policy)) {
            ValueType val(std::forward<Args>(args)...);
            _begin = alloc(size);
            _cap = _begin + size;
            fillImpl(size, val);
        }

        constexpr Vector(const Vector& other) requires (std::is_copy_constructible_v<ValueType>)
        : _policy({policyTypeCopyConstruction<AllocatorType>(other._policy.alloc), policyTypeCopyConstruction<GrowthType>(other._policy.growth)}) {
            auto size = other.size();
            init(alloc(size), size, size);
            copyFrom(other.data(), other.size());
        }

        template<ArrayContainerType Other>
        constexpr Vector(const Other& other) requires (std::is_copy_constructible_v<ValueType>)
        : _policy({policyTypeCopyConstruction<AllocatorType>(other._policy.alloc), policyTypeCopyConstruction<GrowthType>(other._policy.growth)}) {
            auto size = other.size();
            init(alloc(size), size, size);
            copyFrom(other.data(), other.size());
        }

        // The moved from allocator must have valid state
        constexpr Vector(Vector&& other) requires (std::move_constructible<Policy>) : _policy(std::move(other._policy)) {
            _begin = std::exchange(other._begin, other.alloc(0));
            _end = std::exchange(other._end, other._begin);
            _cap = std::exchange(other._cap, other._begin);
        }

        constexpr Vector& operator=(const Vector& other) requires (std::is_copy_constructible_v<ValueType>)
        {
            if(this == &other) return *this;
            copyContainer(other);
            return *this;
        }

        template<ArrayContainerType Other> requires (std::is_copy_constructible_v<ValueType>)
        constexpr Vector& operator=(const Other& other) {
            copyContainer(other);
            return *this;
        }

        // The moved from allocator must have valid state
        constexpr Vector& operator=(Vector&& other) requires (std::is_move_assignable_v<Policy>) {
            if(this == &other) return *this;

            clearData();
            dealloc();

            _policy = std::move(other._policy);

            _begin = std::exchange(other._begin, other.alloc(0));
            _end = std::exchange(other._end, other._begin);
            _cap = std::exchange(other._cap, other._begin);

            return *this;
        }

        constexpr ~Vector() {
            clearData();
            dealloc();
        }

        constexpr inline ValueType& operator[](SizeType i) { return const_cast<ValueType&>(std::as_const(*this)[i]); }
        constexpr inline const ValueType& operator[](SizeType i) const {
            XTD_DEBUG_VERIFY(_begin + i < _end, "out of bounds access to Vector data");
            return _begin[i];
        }

        constexpr inline ValueType& at(SizeType i) { return const_cast<ValueType&>(std::as_const(*this).at(i)); }
        constexpr inline const ValueType& at(SizeType i) const {
            XTD_DEBUG_REQUIRE(_begin + i < _end, "out of bounds access to Vector data", std::out_of_range);
            return _begin[i];
        }

        constexpr RawParts release() requires (std::is_default_constructible_v<Policy>) {
            return release(Policy());
        }

        constexpr RawParts release(Policy&& policy) {
            RawParts parts { _begin, _end, _cap, std::move(_policy) };
            _policy = std::move(policy);
            init(alloc(0), 0, 0);
            return parts;
        }

        constexpr void assign(PointerType data, SizeType size) requires (std::is_default_constructible_v<Policy>) {
            assign(data, size, Policy());
        }

        constexpr void assign(PointerType data, SizeType size, Policy&& policy) {
            clear();
            dealloc();
            _begin = data;
            _end = _begin + size;
            _cap = _end;
            _policy = std::move(policy);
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

        constexpr AllocatorType& allocator() { return _policy.alloc; }
        constexpr const AllocatorType& allocator() const { return _policy.alloc; }

        constexpr GrowthType& growth() { return _policy.growth; }
        constexpr const GrowthType& growth() const { return _policy.growth; }
    
        constexpr void clear() {
            clearData();
            _end = _begin;
        }

        template<typename... Args>
        constexpr IteratorType pushBack(Args&&... args) {
            if(_end >= _cap) {
                ValueType val(std::forward<Args>(args)...);
                auto newCap = _policy.growth.grow(size() + 1);
                auto newBegin = migrate(newCap);
                xtd::memory::moveOrCopyTo(newBegin + size(), val);
                dealloc();
                init(newBegin, size(), newCap);
            }
            else {
                xtd::memory::constructAt(_end, std::forward<Args>(args)...);
            }
            return IteratorType(_end++);
        }

        // Push back without checking for capacity, used when the caller can guarantee the addition will fit
        // This also doesn't invalidate prior iterators
        template<typename... Args>
        constexpr IteratorType pushBackUnchecked(Args&&... args) {
            XTD_DEBUG_VERIFY(_end < _cap, "call to Vector::pushBackUnchecked with no capacity to spare");
            xtd::memory::constructAt(_end, std::forward<Args>(args)...);
            return IteratorType(_end++);
        }

        constexpr IteratorType popBack() {
            XTD_DEBUG_VERIFY(_end > _begin, "call to Vector::popBack with zero size");
            xtd::memory::destroyAt(_end);
            --_end;
            return IteratorType(_end - 1); 
        }

        constexpr IteratorType insert(IteratorType target, IteratorType b, IteratorType e)
        requires (std::is_move_constructible_v<ValueType> || std::is_copy_constructible_v<ValueType>)
        {
            auto cap = capacity();
            auto s = size();
            auto addition = e - b;
            auto ns = s + addition;
    
            if(cap <= ns) {
                cap = growSize(cap, ns);
                auto newBegin = alloc(cap);
                PointerType it = _begin;
                PointerType newIt = newBegin;
                for(; it < target; ++it, ++newIt) {
                    xtd::memory::moveOrCopyTo(newIt, *it);
                    xtd::memory::destroyAt(it);
                }
                
                for(; b < e; ++b, ++newIt) {
                    xtd::memory::moveOrCopyTo(newIt, *b);
                }

                for(; it < _end; ++it, ++newIt) {
                    xtd::memory::moveOrCopyTo(newIt, *it);
                    xtd::memory::destroyAt(it);
                }
                auto res = newBegin + target - _begin;
                dealloc();
                init(newBegin, ns, cap);
                return res;
            }

            auto elemsAfter = _end - target;
            if(elemsAfter > addition) {
                PointerType itFirst = _end - 1;
                PointerType itLast = itFirst + addition;
                
                for(; itLast >= _end; --itLast, --itFirst) {
                    xtd::memory::moveOrCopyTo(itLast, *itFirst);
                }
                for(; itFirst >= target; --itLast, --itFirst) {
                    xtd::memory::destroyAt(itLast);
                    xtd::memory::moveOrCopyTo(itLast, *itFirst);
                }
                for(IteratorType src = e - 1; itLast >= target; --itLast, --src) {
                    xtd::memory::destroyAt(itLast);
                    xtd::memory::moveOrCopyTo(itLast, *src);
                }
                _end += addition;
            } else {
                PointerType itFirst = _end - 1;
                PointerType itLast = itFirst + addition;
                PointerType itNewEnd = itFirst;

                for(; itLast >= itNewEnd; --itLast, --itFirst) {
                    xtd::memory::moveOrCopyTo(itLast, *itFirst);
                }
                IteratorType src = e - 1;
                for(; itLast >= _end; --itLast, --src) {
                    xtd::memory::moveOrCopyTo(itLast, *src);
                }
                for(; itLast >= target; --itLast, --src) {
                    xtd::memory::destroyAt(itLast);
                    xtd::memory::moveOrCopyTo(itLast, *src);
                }
                _end += addition;
            }
            return target;
        }

        // template<typename... Args>
        // constexpr IteratorType insert(IteratorType target, Args&&... args)
        // requires (std::is_move_constructible_v<ValueType> || std::is_copy_constructible_v<ValueType>) {
            
        // }

        template<typename... Args>
        constexpr void resize(SizeType newSize, Args&&... args) {
            auto priorSize = size();
            if(priorSize == newSize) return;
            if(priorSize < newSize) grow(newSize, std::forward<Args>(args)...);
            if(priorSize > newSize) shrink(newSize);
        }

        template<typename... Args>
        constexpr void grow(SizeType newSize, Args&&... args) {
            auto priorCap = capacity();
            if(priorCap >= newSize) {
                for(auto it = _end; it < _begin + newSize; ++it) {
                    ValueType val(std::forward<Args>(args)...);
                    xtd::memory::moveOrCopyTo(it, val);
                }
                _end = _begin + newSize;
                return;
            }
            auto newCap = growSize(priorCap, newSize);
            auto newBegin = migrate(newCap);
            auto priorSize = size();
            dealloc();
            init(newBegin, newSize, newCap);
            for(auto it = _begin + priorSize; it < _end; ++it)  {
                ValueType val(std::forward<Args>(args)...);
                xtd::memory::moveOrCopyTo(it, val);
            }
        }

        constexpr void shrink(SizeType newSize) {
            auto newEnd = _begin + newSize;
            for(auto it = newEnd; it < _end; ++it) xtd::memory::destroyAt(it);
            _end = newEnd;
            return;
        }

        constexpr void reserve(SizeType newCap) {
            if(newCap == capacity()) return;
            if(newCap < size()) shrinkToFit();
            else reserveMore(newCap);
        }

        template<typename... Args>
        requires (std::is_move_constructible_v<ValueType> || std::is_copy_constructible_v<ValueType>)
        constexpr IteratorType fill(SizeType size, Args&&... args) {
            ValueType val(std::forward<Args>(args)...);
            clear();
            if(capacity() < size) {
                auto newCap = growSize(capacity(), size);
                dealloc();
                _begin = alloc(newCap);
                _cap = _begin + newCap;
            }
            fillImpl(size, val);
            return IteratorType(_end);
        }

        constexpr void shrinkToFit() { 
            auto s = size();
            _begin = migrate(s);
            _cap = _end = _begin + s;
        }

        constexpr void swap(Vector& other) {
            xtd::utility::swap(_begin, other._begin);
            xtd::utility::swap(_end, other._end);
            xtd::utility::swap(_cap, other._cap);
            xtd::utility::swap(_policy, other._policy);
        }

        template<typename Pol>
        constexpr bool operator==(const Vector<ValueType, Pol>& other) const {
            if(size() != other.size()) return false;
            for(size_t i = 0; i < size(); ++i) {
                if (_begin[i] != other[i]) return false;
            }
            return true;
        }

        template<typename Pol>
        constexpr bool operator!=(const Vector<ValueType, Pol>& other) const { return !(*this == other); }

        constexpr IteratorType erase(const ConstIteratorType& b, const ConstIteratorType& e) 
        requires (std::is_move_constructible_v<ValueType> || std::is_copy_constructible_v<ValueType>)
        {
            XTD_DEBUG_VERIFY(b.data() >= _begin && b.data() <= _end, "out of bounds access to Vector data");
            XTD_DEBUG_VERIFY(e.data() >= _begin && e.data() <= _end, "out of bounds access to Vector data");
            XTD_DEBUG_VERIFY(b < e, "Begin iterator must be smaller than the end iterator");
            auto offset = e - b;
            auto toMove = _end - e;

            auto it = _begin + (b.data() - _begin);
            for(; it < b.data() + toMove; ++it) {
                xtd::memory::destroyAt(it);
                xtd::memory::moveOrCopyTo(it, it[offset]);
            }
            for(; it < _end; ++it) xtd::memory::destroyAt(it);
            _end -= offset;
            return _begin + (b.data() - _begin);
        }

        constexpr IteratorType erase(const ConstIteratorType& i) 
        requires (std::is_move_constructible_v<ValueType> || std::is_copy_constructible_v<ValueType>)
        { return erase(i, i + 1); }

    private:
        constexpr void reserveMore(SizeType newCap) {
            auto s = size();
            _begin = migrate(newCap);
            _cap = _begin + newCap;
            _end = _begin + s;
        }

        constexpr void fillImpl(SizeType size, const ValueType& val) {
            _end = _begin + size;
            for(auto it = _begin; it < _end; ++it) {
                xtd::memory::copyTo(it, val);
            }
        }

        constexpr inline void init(PointerType ptr, SizeType size, SizeType cap) {
            _begin = ptr;
            _end = _begin + size;
            _cap = _begin + cap;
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
                dealloc();
                auto cap = growSize(capacity(), size);
                _begin = alloc(cap);
                _cap = _begin + cap;
            }
            copyFrom(other.data(), size);
            _end = _begin + size;
        }
    };

    static_assert(VectorContainerType<Vector<int>>, "Vector must satisfy ContiguousContainerType");
}


