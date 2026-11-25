#pragma once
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

#include <concepts>
#include <cstring>
#include <initializer_list>
#include <stdexcept>
#include <type_traits>
#include <utility>

namespace xtd::containers {
    template <typename T>
    concept Character =
        std::same_as<T, char>     || std::same_as<T, int8_t>   || std::same_as<T, uint8_t> ||
        std::same_as<T, wchar_t>  || std::same_as<T, char8_t>  ||
        std::same_as<T, char16_t> || std::same_as<T, char32_t>;

    namespace detail {
        // Copies [src, src + n) to dst, returns the end of the written range.
        template<typename T>
        constexpr T* copyRange(const T* src, size_t n, T* dst) {
            xtd::utility::memcpy(reinterpret_cast<const std::byte*>(src), 
            reinterpret_cast<const std::byte*>(src + n), reinterpret_cast<std::byte*>(dst));
            return dst + n;
        }
    }

    // ---------------------------------------------------------------- expression templates
    template<typename L, typename R>
    struct Concat : StringExprTag {
        using ValueType = typename L::ValueType;
        using Self = Concat<L, R>;
        using Base = StringExprTag;
        L l; R r;

        Concat(const L& l_, const R& r_) : l(l_), r(r_) {}

        constexpr size_t size() const { return l.size() + r.size(); }
        constexpr ValueType* copy(ValueType* dst) const { return r.copy(l.copy(dst)); }
    };

    template<typename CharT>
    struct ConcatLeaf;

    template<Character CharT>
    struct ConcatLeaf<CharT> : StringExprTag {
        using ValueType = std::remove_const_t<CharT>;
        ValueType d;
        constexpr ConcatLeaf(const ValueType& data) noexcept : d(data) {}
        constexpr size_t size() const noexcept { return 1; }
        constexpr const ValueType* data() const noexcept { return &d; }
        constexpr ValueType* copy(ValueType* dst) const { *dst = d; return ++dst; }
    };

    template<typename CharT, size_t N>
    struct ConcatLeaf<CharT[N]> : StringExprTag {
        using ValueType = std::remove_const_t<CharT>;
        const ValueType* d;
        constexpr ConcatLeaf(const ValueType* data) noexcept : d(data) {}
        constexpr size_t size() const noexcept { return N - 1; }
        constexpr const ValueType* data() const noexcept { return d; }
        constexpr ValueType* copy(ValueType* dst) const { return detail::copyRange(d, size(), dst); }
    };

    template<typename CharT>
    struct ConcatLeaf<const CharT*> : StringExprTag {
        using ValueType = std::remove_const_t<CharT>;
        const ValueType* d;
        size_t s;
        constexpr ConcatLeaf(const ValueType* data) noexcept : d(data), s(xtd::utility::strlen(data)) {}
        constexpr size_t size() const noexcept { return s; }
        constexpr const ValueType* data() const noexcept { return d; }
        constexpr ValueType* copy(ValueType* dst) const { return detail::copyRange(d, size(), dst); }
    };

    template<ContiguousContainerType Str>
    struct ConcatLeaf<Str> : StringExprTag {
        using ValueType = Str::ValueType;
        const Str& str;
        constexpr ConcatLeaf(const Str& s) noexcept : str(s) {}
        constexpr size_t size() const noexcept { return str.size(); }
        constexpr const ValueType* data() const noexcept { return str.data(); }
        constexpr ValueType* copy(ValueType* dst) const { return detail::copyRange(data(), size(), dst); }
    };

    template<StdContiguousContainerType Str>
    struct ConcatLeaf<Str> : StringExprTag {
        using ValueType = Str::value_type;
        const Str& str;
        constexpr ConcatLeaf(const Str& s) noexcept : str(s) {}
        constexpr size_t size() const noexcept { return str.size(); }
        constexpr const ValueType* data() const noexcept { return str.data(); }
        constexpr ValueType* copy(ValueType* dst) const { return detail::copyRange(data(), size(), dst); }
    };

