#pragma once
#include "xtd/StdHeaders.h"

#include "xtd/containers/Traits.h"
#include "xtd/containers/Slot.h"
#include "xtd/Macros.h"
#include "xtd/debug/Checks.h"
#include "xtd/utility/Functions.h"
#include "xtd/allocators/Traits.h"

namespace xtd::containers {

    template<typename T, typename Table>
	class RobinHoodIteratorBase {
	public:
		using TableType = Table;
		using BucketType = T;
		using ValueType = typename BucketType::ValueType;
		using ConstValueType = typename BucketType::ConstValueType;
		using PointerType = ValueType*;
		using ConstPointerType = const ValueType*;

	private:
		BucketType* _bucket;

	public:
		constexpr RobinHoodIteratorBase() noexcept = default;
		constexpr RobinHoodIteratorBase(BucketType *bucket, TableType&) noexcept : _bucket(bucket) {
			while(_bucket->unoccupied()) ++_bucket;
		}

		template <typename U, typename Ta>
		requires std::convertible_to<const U *, BucketType *> && std::convertible_to<const Ta *, TableType *>
		constexpr RobinHoodIteratorBase(U *bucket, Ta&) noexcept : _bucket(bucket) {
			while(_bucket->unoccupied()) ++_bucket;
		};

		template <typename U, typename Ta>
		requires std::convertible_to<const U *, BucketType *> && std::convertible_to<const Ta *, TableType *>
		constexpr RobinHoodIteratorBase(RobinHoodIteratorBase<U, Ta> it) noexcept : _bucket(it.bucket()) {};

		template <typename U, typename Ta>
		requires std::convertible_to<const U *, BucketType *> && std::convertible_to<const Ta *, TableType *>
		constexpr RobinHoodIteratorBase& operator=(RobinHoodIteratorBase<U, Ta> it) noexcept {
			if(this == &it) return *this;
			_bucket = it.bucket();
			return *this;
		};

		constexpr decltype(auto) operator*() const noexcept { return value(); }
		constexpr decltype(auto) operator->() const noexcept { return data(); }
		constexpr decltype(auto) operator*() noexcept { return value(); }
		constexpr decltype(auto) operator->() noexcept { return data(); }
		constexpr RobinHoodIteratorBase& operator++() noexcept {
			++_bucket;
			while(_bucket->unoccupied()) ++_bucket;
			return *this;
		}
		constexpr RobinHoodIteratorBase operator++(int) noexcept {
			RobinHoodIteratorBase temp = *this;
			++_bucket;
			while(_bucket->unoccupied()) ++_bucket;
			return temp;
		}

		constexpr bool operator==(const RobinHoodIteratorBase &other) const noexcept { return _bucket == other._bucket; }
		constexpr bool operator!=(const RobinHoodIteratorBase &other) const noexcept { return _bucket != other._bucket; }
		constexpr bool operator<(const RobinHoodIteratorBase &other) const noexcept { return _bucket < other._bucket; }
		constexpr bool operator<=(const RobinHoodIteratorBase &other) const noexcept { return _bucket <= other._bucket; }
		constexpr bool operator>(const RobinHoodIteratorBase &other) const noexcept { return _bucket > other._bucket; }
		constexpr bool operator>=(const RobinHoodIteratorBase &other) const noexcept { return _bucket >= other._bucket; }
		constexpr decltype(auto) data() noexcept { return _bucket->data.data(); }
		constexpr decltype(auto) data() const noexcept { return _bucket->data.data(); };
		constexpr decltype(auto) value() noexcept { return _bucket->data.value(); }
		constexpr decltype(auto) value() const noexcept { return _bucket->data.value(); };
		constexpr decltype(auto) bucket() noexcept { return _bucket; }
		constexpr decltype(auto) bucket() const noexcept { return _bucket; };
	};

	template<typename S>
	struct RobinHoodSentinelBucket {
		using SizeType = S;
		static inline const S _sentinel = std::numeric_limits<S>::max() - 1;
		S distance;
		bool sentinel() const { return distance == _sentinel; }
		void setSentinel() { this->distance = _sentinel; }
	};

	template<typename T, typename S>
	struct RobinHoodBucket : RobinHoodSentinelBucket<S> {
		using ValueType = T;
		using ConstValueType = const T;
		using SizeType = S;
		static inline const S _unoccupied = std::numeric_limits<S>::max();
		Slot<T> data;
		S hash;
		bool unoccupied() const { return this->distance == _unoccupied; }
		bool occupied() const { return this->distance != _unoccupied; }
		void setUnoccupied() { this->distance = _unoccupied; }
		void setDistance(S d) { this->distance = d; }
	};

