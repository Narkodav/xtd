#pragma once
#include "xtd/containers/Traits.h"
#include "xtd/containers/Array.h"
#include "xtd/Macros.h"
#include "xtd/debug/Checks.h"
#include "xtd/memory/Lifetime.h"
#include "xtd/utility/Functions.h"
#include "xtd/allocators/Traits.h"
#include "xtd/simd/Functions.h"

#include <limits>
#include <bit>
#include <iostream>

namespace xtd::containers {

    template<typename T, typename Table>
	class SwissTableIteratorBase {
	public:
		using TableType = Table;
		using ValueType = T;
		using ConstValueType = const T;
		using PointerType = ValueType*;
		using ConstPointerType = const ValueType*;

		static constexpr std::byte _empty = static_cast<std::byte>(std::numeric_limits<uint8_t>::max()); 				// 0b11111111
		static constexpr std::byte _tombstone = static_cast<std::byte>(std::numeric_limits<uint8_t>::max() - 1); 		// 0b11111110
		static constexpr std::byte _sentinel = static_cast<std::byte>(std::numeric_limits<uint8_t>::max() - 2); 		// 0b11111101

	private:
		ValueType* _bucket;
		std::byte* _slot;

	public:
		constexpr SwissTableIteratorBase() noexcept = default;
		constexpr SwissTableIteratorBase(ValueType *bucket, TableType& table) noexcept 
			: _bucket(bucket), _slot(reinterpret_cast<std::byte*>(table.beginSlots()) + (_bucket - table.begin())) {
			while(*_slot > _sentinel) { ++_bucket; ++_slot; }
		}

		template <typename U, typename Ta>
		requires std::convertible_to<const U *, ValueType *> && std::convertible_to<const Ta *, TableType *>
		constexpr SwissTableIteratorBase(U *bucket, Ta& table) noexcept 
			: _bucket(bucket), _slot(reinterpret_cast<std::byte*>(table.beginSlots()) + (_bucket - table.begin())) {
			while(*_slot > _sentinel) { ++_bucket; ++_slot; }
		};

		template <typename U, typename Ta>
		requires std::convertible_to<const U *, ValueType *> && std::convertible_to<const Ta *, TableType *>
		constexpr SwissTableIteratorBase(SwissTableIteratorBase<U, Ta> it) noexcept : _bucket(it.bucket()), _slot(it.slot()) {};

		template <typename U, typename Ta>
		requires std::convertible_to<const U *, ValueType *> && std::convertible_to<const Ta *, TableType *>
		constexpr SwissTableIteratorBase operator=(SwissTableIteratorBase<U, Ta> it) noexcept {
			if(this == &it) return *this;
			_bucket = it.bucket();
			_slot = it.slot();
			return *this;
		};

		constexpr ConstValueType &operator*() const noexcept { return value(); }
		constexpr ConstValueType *operator->() const noexcept { return data(); }
		constexpr ValueType &operator*() noexcept { return value(); }
		constexpr ValueType *operator->() noexcept { return data(); }
		constexpr SwissTableIteratorBase &operator++() noexcept {
			++_bucket;
			++_slot;
			while(*_slot > _sentinel) { ++_bucket; ++_slot; }
			return *this;
		}
		constexpr SwissTableIteratorBase operator++(int) noexcept {
			SwissTableIteratorBase temp = *this;
			++_bucket;
			++_slot;
			while(*_slot > _sentinel) { ++_bucket; ++_slot; }
			return temp;
		}

		constexpr bool operator==(const SwissTableIteratorBase &other) const noexcept { return _bucket == other._bucket; }
		constexpr bool operator!=(const SwissTableIteratorBase &other) const noexcept { return _bucket != other._bucket; }
		constexpr bool operator<(const SwissTableIteratorBase &other) const noexcept { return _bucket < other._bucket; }
		constexpr bool operator<=(const SwissTableIteratorBase &other) const noexcept { return _bucket <= other._bucket; }
		constexpr bool operator>(const SwissTableIteratorBase &other) const noexcept { return _bucket > other._bucket; }
		constexpr bool operator>=(const SwissTableIteratorBase &other) const noexcept { return _bucket >= other._bucket; }
		constexpr PointerType data() noexcept { return _bucket; }
		constexpr ConstPointerType data() const noexcept { return _bucket; };
		constexpr ValueType& value() noexcept { return *_bucket; }
		constexpr ConstValueType& value() const noexcept { return *_bucket; };
		constexpr PointerType bucket() noexcept { return _bucket; }
		constexpr ConstPointerType bucket() const noexcept { return _bucket; };
		constexpr std::byte* slot() noexcept { return _slot; }
		constexpr const std::byte* slot() const noexcept { return _slot; };
	};

