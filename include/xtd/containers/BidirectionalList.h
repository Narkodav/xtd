#pragma once
#include <type_traits>
#include <utility>
#include <concepts>
#include <stdexcept>

#include "xtd/containers/ListIterators.h"
#include "xtd/allocators/NewAllocators.h"
#include "xtd/memory/Lifetime.h"
#include "xtd/Macros.h"

namespace xtd::containers {
    template<xtd::allocators::AllocatorT A>
    struct BidirectionalListPolicy {
        using Alloc = A;
    };

    template<typename A>
    concept BidirectionalListPolicyT = requires() {
        typename A::Alloc;
    };

    template <typename T, xtd::allocators::AllocatorT A = xtd::allocators::AllocatorNew>
    class BidirectionalList {
    public:
        using ValueType = T;
        using SizeType = size_t;
        using PointerType = ValueType*;
        using AllocatorType = A;

        using NodeType = ListBidirectionalNode<T>;
        using SentinelNodeType = ListBidirectionalSentinelNode<T>;
        using IteratorType = BidirectionalListIteratorBase<ValueType, NodeType>;
        using ConstIteratorType = BidirectionalListIteratorBase<const ValueType, const NodeType>;

        using Self = BidirectionalList<ValueType, AllocatorType>;

    private:
        SentinelNodeType _sentinel;
        SizeType _size = 0;
        XTD_NO_UNIQUE_ADDRESS AllocatorType _allocator;

    public:
        constexpr BidirectionalList() : _size(0) {
            resetSentinel();
        }

        constexpr BidirectionalList(const BidirectionalList &other) : _size(0) {
            resetSentinel();
            NodeType* current = _sentinel.next();
            const NodeType* currentOther = other._sentinel.next();
            addRange(current, getSentinel(), currentOther, other.getSentinel());
            _size = other._size;
        }

        constexpr BidirectionalList &operator=(const BidirectionalList &other) {
            if (&other != this) return *this;
            
            if(other.size() > size())
            {
                NodeType* current = _sentinel.next();
                const NodeType* currentOther = other._sentinel.next();
                while(current != getSentinel()) {
                    xtd::memory::destroyAt(current->data());
                    xtd::memory::copyTo(current->data(), currentOther->value());
                    current = current->next();
                    currentOther = currentOther->next();
                }
                current = tail();
                addRange(current, getSentinel(), currentOther, getSentinel());
            }
            else
            {
                NodeType* current = _sentinel.next();
                const NodeType* currentOther = other._sentinel.next();
                while(currentOther != other.getSentinel()) {
                    xtd::memory::destroyAt(current->data());
                    xtd::memory::copyTo(current->data(), currentOther->value());
                    current = current->next();
                    currentOther = currentOther->next();
                }
                _sentinel.setPrev(current);
                clearOrphans(current->next(), getSentinel());
                current->setNext(getSentinel());                
            }
            _size = other._size;           
            return *this;
        }

        constexpr BidirectionalList(BidirectionalList &&other) { 
            _sentinel.setNext(other._sentinel.next());
            _sentinel.setPrev(other._sentinel.prev());            
            other.resetSentinel();
            _size = std::exchange(other._size, 0);
            _allocator = std::exchange(other._allocator, AllocatorType());
        };

        constexpr BidirectionalList &operator=(BidirectionalList &&other) {
            if (this != &other)
            {
                clear();
                _sentinel.setNext(other._sentinel.next());
                _sentinel.setPrev(other._sentinel.prev());            
                other.resetSentinel();
                _size = std::exchange(other._size, 0);
                _allocator = std::exchange(other._allocator, AllocatorType());
            }
            return *this;
        }

        constexpr ~BidirectionalList() {
            clear();
        }

        constexpr void clear() {
            clearOrphans(head(), getSentinel());   
            resetSentinel();
            _size = 0;
        }

        template <typename... Args>
        constexpr void pushBack(Args&&... args) {
            NodeType *newNode = constructNode(std::forward<Args>(args)...);
            NodeType* tailNode = tail();
            tailNode->setNext(newNode);
            newNode->setPrev(tailNode);
            newNode->setNext(getSentinel());
            _sentinel.setPrev(newNode);
            ++_size;
        }

        template <typename... Args>
        constexpr void pushFront(Args&&... args) {
            NodeType *newNode = constructNode(std::forward<Args>(args)...);
            NodeType* headNode = head();
            headNode->setPrev(newNode);
            newNode->setNext(headNode);
            newNode->setPrev(getSentinel());
            _sentinel.setNext(newNode);
            ++_size;
        }

        constexpr void popBack() {
            CONTAINERS_VERIFY(!empty(), "Cannot pop an empty list");
            NodeType* tailNode = tail();
            tailNode->prev()->setNext(getSentinel());
            _sentinel.setPrev(tailNode->prev());
            deleteNode(tailNode);
            --_size;
        }

        constexpr void popFront() {
            CONTAINERS_VERIFY(!empty(), "Cannot pop an empty list");
            NodeType* headNode = head();
            headNode->next()->setPrev(getSentinel());
            _sentinel.setNext(headNode->next());
            deleteNode(headNode);
            --_size;
        }