    template<typename H, typename C, xtd::allocators::AllocatorT A, GrowthStrategyT G>
    struct RobinHoodPolicy {
		using HasherType = H;
		using ComparatorType = C;
        using AllocatorType = A;
        using GrowthType = G;
    };

	template<typename T, typename P, size_t initialCapacity = 16, float loadThreshold = 0.9f>
	class RobinHoodTable {
		static_assert(loadThreshold > 0 && loadThreshold <= 1.0f, "loadThreshold must be between 0 and 1 and cannot be exactly 0");
		static_assert(initialCapacity > 0, "initialCapacity must be greater than 0");
		
	public:
        using ValueType = T;
        using SizeType = size_t;
        using PointerType = ValueType*;
		using BucketType = RobinHoodBucket<T, size_t>;
		using SentinelBucketType = RobinHoodSentinelBucket<size_t>;

        using PolicyType = P;
        using HasherType = typename PolicyType::HasherType;
		using ComparatorType = typename PolicyType::ComparatorType;
		using AllocatorType = typename PolicyType::AllocatorType;
		using GrowthType = typename PolicyType::GrowthType;

		using Self = RobinHoodTable<ValueType, PolicyType, initialCapacity, loadThreshold>;

		using IteratorType = RobinHoodIteratorBase<BucketType, Self>;
		using ConstIteratorType = RobinHoodIteratorBase<const BucketType, const Self>;

        struct Policy {
            XTD_NO_UNIQUE_ADDRESS HasherType hasher;
            XTD_NO_UNIQUE_ADDRESS ComparatorType comparator;
			XTD_NO_UNIQUE_ADDRESS AllocatorType alloc;
			XTD_NO_UNIQUE_ADDRESS GrowthType growth;
        };

	private:
		XTD_NO_UNIQUE_ADDRESS Policy _policy;
		BucketType* _begin;
		BucketType* _end;
		SizeType _size;

	public:
		RobinHoodTable() requires std::is_default_constructible_v<Policy> : _policy(), _begin(allocate(initialCapacity)), _end(_begin + initialCapacity), _size(0) {}
		RobinHoodTable(Policy&& policy) requires std::is_default_constructible_v<Policy> 
			: _policy(std::move(policy)), _begin(allocate(initialCapacity)), _end(_begin + initialCapacity), _size(0) {}

		~RobinHoodTable() {
			clear();
			deallocate(_begin, _end);
		}

		RobinHoodTable(const RobinHoodTable& other) requires std::is_default_constructible_v<Policy> 
			: _policy({policyTypeCopyConstruction<HasherType>(other._policy.hasher), 
				policyTypeCopyConstruction<ComparatorType>(other._policy.comparator), 
				policyTypeCopyConstruction<AllocatorType>(other._policy.alloc), 
				policyTypeCopyConstruction<GrowthType>(other._policy.growth)}), 
			_begin(allocate(other.capacity())), _end(_begin + other.capacity()), _size(other.size()) {
			copyOther(other);
		}

		RobinHoodTable& operator=(const RobinHoodTable& other) {
			if(this == &other) return *this;
			_policy = {policyTypeCopyConstruction<HasherType>(other._policy.hasher), 
				policyTypeCopyConstruction<ComparatorType>(other._policy.comparator), 
				policyTypeCopyConstruction<AllocatorType>(other._policy.alloc), 
				policyTypeCopyConstruction<GrowthType>(other._policy.growth)};
			clear();
			deallocate(_begin, _end);

			_size = other.size();
			_begin = allocate(other.capacity());
			_end = _begin + other.capacity();

			copyOther(other);
			return *this;
		}

		RobinHoodTable(RobinHoodTable&& other) requires std::is_default_constructible_v<Policy> : 
			_policy(std::exchange(other._policy, Policy())),
			_begin(std::exchange(other._begin, other.allocate(initialCapacity))),
			_end(std::exchange(other._end, other._begin + initialCapacity)),
			_size(std::exchange(other._size, 0)) {}

		RobinHoodTable& operator=(RobinHoodTable&& other) {
			if(this == &other) return *this;
			clear();
			deallocate(_begin, _end);

			_policy = std::exchange(other._policy, Policy());
			_begin = std::exchange(other._begin, other.allocate(initialCapacity));
			_end = std::exchange(other._end, other._begin + initialCapacity);
			_size = std::exchange(other._size, 0);

			return *this;
		}

		template<typename... Args>
		BucketType* insert(Args&&... args) {
			ValueType value(std::forward<Args>(args)...);
			return findAndInsertImpl(value, _policy.hasher(value));
		}