    template<typename H, typename C, xtd::allocators::AllocatorT A>
    struct SwissTablePolicy {
		using HasherType = H;
		using ComparatorType = C;
        using AllocatorType = A;
    };

	template<typename T, typename P, float _loadThreshold = 0.75f>
	class SwissTable {
		static_assert(_loadThreshold > 0 && _loadThreshold <= 1.0f, "_loadThreshold must be between 0 and 1 and cannot be exactly 0");
		static constexpr size_t _groupSize = sizeof(xtd::simd::I8x16);
        static constexpr size_t _initialCapacity = _groupSize;
		static constexpr size_t _initialGroupCapacity =_initialCapacity / _groupSize;

		static constexpr std::byte _empty = static_cast<std::byte>(std::numeric_limits<uint8_t>::max()); 			// 0b11111111
		static constexpr std::byte _tombstone = static_cast<std::byte>(std::numeric_limits<uint8_t>::max() - 1); 	// 0b11111110
		static constexpr std::byte _sentinel = static_cast<std::byte>(std::numeric_limits<uint8_t>::max() - 2); 	// 0b11111101

	public:
        using ValueType = T;
		using ConstValueType = const T;
        using SizeType = size_t;
        using PointerType = ValueType*;
		using ConstPointerType = const ValueType*;
		using BucketType = ValueType;
		using PolicyType = P;
        
        using HasherType = typename PolicyType::HasherType;
		using ComparatorType = typename PolicyType::ComparatorType;
		using AllocatorType = typename PolicyType::AllocatorType;

        using Self = SwissTable<ValueType, PolicyType, _loadThreshold>;
		using ConstSelf = const SwissTable<ValueType, PolicyType, _loadThreshold>;

		using IteratorType = SwissTableIteratorBase<ValueType, Self>;
		using ConstIteratorType = SwissTableIteratorBase<ConstValueType, ConstSelf>;

        struct Policy {
            XTD_NO_UNIQUE_ADDRESS HasherType hasher;
            XTD_NO_UNIQUE_ADDRESS ComparatorType comparator;
			XTD_NO_UNIQUE_ADDRESS AllocatorType alloc;
        };

	private:
		XTD_NO_UNIQUE_ADDRESS Policy _policy;
		PointerType _begin;
		PointerType _end;
        xtd::simd::I8x16* _slotsBegin;
		xtd::simd::I8x16* _slotsEnd;

		SizeType _size;
		SizeType _tombstoneCount;

	public:
		SwissTable() requires std::is_default_constructible_v<Policy> : _policy(), _begin(allocate(_initialCapacity)), _end(_begin + _initialCapacity), 
			_slotsBegin(allocateSlots(_initialGroupCapacity)),  _slotsEnd(_slotsBegin + _initialGroupCapacity),
			_size(0), _tombstoneCount(0) {}

		SwissTable(Policy&& policy) requires std::is_default_constructible_v<Policy> 
			: _policy(std::move(policy)), _begin(allocate(_initialCapacity)), _end(_begin + _initialCapacity), 
			_slotsBegin(allocateSlots(_initialGroupCapacity)),  _slotsEnd(_slotsBegin +_initialGroupCapacity),
			_size(0), _tombstoneCount(0) {}

		~SwissTable() {
			clear();
			deallocateSlots(_slotsBegin, _slotsEnd);
			deallocate(_begin, _end);
		}

		SwissTable(const SwissTable& other) requires std::is_default_constructible_v<Policy> 
			: _policy({policyTypeCopyConstruction<HasherType>(other._policy.hasher), 
				policyTypeCopyConstruction<ComparatorType>(other._policy.comparator), 
				policyTypeCopyConstruction<AllocatorType>(other._policy.alloc)}), 
			_begin(allocate(other.capacity())), _end(_begin + other.capacity()),
			_slotsBegin(allocateSlots(other.capacity() / _groupSize)),  _slotsEnd(_slotsBegin + other.capacity() / _groupSize),
			_size(other.size()), _tombstoneCount(other._tombstoneCount) {
			copyOther(other);
		}