        constexpr IteratorType erase(ConstIteratorType cit) {
            if (cit == end()) return end();
            NodeType* node = asMutable(cit).node();
            NodeType* next = node->next();
            node->prev()->setNext(next);
            next->setPrev(node->prev());
            deleteNode(node);
            --_size;
            return IteratorType(next);
        }

        constexpr IteratorType erase(ConstIteratorType cbegin, ConstIteratorType cend) {
            if (cbegin == cend) return IteratorType(asMutable(cend));
            NodeType* begin = asMutable(cbegin).node();
            NodeType* end = asMutable(cend).node();
            begin->prev()->setNext(end);
            end->setPrev(begin->prev());
            _size -= clearOrphansCounted(begin, end);
            return IteratorType(end);
        }

        template<typename... Args>
        constexpr IteratorType insert(ConstIteratorType cit, Args... args) {            
            NodeType* node = asMutable(cit).node();
            NodeType* newNode = constructNode(std::forward<Args>(args)...);            
            newNode->setNext(node);
            newNode->setPrev(node->prev());
            node->prev()->setNext(newNode);
            node->setPrev(newNode);
            ++_size;
            return IteratorType(newNode);
        }
        
        constexpr IteratorType insert(ConstIteratorType cit, ConstIteratorType begin, ConstIteratorType end) {
            NodeType* node = asMutable(cit).node();
            NodeType* start = node->prev();
            _size += addRangeCounted(start, node, begin, end);            
            return IteratorType(start);
        }

        constexpr ValueType& front() { return head()->value(); }
        constexpr const ValueType& front() const { return head()->value(); }

        constexpr ValueType& back() { return tail()->value(); }
        constexpr const ValueType& back() const { return tail()->value(); }

        constexpr bool empty() const { return _size == 0; }
        constexpr SizeType size() const { return _size; }

        constexpr IteratorType begin() { return IteratorType(head()); }
        constexpr IteratorType end() { return IteratorType(getSentinel()); }
        constexpr ConstIteratorType begin() const { return ConstIteratorType(head()); }
        constexpr ConstIteratorType end() const { return ConstIteratorType(getSentinel()); }
        constexpr ConstIteratorType cbegin() const { return begin(); }
        constexpr ConstIteratorType cend() const { return end(); }

        constexpr inline IteratorType asMutable(ConstIteratorType it) {
			return IteratorType(const_cast<NodeType *>(it.node()));
		}

    private:
        constexpr void clearOrphans(NodeType* orphan, const NodeType* end) {
            while(orphan != end) {
                NodeType* next = orphan->next();
                deleteNode(orphan);
                orphan = next;
            }
        }

        constexpr SizeType clearOrphansCounted(NodeType* orphan, const NodeType* end) {
            SizeType count = 0;
            while(orphan != end) {
                NodeType* next = orphan->next();
                deleteNode(orphan);
                orphan = next;
                ++count;
            }
            return count;
        }

        constexpr void addRange(NodeType* dst, NodeType* dstEnd, const NodeType* src, const NodeType* srcEnd) {
            while(src != srcEnd) {
                NodeType* newNode = constructNode(src->value());
                dst->setNext(newNode);
                newNode->setPrev(dst);
                dst = newNode;
                src = src->next();
            }
            dst->setNext(dstEnd);
            dstEnd->setPrev(dst);
        }

        constexpr SizeType addRangeCounted(NodeType* dst, NodeType* dstEnd, const NodeType* src, const NodeType* srcEnd) {
            SizeType count = 0;
            while(src != srcEnd) {
                NodeType* newNode = constructNode(src->value());
                dst->setNext(newNode);
                newNode->setPrev(dst);
                dst = newNode;
                src = src->next();
                ++count;
            }
            dst->setNext(dstEnd);
            dstEnd->setPrev(dst);
            return count;
        }
        
        template <typename... Args>
        constexpr NodeType* constructNode(Args&&... args) {
            NodeType* newNode = _allocator.template allocate<NodeType>(1, alignof(NodeType));
            xtd::memory::constructAt(newNode->data(), std::forward<Args>(args)...);
            return newNode;
        }

        constexpr void deleteNode(NodeType* node) {
            xtd::memory::destroyAt(node->data());
            _allocator.template deallocate<NodeType>(node, 1, alignof(NodeType));
        }

        constexpr NodeType* getSentinel() { return static_cast<NodeType*>(&_sentinel); }
        constexpr const NodeType* getSentinel() const { return static_cast<NodeType*>(&_sentinel); }

        constexpr void resetSentinel() {
            _sentinel.setNext(getSentinel());
            _sentinel.setPrev(getSentinel());
        }

        constexpr NodeType* tail() { return static_cast<NodeType*>(_sentinel.prev()); } //prev of sentinel is tail
        constexpr const NodeType* tail() const { return static_cast<NodeType*>(_sentinel.prev()); }

        constexpr NodeType* head() { return static_cast<NodeType*>(_sentinel.next()); } //next of sentinel is head
        constexpr const NodeType* head() const { return static_cast<NodeType*>(_sentinel.next()); }
    };

}