		template<typename... Args>
		BucketType* insert(SizeType hash, Args&&... args) {
			ValueType value(std::forward<Args>(args)...);
			XTD_DEBUG_VERIFY(hash == _policy.hasher(value), "Method was given an incorrect hash hint");
			return findAndInsertImpl(value, hash);
		}

		template<typename... Args>
		BucketType* insertUnchecked(Args&&... args) {
			ValueType value(std::forward<Args>(args)...);
			XTD_DEBUG_VERIFY(find(value) == end(), "Value already exists in the table");
			return insertImpl(value, _policy.hasher(value));
		}

		template<typename... Args>
		BucketType* insertUnchecked(SizeType hash, Args&&... args) {
			ValueType value(std::forward<Args>(args)...);
			XTD_DEBUG_VERIFY(hash == _policy.hasher(value), "Method was given an incorrect hash hint");
			XTD_DEBUG_VERIFY(find(hash, value) == end(), "Value already exists in the table");
			return insertImpl(value, hash);
		}

		template<typename U>
		constexpr BucketType* find(const U& value) {
			return const_cast<BucketType*>(std::as_const(*this).find(value));
		}

		template<typename U>
		constexpr BucketType* find(SizeType hash, const U& value) {
			return const_cast<BucketType*>(std::as_const(*this).find(hash, value));
		}

		template<typename Key>
		constexpr const BucketType* find(const Key& key) const { return findImpl(key, _policy.hasher(key)); }
		template<typename Key>
		constexpr const BucketType* find(SizeType hash, const Key& key) const  { 
			XTD_DEBUG_VERIFY(hash == _policy.hasher(key), "Method was given an incorrect hash hint");
			return findImpl(key, hash); 
		}
		

		constexpr BucketType* erase(const BucketType* it) {
			XTD_DEBUG_VERIFY(it >= begin() && it < end(), "Iterator doesn't belong to this table");
			return eraseImpl(it);
		}

		void clear() {
			//if(_size == 0) return;
			for(auto it = _begin; it < _end; ++it) {
				if(it->occupied()) {
					it->data.destroy();
					it->setUnoccupied();
				}
			}
			_size = 0;
		}

		constexpr void rehash(size_t newCapacity) {
			newCapacity = std::max(initialCapacity, newCapacity);
			if(newCapacity == capacity()) return;
			else if(newCapacity >= _size) rehashImpl(newCapacity);
			else rehashImpl(std::max(initialCapacity, _size));
		}

        constexpr bool empty() const noexcept { return _size == 0; }
        constexpr SizeType size() const noexcept { return _size; }
		constexpr SizeType capacity() const noexcept { return _end - _begin; }

        constexpr BucketType* begin() noexcept { return _begin; }
        constexpr BucketType* end() noexcept { return _end; }
        constexpr const BucketType* begin() const noexcept { return _begin; }
        constexpr const BucketType* end() const noexcept { return _end; }
        constexpr const BucketType* cbegin() const noexcept { return _begin; }
        constexpr const BucketType* cend() const noexcept { return _end; }

		constexpr float loadFactor() const { return static_cast<float>(_size) / static_cast<float>(capacity()); }

	private:
		constexpr void rehashImpl(size_t newCapacity) {
			BucketType* newBegin = allocate(newCapacity);
			BucketType* newEnd = newBegin + newCapacity;

			for(BucketType* it = _begin; it < _end; ++it) {
				if(it->occupied()) {
					SizeType hash = it->hash;
					auto ideal = newBegin + (hash % newCapacity);
					auto tmp = ideal;
					SizeType distance = 0;
					insertLoop<false, true, false>(*(it->data), distance, it->hash, tmp, newBegin, newEnd, ideal);
					it->data.destroy();
				}
			}
			
			deallocate(_begin, _end);
			_begin = newBegin;
			_end = newEnd;
			sentinel()->setSentinel();
		}

		constexpr inline BucketType* insertImpl(ValueType& value, SizeType hash) {
			if(loadFactor() >= loadThreshold) {
				rehashImpl(_policy.growth.grow(capacity()));
			}
			auto ideal = _begin + (hash % capacity());
			auto it = ideal;
			SizeType distance = 0;
			// insert loop cannot fail because capacity is guaranteed to be present
			return insertLoop<false>(value, distance, hash, it, _begin, _end, ideal);
		}

		constexpr inline BucketType* findAndInsertImpl(ValueType& value, SizeType hash) {
			if(loadFactor() >= loadThreshold) {
				rehashImpl(_policy.growth.grow(capacity()));
			}
			auto ideal = _begin + (hash % capacity());
			auto it = ideal;
			SizeType distance = 0;
			// insert loop cannot fail because capacity is guaranteed to be present
			return insertLoop<true>(value, distance, hash, it, _begin, _end, ideal);
		}

