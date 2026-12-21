#pragma once
#include "xtd/StdHeaders.h"

#include "xtd/allocators/NewAllocators.h"
#include "xtd/allocators/Traits.h"
#include "xtd/debug/Checks.h"
#include "xtd/containers/Traits.h"
#include "xtd/containers/PointerIterators.h"
#include "xtd/containers/StringView.h"
#include "xtd/containers/Array.h"
#include "xtd/memory/Lifetime.h"
#include "xtd/Macros.h"
#include "xtd/utility/Functions.h"
#include "xtd/utility/Traits.h"
#include "xtd/utility/UTFUtils.h"

namespace xtd::containers {
    // ---------------------------------------------------------------- policy
    template<xtd::allocators::AllocatorT A = xtd::allocators::AllocatorNew, GrowthStrategyT G = GrowthPowerOfTwo>
    struct StringPolicy {
        using Alloc = A;
        using Growth = G;
    };

    template<typename A>
    concept StringPolicyT = requires() {
        typename A::Alloc;
        typename A::Growth;
    };

    // ---------------------------------------------------------------- string
    template<typename T, T _terminator = T(), typename P = StringPolicy<xtd::allocators::AllocatorNew, GrowthPowerOfTwo>>
    class StringBase : public SpanFunctionsFull<StringBase<T, _terminator, P>, T, size_t, T*, const T*, 
        StringFunctions<StringBase<T, _terminator, P>, T, size_t, const T*, StringTag>> {
    public:
        using ValueType = T;
        using SizeType = size_t;
        using PointerType = ValueType*;
        using ConstPointerType = const ValueType*;
        using PolicyType = P;

        using AllocatorType = typename PolicyType::Alloc;
        using GrowthType = typename PolicyType::Growth;
        using IteratorType = PointerType;
        using ConstIteratorType = ConstPointerType;

        using Self = StringBase<ValueType, _terminator, PolicyType>;
        using Base = SpanFunctionsFull<Self, ValueType, SizeType, IteratorType, ConstIteratorType, 
            StringFunctions<Self, ValueType, SizeType, ConstIteratorType, StringTag>>;

        using StringBaseTag = void;

        static constexpr SizeType _startingCap = 16;

        static constexpr SizeType npos = std::numeric_limits<SizeType>::max();

        struct Policy {
            XTD_NO_UNIQUE_ADDRESS AllocatorType alloc;
            XTD_NO_UNIQUE_ADDRESS GrowthType growth;
        };

        struct RawParts {
            XTD_NO_UNIQUE_ADDRESS Policy policy;
            PointerType begin;
            PointerType end;
            PointerType cap;

            constexpr void cleanup() {
                policy.alloc.template deallocate<ValueType>(begin, cap - begin + 1, alignof(ValueType));
            }
        };

    private:
        XTD_NO_UNIQUE_ADDRESS Policy _policy;
        PointerType _begin;
        PointerType _end;
        PointerType _cap;

    public:
        // ------------------------------------------------ construction
        constexpr StringBase() requires(std::is_default_constructible_v<Policy>) :
            _policy(),
            _begin(alloc(_startingCap)),
            _end(_begin),
            _cap(_begin + _startingCap) {
            *_end = _terminator;
        }

        constexpr explicit StringBase(Policy&& policy) :
            _policy(std::move(policy)),
            _begin(alloc(_startingCap)),
            _end(_begin),
            _cap(_begin + _startingCap) {
            *_end = _terminator;
        }

        constexpr StringBase(std::initializer_list<ValueType> list) requires(std::is_default_constructible_v<Policy>) : _policy() {
            setup(list.size());
            xtd::utility::memcpy(list.begin(), list.end(), _begin);
        }

        constexpr explicit StringBase(Policy&& policy, std::initializer_list<ValueType> list) : _policy(std::move(policy)) {
            setup(list.size());
            xtd::utility::memcpy(list.begin(), list.end(), _begin);
        }

        template<StringLike U>
        constexpr StringBase(U&& arr) requires(std::is_default_constructible_v<Policy>) : _policy() {
            initFrom(StringWrap<U>(std::forward<U>(arr)));
        }

        template<StringLike U>
        constexpr explicit StringBase(Policy&& policy, U&& arr) : _policy(std::move(policy)) {
            initFrom(StringWrap<U>(std::forward<U>(arr)));
        }

        constexpr StringBase(SizeType size, ValueType val = ValueType()) requires(std::is_default_constructible_v<Policy>) : _policy() {
            setup(size);
            xtd::utility::memset(_begin, _end, val);
        }

        constexpr explicit StringBase(Policy&& policy, SizeType size, ValueType val = ValueType()) : _policy(std::move(policy)) {
            setup(size);
            xtd::utility::memset(_begin, _end, val);
        }

        constexpr StringBase(const ValueType* data, SizeType size) requires(std::is_default_constructible_v<Policy>) : _policy() {
            setup(size);
            xtd::utility::memcpy(data, data + size, _begin);
        }

        constexpr explicit StringBase(Policy&& policy, const ValueType* data, SizeType size) : _policy(std::move(policy)) {
            setup(size);
            xtd::utility::memcpy(data, data + size, _begin);
        }

        constexpr StringBase(const StringBase& other) requires (std::is_copy_constructible_v<ValueType>) :
            _policy({policyTypeCopyConstruction<AllocatorType>(other._policy.alloc), policyTypeCopyConstruction<GrowthType>(other._policy.growth)}),
            _begin(alloc(other.size())),
            _end(_begin + other.size()),
            _cap(_end) {
            xtd::utility::memcpy(other.begin(), other.end(), _begin);
            *_end = _terminator;
        }

        // The moved from allocator must have valid state
        constexpr StringBase(StringBase&& other) noexcept requires (std::move_constructible<Policy>) :
            _policy(std::move(other._policy)),
            _begin(std::exchange(other._begin, other.alloc(0))),
            _end(std::exchange(other._end, other._begin)),
            _cap(std::exchange(other._cap, other._begin)) {
            *other._end = _terminator;
        }

        // ------------------------------------------------ assignment
        constexpr StringBase& operator=(std::initializer_list<ValueType> list) requires(std::is_default_constructible_v<Policy>) { return assign(list); }
        template<StringLike U>
        constexpr StringBase& operator=(U&& other) requires(std::is_default_constructible_v<Policy>) { return assign(other); }
        constexpr StringBase& operator=(const StringBase& other) requires (std::is_copy_constructible_v<ValueType>) {
            if(this == &other) return *this;
            return assign(other);
        }

        // The moved from allocator must have valid state
        constexpr StringBase& operator=(StringBase&& other) noexcept requires (std::is_move_assignable_v<Policy>) {
            if(this == &other) return *this;

            dealloc(_begin, capacity());

            _policy = std::move(other._policy);
            _begin = std::exchange(other._begin, other.alloc(0));
            _end = std::exchange(other._end, other._begin);
            _cap = std::exchange(other._cap, other._begin);
            *other._end = _terminator;

            return *this;
        }

        constexpr ~StringBase() { dealloc(_begin, capacity()); }

        // ------------------------------------------------ element access
        constexpr ValueType& operator[](SizeType i) { return const_cast<ValueType&>(std::as_const(*this)[i]); }
        constexpr const ValueType& operator[](SizeType i) const {
            XTD_DEBUG_VERIFY(_begin + i <= _end, "Out of bounds access to String data");
            return _begin[i];
        }

        constexpr ValueType& at(SizeType i) { return const_cast<ValueType&>(std::as_const(*this).at(i)); }
        constexpr const ValueType& at(SizeType i) const {
            XTD_DEBUG_REQUIRE(_begin + i <= _end, "Out of bounds access to String data", std::out_of_range);
            return _begin[i];
        }

        constexpr ValueType& back() { return _end[-1]; }
        constexpr const ValueType& back() const { return _end[-1]; }
        constexpr ValueType& front() { return _begin[0]; }
        constexpr const ValueType& front() const { return _begin[0]; }

        // ------------------------------------------------ modifiers
        constexpr IteratorType pushBack(T c) {
            if(_cap <= _end) relocate(growSize(capacity(), capacity() + 1));
            *_end = c;
            *(++_end) = _terminator;
            return _end - 1;
        }

        constexpr IteratorType pushBackUnchecked(T c) {
            *_end = c;
            *(++_end) = _terminator;
            return _end - 1;
        }

        constexpr IteratorType popBack() {
            XTD_DEBUG_VERIFY(_end > _begin, "call to StringBase::popBack with zero size");
            *(--_end) = _terminator;
            return _end;
        }

        constexpr void clear() {
            _end = _begin;
            *_begin = _terminator;
        }

        // Reserves new capacity +1 for the terminator
        constexpr void reserve(SizeType newCap) {
            if(newCap == capacity()) return;
            if(newCap >= size()) relocate(newCap);
        }

        constexpr void shrinkToFit() {
            if(size() >= capacity()) return;
            relocate(size());
        }

        constexpr void resize(SizeType newSize, ValueType v = ValueType()) {
            if(size() == newSize) return;
            else if(size() > newSize) shrink(newSize);
            else grow(newSize, v);
        }

        constexpr void grow(SizeType newSize, ValueType v = ValueType()) {
            auto s = size();
            if(newSize > capacity()) relocate(newSize);
            _end = _begin + newSize;
            xtd::utility::memset(_begin + s, _end, v);
            *_end = _terminator;
        }

        constexpr void shrink(SizeType newSize) {
            _end = _begin + newSize;
            *_end = _terminator;
        }

        template<StringLike U>
        constexpr StringBase& append(U&& exp) {
            StringWrap<U> wrap(std::forward<U>(exp));
            auto oldSize = size();
            auto s = wrap.size() + oldSize;
            if(s > capacity()) relocate(growSize(capacity(), s));
            _end = wrap.copy(_end);
            *_end = _terminator;
            return *this;
        }

        constexpr StringBase& append(SizeType s, const ValueType& val) {
            auto newSize = size() + s;
            if(newSize > capacity()) relocate(growSize(capacity(), newSize));
            xtd::utility::memset(_end, _end + s, val);
            _end += s;
            *_end = _terminator;
            return *this;
        }

        template<typename IteratorT>
        constexpr StringBase& append(IteratorT begin, IteratorT end) {
            auto s = end - begin;
            auto newSize = size() + s;
            if(newSize > capacity()) relocate(growSize(capacity(), newSize));
            xtd::utility::memcpy(begin, end, _end);
            _end += s;
            *_end = _terminator;
            return *this;
        }

        template<typename IteratorT>
        constexpr StringBase& appendUnchecked(IteratorT begin, IteratorT end) {
            auto s = end - begin;
            XTD_DEBUG_VERIFY(size() + s <= capacity(), "Unchecked append with no capacity to spare");
            xtd::utility::memcpy(begin, end, _end);
            _end += s;
            *_end = _terminator;
            return *this;
        }

        // explicit copy
        template<StringLike U>
        constexpr StringBase& assign(U&& exp) {
            StringWrap<U> wrap(std::forward<U>(exp));
            prepareOverwrite(wrap.size());
            _end = wrap.copy(_begin);
            *_end = _terminator;
            return *this;
        }

        constexpr StringBase& swap(StringBase& other) {
            xtd::utility::swap(_policy, other._policy);
            xtd::utility::swap(_begin, other._begin);
            xtd::utility::swap(_end, other._end);
            xtd::utility::swap(_cap, other._cap);
            return *this;
        }

        constexpr IteratorType erase(const ConstIteratorType& b, const ConstIteratorType& e) 
        requires (std::is_move_constructible_v<ValueType> || std::is_copy_constructible_v<ValueType>)
        {
            XTD_DEBUG_VERIFY(b >= _begin && b <= _end, "out of bounds access to Vector data");
            XTD_DEBUG_VERIFY(e >= _begin && e <= _end, "out of bounds access to Vector data");
            XTD_DEBUG_VERIFY(b < e, "Begin iterator must be smaller than the end iterator");
            auto offset = e - b;
            auto toMove = _end - e;

            auto be = _begin + (b - _begin); // remove const, this will optimize to a noop
            auto en = _begin + (e - _begin);

            xtd::utility::memmove(en, en + toMove, be);
            _end -= offset;
            *_end = _terminator;
            return be;
        }

        constexpr IteratorType erase(const ConstIteratorType& i) 
        requires (std::is_move_constructible_v<ValueType> || std::is_copy_constructible_v<ValueType>)
        { return erase(i, i + 1); }

        // ------------------------------------------------ iterators / observers
        constexpr IteratorType begin() noexcept { return IteratorType(_begin); }
        constexpr IteratorType end() noexcept { return IteratorType(_end); }
        constexpr ConstIteratorType begin() const noexcept { return ConstIteratorType(_begin); }
        constexpr ConstIteratorType end() const noexcept { return ConstIteratorType(_end); }
        constexpr ConstIteratorType cbegin() const noexcept { return begin(); }
        constexpr ConstIteratorType cend() const noexcept { return end(); }

        constexpr SizeType size() const noexcept { return _end - _begin; }
        constexpr SizeType length() const noexcept { return size(); }
        constexpr SizeType capacity() const noexcept { return _cap - _begin; }
        constexpr PointerType data() noexcept { return _begin; }
        constexpr ConstPointerType data() const noexcept { return _begin; }
        constexpr ConstPointerType cStr() const noexcept { return _begin; }
        constexpr bool empty() const noexcept { return _end == _begin; }

        constexpr Policy& policy() { return _policy; }
        constexpr const Policy& policy() const { return _policy; }

        // Removes count chars from the end
        constexpr void removeSuffix(SizeType count) {
            XTD_DEBUG_VERIFY(count <= size(), "Cannot remove suffix bugger than StringBase size");
            _end -= count;
            *_end = _terminator;
        }

        // Makes the it a new end
        constexpr void removeSuffix(IteratorType it) {
            XTD_DEBUG_VERIFY(it <= end() && it >= begin(), "Iterator doesn't belong to this String");
            _end = it;
            *_end = _terminator;
        }

        constexpr void toUTF(xtd::containers::StringView str) {
            clear();
            reserve(str.size());
            if constexpr(xtd::utility::UTF8Char<ValueType>) {
                xtd::utility::memcpy(str.begin(), str.end(), begin()); // just copy
            } else if constexpr(xtd::utility::UTF16Char<ValueType>) {
                _end = xtd::utility::convertUTF8ToUTF16(str.begin(), str.end(), begin());
            } else if constexpr(xtd::utility::UTF32Char<ValueType>) {
                _end = xtd::utility::convertUTF8ToUTF32(str.begin(), str.end(), begin());
            } else {
                static_assert(false, "Unknown char type");
            }
        }

        // Converts to native UTF width
        constexpr void toUTF(xtd::containers::StringView8 str) {
            clear();
            reserve(str.size());
            if constexpr(xtd::utility::UTF8Char<ValueType>) {
                xtd::utility::memcpy(str.begin(), str.end(), begin()); // just copy
                _end = _begin + str.size();
            } else if constexpr(xtd::utility::UTF16Char<ValueType>) {
                _end = xtd::utility::convertUTF8ToUTF16(str.begin(), str.end(), begin());
            } else if constexpr(xtd::utility::UTF32Char<ValueType>) {
                _end = xtd::utility::convertUTF8ToUTF32(str.begin(), str.end(), begin());
            } else {
                static_assert(false, "Unknown char type");
            }
        }

        constexpr void toUTF(xtd::containers::StringView16 str) {
            clear();
            if constexpr(xtd::utility::UTF8Char<ValueType>) {
                reserve(str.size() * 3); // Worst case reserve
                _end = xtd::utility::convertUTF16ToUTF8(str.begin(), str.end(), begin());
            } else if constexpr(xtd::utility::UTF16Char<ValueType>) {
                reserve(str.size());
                xtd::utility::memcpy(str.begin(), str.end(), begin());
                _end = _begin + str.size();
            } else if constexpr(xtd::utility::UTF32Char<ValueType>) {
                reserve(str.size());
                _end = xtd::utility::convertUTF16ToUTF32(str.begin(), str.end(), begin());
            } else {
                static_assert(false, "Unknown char type");
            }
        }

        constexpr void toUTF(xtd::containers::StringView32 str) {
            clear();
            if constexpr(xtd::utility::UTF8Char<ValueType>) {
                reserve(str.size() * 4); // Worst case reserve
                _end = xtd::utility::convertUTF32ToUTF8(str.begin(), str.end(), begin());
            } else if constexpr(xtd::utility::UTF16Char<ValueType>) {
                reserve(str.size() * 2); // Worst case reserve
                _end = xtd::utility::convertUTF32ToUTF16(str.begin(), str.end(), begin());
            } else if constexpr(xtd::utility::UTF32Char<ValueType>) {
                reserve(str.size());
                xtd::utility::memcpy(str.begin(), str.end(), begin());
                _end = _begin + str.size();
            } else {
                static_assert(false, "Unknown char type");
            }
        }

    private:
        constexpr PointerType alloc(SizeType s) { return _policy.alloc.template allocate<ValueType>(s + 1, alignof(ValueType)); }
        constexpr void dealloc(PointerType d, SizeType s) { _policy.alloc.template deallocate<ValueType>(d, s + 1, alignof(ValueType)); }

        // Allocates exactly n chars, sets size == capacity == n, writes the terminator
        constexpr void setup(SizeType n) {
            _begin = alloc(n);
            _end = _cap = _begin + n;
            *_end = _terminator;
        }

        template<typename L>
        constexpr void initFrom(const L& wrap) {
            auto s = wrap.size();
            _begin = alloc(s);
            _cap = _begin + s;
            _end = wrap.copy(_begin);
            *_end = _terminator;
        }

        // Ensures capacity >= required without preserving contents (used by assignment)
        constexpr void prepareOverwrite(SizeType required) {
            if(required > capacity()) {
                auto newCap = growSize(capacity(), required);
                dealloc(_begin, capacity());
                _begin = alloc(newCap);
                _cap = _begin + newCap;
                _end = _begin + required;
            }
        }

        // Moves contents (incl. terminator) into a fresh buffer of newCap
        constexpr void relocate(SizeType newCap) {
            auto s = size();
            auto newBegin = migrate(newCap);
            dealloc(_begin, capacity());
            _begin = newBegin;
            _end = _begin + s;
            _cap = _begin + newCap;
        }

        constexpr PointerType migrate(SizeType newCap) {
            auto newBegin = alloc(newCap);
            xtd::utility::memcpy(_begin, _end + 1, newBegin);
            return newBegin;
        }

        constexpr SizeType growSize(SizeType current, SizeType req) {
            ++current; ++req;
            while(current < req) current = _policy.growth.grow(current);
            return current - 1;
        }
    };

    // ---------------------------------------------------------------- operators
    template<typename Char, Char term, typename P, StringLike U>
    constexpr auto& operator+=(StringBase<Char, term, P>& l, U&& r) { return l.append(std::forward<U>(r)); }

    template<StringLike L, StringLike R>
    constexpr auto operator+(const L& l, const R& r) {
        return StringConcat<StringWrap<L>, StringWrap<R>>(StringWrap<L>(l), StringWrap<R>(r));
    }

    using String = StringBase<char>;
    using StringW = StringBase<wchar_t>;
    using String8 = StringBase<char8_t>;
    using String16 = StringBase<char16_t>;
    using String32 = StringBase<char32_t>;
}