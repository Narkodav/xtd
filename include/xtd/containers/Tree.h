#pragma once
#include "xtd/allocators/NewAllocators.h"
#include "xtd/allocators/Traits.h"
#include "xtd/debug/Checks.h"
#include "xtd/containers/Traits.h"
#include "xtd/containers/Slot.h"
#include "xtd/containers/Array.h"
#include "xtd/memory/Lifetime.h"
#include "xtd/Macros.h"

#include <concepts>
#include <type_traits>
#include <utility>

namespace xtd::containers {
    template<xtd::allocators::AllocatorT A>
    struct TreePolicy {
        using Alloc = A;
    };

    template<typename A>
    concept TreePolicyT = requires() {
        typename A::Alloc;
    };
    
    // An abstract tree base
    template<size_t _leafCount, typename T, typename Policy = TreePolicy<xtd::allocators::AllocatorNew>>
    class Tree {
    public:
        using ValueType = T;
        using SizeType = size_t;
        using PointerType = ValueType*;
        using ConstPointerType = const ValueType*;
        using PolicyType = Policy;
        
        using AllocatorType = typename PolicyType::Alloc;

        using Self = Tree<_leafCount, ValueType, PolicyType>;

        struct Policy {
            XTD_NO_UNIQUE_ADDRESS AllocatorType alloc;
        };

        struct Node {
            Slot<T> data;
            uint8_t index;
            Node* parent;
            xtd::containers::Array<Node*, _leafCount> children{};
        };

    private:
        Node* _root;
        XTD_NO_UNIQUE_ADDRESS Policy _policy;

    public:
        Tree() requires(std::is_default_constructible_v<Policy>) : _root(nullptr), _policy(Policy()) {}

        explicit Tree(Policy&& policy) : _root(nullptr), _policy(std::move(policy)) {}

        Tree(const Tree& other) requires (std::is_copy_constructible_v<ValueType>)
        : _root(nullptr), _policy({policyTypeCopyConstruction<AllocatorType>(other._policy.alloc)}) { copyFrom(other); }

        // The moved from allocator must have valid state
        Tree(Tree&& other) requires (std::move_constructible<Policy>) 
        : _root(std::exchange(other._root, nullptr)), _policy(std::move(other._policy)) {}

        Tree& operator=(const Tree& other) {
            if(this == &other) return *this;

            //clearData();
            copyFrom(other);

            return *this;
        }


        // The moved from allocator must have valid state
        Tree& operator=(Tree&& other) requires (std::is_move_assignable_v<Policy>) {
            if(this == &other) return *this;

            clear();

            _policy = std::move(other._policy);
            _root = std::exchange(other._root, nullptr);

            return *this;
        }

        ~Tree() { clear(); }

        inline Node* begin() { return const_cast<Node*>(std::as_const(*this).begin()); }
        inline Node* end() { return const_cast<Node*>(std::as_const(*this).end()); }
        inline const Node* begin() const { 
            
        }
        inline const Node* end() const { 
            
        }
        inline const Node* cbegin() const { return begin(); }
        inline const Node* cend() const { return end(); }

        inline PointerType root() { return _root; }
        inline ConstPointerType root() const { return _root; }

        AllocatorType& allocator() { return _policy.alloc; }
        const AllocatorType& allocator() const { return _policy.alloc; }
    
        void clear() {
            
        }

        template<typename... Args>
        Node* addChild(Node* node, SizeType i, Args&&... args) {
            node->children[i] = alloc();
            node->data.construct(std::forward<Args>(args)...);
            return node->children[i];
        }

        // assumes no children
        Node* remove(Node* Node) {
            Node->data.destroy();
            Node->parent->children[Node->index] = nullptr;
            dealloc(Node* node)
        }

    private:
        inline Node* alloc() { return reinterpret_cast<Node*>(_policy.alloc.allocate(sizeof(Node), alignof(Node))); }
        inline void dealloc(Node* node) { return _policy.alloc.deallocate(node, sizeof(Node), alignof(Node)); }

        inline void copyFrom(PointerType src, size_t size) {
            
        }
    };
}