    template<typename L, typename R>
    struct ConcatLeaf<Concat<L, R>> : StringExprTag {
        using ValueType = typename Concat<L, R>::ValueType;
        Concat<L, R> c;
        constexpr ConcatLeaf(const Concat<L, R>& exp) noexcept : c(exp) {}
        constexpr size_t size() const noexcept { return c.size(); }
        constexpr ValueType* copy(ValueType* dst) const { return c.copy(dst); }
    };

    template<typename U>
    using Leaf = ConcatLeaf<std::remove_reference_t<U>>;

    namespace detail {
        template<typename T>
        concept StringLikeImpl =
            std::is_array_v<T> || std::is_pointer_v<T> || std::derived_from<T, StringExprTag> ||
            StdOrXtdContiguousContainerType<T> || Character<T>;
    }

    template<typename T>
    concept StringLike = detail::StringLikeImpl<std::remove_reference_t<T>>;

    // ---------------------------------------------------------------- policy
    template<xtd::allocators::AllocatorT A, GrowthStrategyT G>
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
    template<typename T, T _terminator = 0, typename P = StringPolicy<xtd::allocators::AllocatorNew, GrowthPowerOfTwo>>
    class StringBase : public SpanFunctions<StringBase<T, _terminator, P>, T, size_t, ContiguousIteratorBase<const T>, StringExprTag> {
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

        using Self = StringBase<ValueType, _terminator, PolicyType>;
        using Base = SpanFunctions<Self, ValueType, SizeType, ConstIteratorType>;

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
            initFrom(Leaf<U>(arr));
        }

