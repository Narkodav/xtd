#pragma once
#include "xtd/StdHeaders.h"

#include "xtd/allocators/DefaultAllocators.h"

namespace xtd::allocators {
    struct AllocatorDefault;

    // Allocator - Deallocator pairs are required to have this structure to work with types like UniquePtr (can also implement deallocate separately for DefaultAllocator)
    struct DeallocatorDefault {
        using Allocator = AllocatorDefault;

        template<typename T = void>
        constexpr inline void deallocate(T* ptr, size_t size, size_t align) noexcept {
            if constexpr (std::same_as<T, void>) {
                // void: runtime only, since void* can't be used in constant evaluation
                ::operator delete(ptr, size, std::align_val_t(align));
            } else {
                if (std::is_constant_evaluated()) {
                    std::allocator<T>().deallocate(ptr, size);
                } else {
                    ::operator delete(ptr, size * sizeof(T), std::align_val_t(align));
                }
            }
        }
    };

    struct AllocatorDefault : public DeallocatorDefault {
        using Deallocator = DeallocatorDefault;

        template<typename T = void>
        [[nodiscard]] constexpr T* allocate(size_t size, size_t align) noexcept {
            if constexpr (std::same_as<T, void>) {
                return ::operator new(size, std::align_val_t(align), std::nothrow);
            } else {
                if (std::is_constant_evaluated()) {
                    return std::allocator<T>().allocate(size);
                } else {
                    return reinterpret_cast<T*>(::operator new(size * sizeof(T), std::align_val_t(align), std::nothrow));
                }
            }
        }

        constexpr Deallocator deallocator() const noexcept { return {}; }
    };

    // Allocates AND constructs the objects and returns a potentially stateful deallocator
    // Custom polymorphic allocators either need dynamic_cast, which requires RTTI, or must be able to reconstruct the original pointer from a Base pointer
    // Or keep the original pointer in a custom deleter
    // Or have an allocator that can deallocate using interior pointers of an allocated block
    struct TypedAllocatorDefault;

    struct TypedDeallocatorDefault {
        using Allocator = TypedAllocatorDefault;
        template<typename T>
        constexpr inline void deallocate(T* ptr) noexcept { delete ptr; }
    };

    struct TypedAllocatorDefault {
        using Deallocator = TypedDeallocatorDefault;

        template<typename T, typename... Args>
        [[nodiscard]]
        constexpr inline std::pair<Deallocator, T*> allocate(Args&&... args) noexcept {
            return std::make_pair<Deallocator, T*>(Deallocator(), new T(std::forward<Args>(args)...));
        }
    };

    struct TypedArrayAllocatorDefault;

    struct TypedArrayDeallocatorDefault {
        using Allocator = TypedArrayAllocatorDefault;
        template<typename T>
        constexpr inline void deallocate(T* ptr) noexcept { delete[] ptr; }
    };

    struct TypedArrayAllocatorDefault {
        using Deallocator = TypedArrayDeallocatorDefault;

        template<typename T, typename... Args>
        [[nodiscard]]
        constexpr inline std::pair<Deallocator, T*> allocate(size_t size, Args&&... args) noexcept {
            return std::make_pair<Deallocator, T*>(Deallocator(), new T[size](std::forward<Args>(args)...));
        }
    };

    static_assert(TypedDeallocatorT<TypedDeallocatorDefault>);
    static_assert(TypedAllocatorT<TypedAllocatorDefault>);
    static_assert(TypedDeallocatorT<TypedArrayDeallocatorDefault>);
    static_assert(TypedArrayAllocatorT<TypedArrayAllocatorDefault>);
}