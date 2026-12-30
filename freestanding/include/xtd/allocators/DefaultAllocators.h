#pragma once
#include "xtd/StdHeaders.h"
#include "xtd/allocators/Traits.h"


// Default allocator presets.
//
// To enable them, provide <xtd/config/DefaultAllocator.hpp> on the include path,
// defining the names below (as classes or `using` aliases) in xtd::allocators.
// Without it they stay incomplete: code fails only if it actually uses a default.
//
// All functions are noexcept. Allocators and deallocators must be movable, and
// a deallocator must be able to free anything its allocator returned.
//
// 1. Raw memory (no construction or destruction)
//
//    struct DeallocatorDefault {
//        using Allocator = AllocatorDefault;
//        template<typename T = void>
//        constexpr void deallocate(T* ptr, size_t size, size_t align) noexcept;
//    };
//
//    struct AllocatorDefault {            // usually derives from DeallocatorDefault
//        using Deallocator = DeallocatorDefault;
//        template<typename T = void>
//        [[nodiscard]] constexpr T* allocate(size_t size, size_t align) noexcept;
//        constexpr Deallocator deallocator() const noexcept;
//        // plus deallocate(), same signature as above
//    };
//
//    size:  bytes if T is void, otherwise the number of T objects.
//    align: a power of two; for typed calls, at least alignof(T).
//    allocate returns nullptr on failure.
//    deallocate gets the same T, size and align that were used to allocate,
//    and must accept nullptr.
//
// 2. Single object (allocates AND constructs)
//
//    struct TypedDeallocatorDefault {
//        using Allocator = TypedAllocatorDefault;
//        template<typename T>
//        constexpr void deallocate(T* ptr) noexcept;     // destroys and frees
//    };
//
//    struct TypedAllocatorDefault {
//        using Deallocator = TypedDeallocatorDefault;
//        template<typename T, typename... Args>
//        [[nodiscard]] constexpr std::pair<Deallocator, T*>
//        allocate(Args&&... args) noexcept;              // nullptr on failure
//    };
//
//    Deleting through a Base pointer: a custom allocator must be able to recover
//    the original pointer without relying on RTTI (store it in the deallocator,
//    or support freeing by interior pointer). 
//    Alternatively don't use runtime polymorphism with non conforming allocators.
//
// 3. Arrays
//
//    Same as 2, named TypedArrayAllocatorDefault / TypedArrayDeallocatorDefault,
//    except: allocate(size_t count, Args&&... args), and deallocate destroys
//    all elements.
//
// Constant evaluation: containers used in constexpr code need allocators that
// work there, e.g. via std::allocator or new-expressions.

//provide xtd/config/DefaultAllocators.h or xtd/config/DefaultAllocators.hpp or implement the allocators below
#if __has_include(<xtd/config/DefaultAllocators.h>)
    #include <xtd/config/DefaultAllocators.h>
#elif __has_include(<xtd/config/DefaultAllocators.hpp>)
    #include <xtd/config/DefaultAllocators.h>
#else
namespace xtd::allocators {
    // intentionally incomplete

    // Allocates a memory chunk
    struct AllocatorDefault;
    struct DeallocatorDefault;

    // Allocates AND constructs the objects and returns a potentially stateful deallocator
    // Custom polymorphic allocators either need dynamic_cast, which requires RTTI, or must be able to reconstruct the original pointer from a Base pointer
    // Or keep the original pointer in a custom deleter
    // Or have an allocator that can deallocate using interior pointers of an allocated block
    struct TypedAllocatorDefault;
    struct TypedDeallocatorDefault;

    struct TypedArrayAllocatorDefault;
    struct TypedArrayDeallocatorDefault;
}
#endif