        template<StringLike U>
        constexpr explicit StringBase(Policy&& policy, U&& arr) : _policy(std::move(policy)) {
            initFrom(Leaf<U>(arr));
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
            Leaf<U> wrap(exp);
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

        // explicit copy
        template<StringLike U>
        constexpr StringBase& assign(U&& exp) {
            Leaf<U> wrap(exp);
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
            XTD_DEBUG_VERIFY(b.data() >= _begin && b.data() <= _end, "out of bounds access to Vector data");
            XTD_DEBUG_VERIFY(e.data() >= _begin && e.data() <= _end, "out of bounds access to Vector data");
            XTD_DEBUG_VERIFY(b < e, "Begin iterator must be smaller than the end iterator");
            auto offset = e - b;
            auto toMove = _end - e;

            auto be = _begin + (b.data() - _begin); // remove const, this will optimize to a noop
            auto en = _begin + (e.data() - _begin);

            xtd::utility::memmove(en, en + toMove, be);
            _end -= offset;
            *_end = _terminator;
            return be;
        }

        constexpr IteratorType erase(const ConstIteratorType& i) 
        requires (std::is_move_constructible_v<ValueType> || std::is_copy_constructible_v<ValueType>)
        { return erase(i, i + 1); }

        constexpr ConstIteratorType find(ValueType letter, SizeType offset = 0) const noexcept { 
            return xtd::utility::find(_begin + offset, _end, letter);
        }

        constexpr ConstIteratorType find(StringViewBase<ValueType> substr, SizeType offset = 0) const noexcept {
            return xtd::utility::find(_begin + offset, _end, substr.begin(), substr.end());
        }

        constexpr ConstIteratorType rfind(ValueType letter, SizeType offset = 0) const noexcept { 
            return xtd::utility::rfind(_begin, _end - offset, letter);
        }

        constexpr ConstIteratorType rfind(StringViewBase<ValueType> substr, SizeType offset = 0) const noexcept {
            return xtd::utility::rfind(_begin, _end - offset, substr.begin(), substr.end());
        }

        constexpr ConstIteratorType findFirstOf(StringViewBase<ValueType> substr, SizeType offset = 0) const noexcept {
            return xtd::utility::findFirstOf(_begin + offset, _end, substr.begin(), substr.end());
        }

        constexpr ConstIteratorType findLastOf(StringViewBase<ValueType> substr, SizeType offset = 0) const noexcept {
            return xtd::utility::findLastOf(_begin, _end - offset, substr.begin(), substr.end());
        }

        constexpr bool startsWith(StringViewBase<ValueType> substr) const noexcept {
            return xtd::utility::startsWith(_begin, substr.begin(), substr.end());
        }

        constexpr bool endsWith(StringViewBase<ValueType> substr) const noexcept {
            return xtd::utility::endsWith(_end, substr.begin(), substr.end());
        }

        constexpr bool contains(StringViewBase<ValueType> substr, SizeType offset = 0) const noexcept {
            return xtd::utility::contains(_begin + offset, _end, substr.begin(), substr.end());
        }

        constexpr bool contains(ValueType letter, SizeType offset = 0) const noexcept {
            return xtd::utility::contains(_begin + offset, _end, letter);
        }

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

        constexpr AllocatorType& allocator() noexcept { return _policy.alloc; }
        constexpr const AllocatorType& allocator() const noexcept { return _policy.alloc; }
        constexpr GrowthType& growth() noexcept { return _policy.growth; }
        constexpr const GrowthType& growth() const noexcept { return _policy.growth; }

        constexpr auto substr(ConstIteratorType begin, ConstIteratorType end) const { return StringViewBase<T>(this->subspan(begin, end)); }
        constexpr auto substr(SizeType pos, SizeType size) const { return StringViewBase<T>(this->subspan(pos, size)); }
        constexpr auto substr(ConstIteratorType begin, SizeType size) const { return StringViewBase<T>(this->subspan(begin, size)); }
        constexpr auto substr(SizeType pos) const { return StringViewBase<T>(this->subspan(pos, size() - pos)); }
        constexpr auto substr(ConstIteratorType begin) const { return StringViewBase<T>(this->subspan(begin, end())); }
        constexpr auto substr() const { return StringViewBase<T>(this->subspan()); }

        constexpr int compare(StringViewBase<ValueType> str) const noexcept {
            using U = std::conditional_t<sizeof(T) == 1, unsigned char, T>; // byte types: compare as unsigned like strcmp

            const SizeType sizeL = size();
            const SizeType sizeR = str.size();
            auto end = data() + xtd::utility::min(sizeL, sizeR);
            auto itL = data();
            auto itR = str.data();

            for(; itL != end; ++itL, ++itR) {
                if(*itL != *itR) {
                    const U a = static_cast<U>(*itL);
                    const U b = static_cast<U>(*itR);
                    return (a > b) - (a < b);
                }
            }
            return (sizeL > sizeR) - (sizeL < sizeR);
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

#define XTD_STRING_CMP_OP(op) \
    template<StringLike L, StringLike R> constexpr bool operator op(const L& l, const R& r) noexcept { return l.compare(r) op 0; }
    XTD_STRING_CMP_OP(==) XTD_STRING_CMP_OP(!=)
    XTD_STRING_CMP_OP(<)  XTD_STRING_CMP_OP(>)
    XTD_STRING_CMP_OP(<=) XTD_STRING_CMP_OP(>=)
#undef XTD_STRING_CMP_OP

    template<StringLike L, StringLike R>
    constexpr auto operator+(const L& l, const R& r) {
        return Concat<Leaf<L>, Leaf<R>>(Leaf<L>(l), Leaf<R>(r));
    }

    using ASCIIString = StringBase<char>;

    // This is UTF, width is platform dependent - UTF16 on windows and UTF8 in POSIX
    // Platform APIS generally expect this format
    using WString = StringBase<wchar_t>;

    // These are explicitly UTF and support Unicode specific functions
    using String8 = StringBase<char8_t>;
    using String16 = StringBase<char16_t>;
    using String32 = StringBase<char32_t>;

    using String = String8; // UTF8 is the default
}