		SwissTable& operator=(const SwissTable& other) {
			if(this == &other) return *this;
			clear();
			deallocateSlots(_slotsBegin, _slotsEnd);
			deallocate(_begin, _end);

			_tombstoneCount = other._tombstoneCount;
			_size = other.size();
			_begin = allocate(other.capacity());
			_end = _begin + other.capacity();
			_slotsBegin = allocateSlots(other.capacity() / _groupSize);
			_slotsEnd = _slotsBegin + other.capacity() / _groupSize;

			copyOther(other);
			return *this;
		}

		SwissTable(SwissTable&& other) requires std::is_default_constructible_v<Policy>  {
			_policy = std::exchange(other._policy, Policy());
			_begin = std::exchange(other._begin, other.allocate(_initialCapacity));
			_end = std::exchange(other._end, other._begin + _initialCapacity);
			_slotsBegin = std::exchange(other._slotsBegin, other.allocateSlots(_initialCapacity / _groupSize));
			_slotsEnd = std::exchange(other._slotsEnd, other._slotsBegin +_initialGroupCapacity);
			_tombstoneCount = std::exchange(other._tombstoneCount, 0);
			_size = std::exchange(other._size, 0);
		}

		SwissTable& operator=(SwissTable&& other) {
			if(this == &other) return *this;
			clear();
			deallocate(_begin, _end);
			deallocateSlots(_slotsBegin, _slotsEnd);

			_policy = std::exchange(other._policy, Policy());
			_begin = std::exchange(other._begin, other.allocate(_initialCapacity));
			_end = std::exchange(other._end, other._begin+ _initialCapacity);
			_slotsBegin = std::exchange(other._slotsBegin, other.allocateSlots(_initialCapacity / _groupSize));
			_slotsEnd = std::exchange(other._slotsEnd, other._slotsBegin +_initialGroupCapacity);
			_tombstoneCount = std::exchange(other._tombstoneCount, 0);
			_size = std::exchange(other._size, 0);

			return *this;
		}

		template<typename... Args>
		PointerType insert(Args&&... args) {
			ValueType value(std::forward<Args>(args)...);
			return findAndInsertImpl(value, _policy.hasher(value));
		}

		template<typename... Args>
		PointerType insert(SizeType hash, Args&&... args) {
			ValueType value(std::forward<Args>(args)...);
			XTD_DEBUG_VERIFY(hash == _policy.hasher(value), "Method was given an incorrect hash hint");
			return findAndInsertImpl(value, hash);
		}

		// These do not check duplicates, inserting duplicates is UB with these
		template<typename... Args>
		PointerType insertUnchecked(Args&&... args) {
			ValueType value(std::forward<Args>(args)...);
			XTD_DEBUG_VERIFY(find(value) == end(), "Value already exists in the table");
			return insertImpl(value, _policy.hasher(value));
		}

		template<typename... Args>
		PointerType insertUnchecked(SizeType hash, Args&&... args) {
			ValueType value(std::forward<Args>(args)...);
			XTD_DEBUG_VERIFY(hash == _policy.hasher(value), "Method was given an incorrect hash hint");
			XTD_DEBUG_VERIFY(find(hash, value) == end(), "Value already exists in the table");
			return insertImpl(value, hash);
		}

		template<typename Key>
		constexpr PointerType find(const Key& key) {
			return const_cast<PointerType>(std::as_const(*this).find(key));
		}

		template<typename Key>
		constexpr PointerType find(SizeType hash, const Key& key) {
			return const_cast<PointerType>(std::as_const(*this).find(key, hash));
		}

		template<typename Key>
		constexpr ConstPointerType find(const Key& key) const { return findImpl(key, _policy.hasher(key)); }
		template<typename Key>
		constexpr ConstPointerType find(const Key& key, SizeType hash) const  { 
			XTD_DEBUG_VERIFY(hash == _policy.hasher(key), "Method was given an incorrect hash hint");
			return findImpl(key, hash); 
		}
		
		constexpr PointerType erase(ConstPointerType it) { return eraseImpl(it); }

		void clear() {
			auto group = _slotsBegin;
			auto it = _begin;
			xtd::simd::I8x16 emptyThresholdMask(_empty);
			for(; group < _slotsEnd; it += 16, ++group) {
				uint32_t occupied = xtd::simd::movemask(xtd::simd::cmpgt(*group, emptyThresholdMask));
				while(occupied) {
					int i = std::countr_zero(occupied);
					auto ins = it + i;
					xtd::memory::destroyAt(ins);
					occupied &= occupied - 1u; //Clears lowest 1 bit
				}
			}
			std::memset(_slotsBegin, static_cast<uint8_t>(_empty), capacity());
			_tombstoneCount = 0;
			_size = 0;
		}

