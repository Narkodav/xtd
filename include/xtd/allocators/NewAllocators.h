#pragma once
#include <functional>
#include <stdint.h>
#include <new>
#include <type_traits>
#include <utility>

#include "xtd/allocators/Traits.h"

namespace xtd::allocators {
    struct AllocatorNew;

    // Allocator - Deallocator pairs are required to have this structure to work with types like UniquePtr (can also implement deallocate separately for NewAllocator)
    struct DeallocatorNew {
        using Allocator = AllocatorNew;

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

    struct AllocatorNew : public DeallocatorNew {
        using Deallocator = DeallocatorNew;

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
    struct TypedAllocatorNew;

    struct TypedDeallocatorNew {
        using Allocator = TypedAllocatorNew;
        template<typename T>
        constexpr inline void deallocate(T* ptr) noexcept { delete ptr; }
    };

    struct TypedAllocatorNew {
        using Deallocator = TypedDeallocatorNew;

        template<typename T, typename... Args>
        [[nodiscard]]
        constexpr inline std::pair<Deallocator, T*> allocate(Args&&... args) noexcept {
            return std::make_pair<Deallocator, T*>(Deallocator(), new T(std::forward<Args>(args)...));
        }
    };

    struct TypedArrayAllocatorNew;

    struct TypedArrayDeallocatorNew {
        using Allocator = TypedArrayAllocatorNew;
        template<typename T>
        constexpr inline void deallocate(T* ptr) noexcept { delete[] ptr; }
    };

    struct TypedArrayAllocatorNew {
        using Deallocator = TypedArrayDeallocatorNew;

        template<typename T, typename... Args>
        [[nodiscard]]
        constexpr inline std::pair<Deallocator, T*> allocate(size_t size, Args&&... args) noexcept {
            return std::make_pair<Deallocator, T*>(Deallocator(), new T[size](std::forward<Args>(args)...));
        }
    };

    static_assert(TypedDeallocatorT<TypedDeallocatorNew>);
    static_assert(TypedAllocatorT<TypedAllocatorNew>);
    static_assert(TypedDeallocatorT<TypedArrayDeallocatorNew>);
    static_assert(TypedArrayAllocatorT<TypedArrayAllocatorNew>);
}