#pragma once
#include "xtd/StdHeaders.h"

#include "xtd/containers/Traits.h"
#include "xtd/allocators/DefaultAllocators.h"
#include "xtd/containers/hashtables/RobinHoodTable.h"
#include "xtd/containers/hashtables/SwissTable.h"
#include "xtd/hash/Hash.h"

namespace xtd::containers {
    template<typename HashTable>
    class UnorderedSetImpl {
    public:
        using ValueType = typename HashTable::ValueType;
        using SizeType = typename HashTable::SizeType;
        using PointerType = typename HashTable::PointerType;
		using BucketType = typename HashTable::BucketType;
        using TableType = HashTable;
        
        using HasherType = typename HashTable::HasherType;
		using ComparatorType = typename HashTable::ComparatorType;
		using AllocatorType = typename HashTable::AllocatorType;

        using IteratorType = typename HashTable::IteratorType;
        using ConstIteratorType = typename HashTable::ConstIteratorType;

        using Self = UnorderedSetImpl<HashTable>;
    private:
        HashTable _impl;

    public:
		template<typename U>
        IteratorType find(const U& key) { return IteratorType(_impl.find(key), _impl); }

		template<typename U>
        IteratorType find(SizeType hash, const U& key) { return IteratorType(_impl.find(hash, key), _impl); }

		template<typename U>
        ConstIteratorType find(const U& key) const { return ConstIteratorType(_impl.find(key), _impl); }

		template<typename U>
        ConstIteratorType find(SizeType hash, const U& key) const { return ConstIteratorType(_impl.find(hash, key), _impl); }

        template<typename... Args>
        IteratorType insert(Args&&... args) { return IteratorType(_impl.insert(std::forward<Args>(args)...), _impl); }

        template<typename... Args>
        IteratorType insert(SizeType hash, Args&&... args) { return IteratorType(_impl.insert(hash, std::forward<Args>(args)...), _impl); }

        template<typename... Args>
        IteratorType insertUnchecked(Args&&... args) { return IteratorType(_impl.insertUnchecked(std::forward<Args>(args)...), _impl); }

        template<typename... Args>
        IteratorType insertUnchecked(SizeType hash, Args&&... args) { return IteratorType(_impl.insertUnchecked(hash, std::forward<Args>(args)...), _impl); }

        IteratorType erase(ConstIteratorType it) { return IteratorType(_impl.erase(it.bucket()), _impl); }

        template<typename... Args>
        ValueType& operator[](Args&&... args) {
            ValueType val(std::forward<Args>(args)...);
            return *_impl.insert(val);
        }

		void clear() { _impl.clear(); }

		constexpr void rehash(size_t newCapacity) { _impl.rehash(newCapacity); }

        constexpr bool empty() const { return _impl.empty(); }
        constexpr SizeType size() const { return _impl.size(); }
		constexpr SizeType capacity() const { return _impl.capacity(); }

        constexpr IteratorType begin() { return IteratorType(_impl.begin(), _impl); }
        constexpr IteratorType end() { return IteratorType(_impl.end(), _impl); }
        constexpr ConstIteratorType begin() const { return ConstIteratorType(_impl.begin(), _impl); }
        constexpr ConstIteratorType end() const { return ConstIteratorType(_impl.end(), _impl); }
        constexpr ConstIteratorType cbegin() const { return ConstIteratorType(_impl.begin(), _impl); }
        constexpr ConstIteratorType cend() const { return ConstIteratorType(_impl.end(), _impl); }

		constexpr float loadFactor() const { return _impl.loadFactor(); }
    };

    // template<typename Key, typename Val, typename Policy>
    // struct RobinHoodMapPolicyWrapper {
	// 	using HasherType = PairHasherWrapper<Key, Val, typename Policy::HasherType>;
	// 	using ComparatorType = PairComparatorWrapper<Key, Val, typename Policy::ComparatorType>;
    //     using AllocatorType = typename Policy::AllocatorType;
    //     using GrowthType = typename Policy::GrowthType;
    // };

    // template<typename Key, typename Val, typename Policy>
    // struct SwissMapPolicyWrapper {
	// 	using HasherType = PairHasherWrapper<Key, Val, typename Policy::HasherType>;
	// 	using ComparatorType = PairComparatorWrapper<Key, Val, typename Policy::ComparatorType>;
    //     using AllocatorType = typename Policy::AllocatorType;
    // };


    template<typename T>
    using DefaultRobinHoodPolicy = RobinHoodPolicy<xtd::hash::Hash<T>, DefaultEqualComparator<T>, xtd::allocators::AllocatorDefault, GrowthPowerOfTwo>;

    template<typename T>
    using DefaultSwissTablePolicy = SwissTablePolicy<xtd::hash::Hash<T>, DefaultEqualComparator<T>, xtd::allocators::AllocatorDefault>;

    template<typename T, typename Policy = DefaultSwissTablePolicy<T>>
    using SwissUnorderedSet = UnorderedSetImpl<SwissTable<T, Policy>>;
    template<typename T, typename Policy = DefaultRobinHoodPolicy<T>>
    using RobinHoodUnorderedSet = UnorderedSetImpl<RobinHoodTable<T, Policy>>;
    template<typename T, typename Policy = DefaultSwissTablePolicy<T>>
    using UnorderedSet = SwissUnorderedSet<T, Policy>;
}