		constexpr void rehash(size_t newCapacity) {
			if(newCapacity == capacity()) return;
			else if(newCapacity >= _size) rehashImpl(xtd::utility::alignNextPowerOf2(newCapacity));
			else rehashImpl(_size);
		}

        constexpr bool empty() const { return _size == 0; }
        constexpr SizeType size() const { return _size; }
		constexpr SizeType capacity() const { return _end - _begin; }

        constexpr PointerType begin() { return _begin; }
        constexpr PointerType end() { return _end; }
        constexpr ConstPointerType begin() const { return _begin; }
        constexpr ConstPointerType end() const { return _end; }
        constexpr ConstPointerType cbegin() const { return _begin; }
        constexpr ConstPointerType cend() const { return _end; }

		constexpr auto beginSlots() { return _slotsBegin; }
        constexpr auto endSlots() { return _slotsEnd; }
        constexpr auto beginSlots() const { return _slotsBegin; }
        constexpr auto endSlots() const { return _slotsEnd; }
        constexpr auto cbeginSlots() const { return _slotsBegin; }
        constexpr auto cendSlots() const { return _slotsEnd; }

		constexpr float loadFactor() const { return static_cast<float>(_size) / static_cast<float>(capacity()); }
		constexpr float tombstoneFactor() const { return static_cast<float>(_size + _tombstoneCount) / static_cast<float>(capacity()); }

	private:
		inline void rehashImpl(SizeType newCap) {
			auto newBegin = allocate(newCap);
			auto newEnd = newBegin + newCap;
			auto newSlots = allocateSlots(newCap / _groupSize);
			auto newSlotsEnd = newSlots + newCap / _groupSize;
			auto group = _slotsBegin;
			auto it = _begin;

			xtd::simd::I8x16 emptyThresholdMask(_empty);
			for(; group < _slotsEnd; it += 16, ++group) {
				uint32_t occupied = xtd::simd::movemask(xtd::simd::cmpgt(*group, emptyThresholdMask));

				while(occupied) {
					int i = std::countr_zero(occupied);
					auto ins = it + i;
					auto hash = _policy.hasher(*ins);
					auto H1 = getH1(hash);
					auto H2 = getH2(hash);
					auto offset = (H1 & (newCap - 1)) / _groupSize;
					auto ideal = newSlots + offset;
					auto newIt = newBegin + offset * 16;
					insertLoop<false, false, false>(*ins, H2, ideal, newIt, newSlotsEnd, newSlots, newBegin, ideal, newSlotsEnd);
					xtd::memory::destroyAt(ins);
					occupied &= occupied - 1u; //Clears lowest 1 bit
				}
			}
			deallocateSlots(_slotsBegin, _slotsEnd);
			deallocate(_begin, _end);

			_tombstoneCount = 0;
			_slotsBegin = newSlots;
			_slotsEnd = newSlotsEnd;
			_begin = newBegin;
			_end = newEnd;
		}

		template<typename Key>
		inline ConstPointerType findImpl(const Key& key, SizeType hash) const {
			auto H1 = getH1(hash);
			auto H2 = getH2(hash);
			auto offset = (H1 & (capacity() - 1)) / _groupSize;
			auto ideal = _slotsBegin + offset;
			auto it = _begin + offset * 16;
			xtd::simd::I8x16 h2Mask(H2);
			return findLoop<false, Key>(key, h2Mask, ideal, it, _slotsEnd, ideal);
		}

		template<bool wrappedAround, typename Key>
		inline ConstPointerType findLoop(const Key& key, xtd::simd::I8x16 H2Mask, const xtd::simd::I8x16* group, ConstPointerType it, const xtd::simd::I8x16* end, const xtd::simd::I8x16* ideal) const {
			xtd::simd::I8x16 emptyMask(_empty);
			for(; group < end; ++group, it += 16) {
				uint32_t matches = xtd::simd::movemask(xtd::simd::cmpeq(*group, H2Mask));
				while (matches) {
					int i = std::countr_zero(matches);
					auto ptr = it + i;
					if (_policy.comparator(*ptr, key)) return ptr;
					matches &= matches - 1u; //Clears lowest 1 bit
				}

				if (xtd::simd::movemask(xtd::simd::cmpeq(*group, emptyMask))) return _end;
			}
			if constexpr(!wrappedAround) {
				return findLoop<true, Key>(key, H2Mask, _slotsBegin, _begin, ideal, ideal);
			}
			else {
				return _end;
			}
		}