		template<bool checkUnique, bool firstInsert = true, bool incSize = true, bool firstHalf = true>
		constexpr inline BucketType* insertLoop(ValueType& value, SizeType& distance, SizeType& hash, BucketType*& it, BucketType* begin, BucketType* end, BucketType* ideal) {
			for(; it < end; ++it, ++distance) {
				if(it->unoccupied()) {
					it->distance = distance;
					it->hash = hash;
					it->data.moveOrCopy(value);
					if constexpr(incSize) { ++_size; }
					return it;
				}
				if constexpr (checkUnique) {
					if(it->hash == hash && _policy.comparator(it->data.value(), value)) {
						it->data.destroy();
						it->data.moveOrCopy(value);
						return it;
					}
				}
				if(it->distance < distance) {
					xtd::utility::swap(it->distance, distance);
					xtd::utility::swap(it->hash, hash);
					xtd::utility::swap(it->data.value(), value);
					if constexpr (firstInsert) {
						auto ret = it;
						++it;
						++distance;
						insertLoop<false, false, incSize, firstHalf>(value, distance, hash, it, begin, end, ideal);
						return ret;
					}
					else {
						continue;
					}
				}
			}
			if constexpr (firstHalf) {
				it = begin;
				return insertLoop<checkUnique, firstInsert, incSize, false>(value, distance, hash, it, begin, ideal, ideal);
			} else {
				return _end;
			}
		}

		template<typename Key>
		constexpr const BucketType* findImpl(const Key& key, SizeType hash) const {
			auto ideal = _begin + (hash % capacity());
			return findLoop<Key, true>(key, hash, 0, ideal, _end, ideal);
		}

		template<typename Key, bool firstPass>
		constexpr inline const BucketType* findLoop(const Key& key, SizeType hash, SizeType distance, const BucketType* it, const BucketType* end, const BucketType* ideal) const {
			for(; it < end; ++it, ++distance) {
				if(it->unoccupied() || it->distance < distance) return _end;
				if(it->hash == hash && _policy.comparator(key, it->data.value())) return it;
			}
			if constexpr(firstPass) {
				it = _begin;
				return findLoop<Key, false>(key, hash, distance, it, ideal, ideal);
			} else {
				return _end;
			}
		}

		constexpr BucketType* eraseImpl(const BucketType* it) {
			--_size;
			// Const cast is safe since we have an assert in erase that the iterator belongs to the table and the table itself is not const
			BucketType* start = const_cast<BucketType*>(it);
			eraseLoop<true>(start, _end - 1, start);
			return start;
		}

		template<bool firstPass>
		constexpr inline BucketType* eraseLoop(BucketType* it, BucketType* end, BucketType* border) {
			for(;it < end; ++it) {
				auto next = it + 1;
				if(next->unoccupied() || next->distance == 0) {
					it->data.destroy();
					it->setUnoccupied();
					return next;
				}
				it->distance = next->distance - 1;
				it->hash = next->hash;
				it->data.destroy();
				it->data.moveOrCopy(next->data.value());
			}
			if constexpr(firstPass) {
				auto next = _begin;
				if(next->unoccupied() || next->distance == 0) {
					it->data.destroy();
					it->setUnoccupied();
					return next;
				}
				it->distance = next->distance - 1;
				it->hash = next->hash;
				it->data.destroy();
				it->data.moveOrCopy(next->data.value());
				return eraseLoop<false>(_begin, border, border);
			} else {
				return _end;
			}
		}

		BucketType* allocate(SizeType size) {
			auto byteSize = size * sizeof(BucketType) + sizeof(SentinelBucketType);
			auto data = reinterpret_cast<BucketType*>(_policy.alloc.allocate(byteSize, alignof(BucketType)));
			std::memset(data, std::numeric_limits<uint8_t>::max(), byteSize);
			reinterpret_cast<SentinelBucketType*>(data + size)->setSentinel();
			return data;
		}

		void deallocate(BucketType* begin, BucketType* end) {
			_policy.alloc.deallocate(begin, (end - begin) * sizeof(BucketType) + sizeof(SentinelBucketType), alignof(BucketType));
		}

		SentinelBucketType* sentinel() { return static_cast<SentinelBucketType*>(_end); }
		const SentinelBucketType* sentinel() const { return static_cast<const SentinelBucketType*>(_end); }

		void copyOther(const RobinHoodTable& other) {
			auto it = _begin;
			auto itOther = other._begin;
			for(; it < _end; ++it, ++itOther) {
				if(itOther->occupied()) {
					it->hash = itOther->hash;
					it->distance = itOther->distance;
					it->data.copy(itOther->data.value());
				}
			}
		}
	};
}