		inline PointerType insertImpl(ValueType& val, SizeType hash) {
			if(loadFactor() >= _loadThreshold) rehashImpl(capacity() * 2);
			if(tombstoneFactor() >= _loadThreshold) rehashImpl(capacity());
			auto H1 = getH1(hash);
			auto H2 = getH2(hash);
			auto offset = (H1 & (capacity() - 1)) / _groupSize;
			auto ideal = _slotsBegin + offset;
			auto it = _begin + offset * 16;
			return insertLoop<false>(val, H2, ideal, it, _slotsEnd, _slotsBegin, _begin, ideal, _slotsEnd);
		}

		template<bool wrappedAround, bool checkTombstone = true , bool incrSize = true>
		inline PointerType insertLoop(ValueType& val, std::byte H2, xtd::simd::I8x16* group, PointerType it, xtd::simd::I8x16* end, 
			xtd::simd::I8x16* slotsBegin, PointerType begin, xtd::simd::I8x16* ideal, xtd::simd::I8x16* slotsEnd) {
			xtd::simd::I8x16 zeroMask(0);
			for(; group < end; ++group, it += 16) {
				uint32_t unoccupied = xtd::simd::movemask(xtd::simd::cmpgt(zeroMask, *group));
				if(unoccupied) {
					int i = std::countr_zero(unoccupied);
					auto ins = it + i;
					auto byte = reinterpret_cast<std::byte*>(group) + i;
					if constexpr(checkTombstone) {
						if(*byte == _tombstone) --_tombstoneCount;
					}
					*byte = H2;
					xtd::memory::moveOrCopyTo(ins, val);
					if constexpr(incrSize) {
						++_size;
					}
					return ins;
				}
			}
			if constexpr(!wrappedAround) {
				return insertLoop<true, checkTombstone, incrSize>(val, H2, slotsBegin, begin, ideal, slotsBegin, begin, ideal, slotsEnd);
			}
			else {
				return _end;
			}
		}

		inline PointerType findAndInsertImpl(ValueType& val, SizeType hash) {
			// we cannot defer these decisions because rehash invalidates return iterators
			if(loadFactor() >= _loadThreshold) rehashImpl(capacity() * 2);
			if(tombstoneFactor() >= _loadThreshold) rehashImpl(capacity());
			auto H1 = getH1(hash);
			auto H2 = getH2(hash);
			auto offset = (H1 & (capacity() - 1)) / _groupSize;
			auto ideal = _slotsBegin + offset;
			auto it = _begin + offset * 16;
			xtd::simd::I8x16 H2Mask(H2);
			return findAndInsertLoop<false>(val, H2Mask, ideal, it, _slotsEnd, _slotsBegin, _begin, ideal, _slotsEnd);
		}

		template<bool wrappedAround, bool firstUnoccupiedSet = false>
		inline PointerType findAndInsertLoop(ValueType& val, xtd::simd::I8x16 H2Mask, xtd::simd::I8x16* group, PointerType it, 
			xtd::simd::I8x16* end, xtd::simd::I8x16* slotsBegin, PointerType begin, xtd::simd::I8x16* ideal, xtd::simd::I8x16* slotsEnd, size_t firstUnoccupied = 0) {
			xtd::simd::I8x16 emptyMask(_empty);
			xtd::simd::I8x16 tombstoneMask(_tombstone);
			for(; group < end; ++group, it += 16) {
				uint32_t empties = xtd::simd::movemask(xtd::simd::cmpeq(emptyMask, *group));
				uint32_t tombstones = xtd::simd::movemask(xtd::simd::cmpeq(tombstoneMask, *group));
				uint32_t unoccupied = tombstones | empties;
				uint32_t match = xtd::simd::movemask(xtd::simd::cmpeq(H2Mask, *group));
				while(match) {
					int i = std::countr_zero(match);
					auto ins = it + i;
					if(_policy.comparator(*ins, val)) {
						if constexpr(std::is_move_assignable_v<decltype(*ins)>) {
							*ins = std::move(val);
						}
						else if constexpr (std::is_move_constructible_v<decltype(*ins)>) {
							xtd::memory::destroyAt(ins);
							xtd::memory::moveTo(ins, val);
						}
						else if constexpr(std::is_copy_assignable_v<decltype(*ins)>) {
							*ins = val;
						}
						else if constexpr(std::is_copy_constructible_v<decltype(*ins)>) {
							xtd::memory::destroyAt(ins);
							xtd::memory::copyTo(ins, val);
						}
						return ins;
					}
					match &= match - 1u;
				}
				if constexpr (!firstUnoccupiedSet) {
					if(unoccupied) {
						firstUnoccupied = std::countr_zero(unoccupied) + (it - begin);
						if(empties) {
							auto ins = begin + firstUnoccupied;
							auto byte = reinterpret_cast<std::byte*>(slotsBegin) + firstUnoccupied;
							if(*byte == _tombstone) --_tombstoneCount;
							*byte = *reinterpret_cast<std::byte*>(&H2Mask);
							xtd::memory::moveOrCopyTo(ins, val);
							++_size;
							return ins;
						}
						return findAndInsertLoop<wrappedAround, true>(
							val, H2Mask, group + 1, it + 16, end, slotsBegin, begin, ideal, slotsEnd,
							firstUnoccupied);
					}
				}
				else {
					//At the end of lookup chain
					if(empties) {
						auto ins = begin + firstUnoccupied;
						auto byte = reinterpret_cast<std::byte*>(slotsBegin) + firstUnoccupied;
						if(*byte == _tombstone) --_tombstoneCount;
						*byte = *reinterpret_cast<std::byte*>(&H2Mask);
						xtd::memory::moveOrCopyTo(ins, val);
						++_size;
						return ins;
					}
				}
			}
			if constexpr(!wrappedAround) {
				return findAndInsertLoop<true, firstUnoccupiedSet>(
					val, H2Mask, slotsBegin, begin, ideal, 
					slotsBegin, begin, ideal, slotsEnd, firstUnoccupied);
			}
			else {
				return _end;
			}
		}

		inline PointerType eraseImpl(ConstPointerType it) {
			--_size;
			auto offset = (it - _begin);
			auto mutableIt = _begin + offset;
			auto group = _slotsBegin + (offset / _groupSize);
			auto slot = reinterpret_cast<std::byte*>(_slotsBegin) + offset;
			xtd::simd::I8x16 emptyMask(_empty);
			uint32_t empties = xtd::simd::movemask(xtd::simd::cmpeq(*group, emptyMask));
			if(empties) *slot = _empty;
			else {
				*slot = _tombstone;
				++_tombstoneCount;
			}
			
			xtd::memory::destroyAt(mutableIt);
			return mutableIt;
		}

		static inline std::byte getH2(SizeType hash) {
			constexpr const SizeType mask = ((SizeType(1) << 7) - 1);
			return static_cast<std::byte>(hash & mask);
		}

		static inline SizeType getH1(SizeType hash) { return hash >> 7; }
		inline PointerType allocate(SizeType size) { return reinterpret_cast<PointerType>(_policy.alloc.allocate(size * sizeof(ValueType), alignof(ValueType))); }
		inline void deallocate(PointerType begin, PointerType end) { _policy.alloc.deallocate(begin, (end - begin) * sizeof(ValueType), alignof(ValueType)); }

		inline xtd::simd::I8x16* allocateSlots(SizeType size) {
			auto bytes = size * sizeof(xtd::simd::I8x16) + sizeof(std::byte);
			auto slots = reinterpret_cast<xtd::simd::I8x16*>(_policy.alloc.allocate(bytes, alignof(xtd::simd::I8x16)));
			std::memset(slots, static_cast<uint8_t>(_empty), bytes);
			(*reinterpret_cast<std::byte*>(slots + size)) = _sentinel;
			return slots;
		}

		inline void deallocateSlots(xtd::simd::I8x16* begin, xtd::simd::I8x16* end) {
			_policy.alloc.deallocate(begin, (end - begin) * sizeof(xtd::simd::I8x16) + sizeof(std::byte), alignof(xtd::simd::I8x16));
		}

		void copyOther(const SwissTable& other) {
			auto it = _begin;
			auto itOther = other._begin;
			auto group = _slotsBegin;
			auto groupOther = other._slotsBegin;
			xtd::simd::I8x16 emptyThresholdMask(_empty);
			for(; group < _slotsEnd; it += 16, itOther += 16, ++group, ++groupOther) {
				*group = *groupOther;
				uint32_t occupied = xtd::simd::movemask(xtd::simd::cmpgt(*group, emptyThresholdMask));
				while(occupied) {
					int i = std::countr_zero(occupied);
					auto dst = it + i;
					auto src = itOther + i;
					xtd::memory::copyTo(dst, *src);
					occupied &= occupied - 1u; //Clears lowest 1 bit
				}
			}
		}
	};
}