#pragma once
#include <type_traits>
#include <utility>
#include <concepts>
#include <stdexcept>

#include "xtd/containers/Traits.h"

namespace xtd::containers {
    template<typename T>
    class ListForwardNode;

    template<typename T, typename... Bases>
    class ListForwardSentinelNode : public Bases... {
    protected:
        ListForwardNode<T> *_next = nullptr;
    public:
        constexpr ListForwardSentinelNode() = default;
        constexpr ~ListForwardSentinelNode() = default;
        constexpr ListForwardSentinelNode(const ListForwardSentinelNode&) = delete;
        constexpr ListForwardSentinelNode& operator=(const ListForwardSentinelNode&) = delete;
        constexpr ListForwardSentinelNode(ListForwardSentinelNode&&) = delete;
        constexpr ListForwardSentinelNode& operator=(ListForwardSentinelNode&&) = delete;

        constexpr ListForwardNode<T>* next() noexcept { return _next; }
        constexpr const ListForwardNode<T>* next() const noexcept { return _next; }
        constexpr void setNext(ListForwardNode<T>* next) noexcept { _next = next; }
    };
    
    template<typename T>
    class ListBidirectionalNode;

    template<typename T, typename... Bases>
    class ListBidirectionalSentinelNode : public Bases... {
    protected:
        ListBidirectionalNode<T>* _next = nullptr;
        ListBidirectionalNode<T>* _prev = nullptr;
    public:
        constexpr ListBidirectionalSentinelNode() = default;
        constexpr ~ListBidirectionalSentinelNode() = default;
        constexpr ListBidirectionalSentinelNode(const ListBidirectionalSentinelNode&) = delete;
        constexpr ListBidirectionalSentinelNode& operator=(const ListBidirectionalSentinelNode&) = delete;
        constexpr ListBidirectionalSentinelNode(ListBidirectionalSentinelNode&&) = delete;
        constexpr ListBidirectionalSentinelNode& operator=(ListBidirectionalSentinelNode&&) = delete;

        constexpr ListBidirectionalNode<T>* prev() noexcept { return _prev; }
        constexpr const ListBidirectionalNode<T>* prev() const noexcept { return _prev; }
        constexpr void setPrev(ListBidirectionalNode<T>* prev) noexcept { _prev = prev; }

        constexpr ListBidirectionalNode<T>* next() noexcept { return _next; }
        constexpr const ListBidirectionalNode<T>* next() const noexcept { return _next; }
        constexpr void setNext(ListBidirectionalNode<T>* next) noexcept { _next = next; }
    };

    template<typename T, typename... Bases>
    class ListNodeDataStorageBase : public Bases... {
    protected:
        T* _data;
    public:
        constexpr ListNodeDataStorageBase() = default;
        constexpr ~ListNodeDataStorageBase() = default;
        constexpr ListNodeDataStorageBase(const ListNodeDataStorageBase&) = delete;
        constexpr ListNodeDataStorageBase& operator=(const ListNodeDataStorageBase&) = delete;
        constexpr ListNodeDataStorageBase(ListNodeDataStorageBase&&) = delete;
        constexpr ListNodeDataStorageBase& operator=(ListNodeDataStorageBase&&) = delete;

        constexpr T* data() noexcept { return _data; }
        constexpr const T* data() const noexcept { return _data; }
        constexpr T& value() noexcept { return *_data; }
        constexpr const T& value() const noexcept { return *_data; }
    };

    template<typename T>
    class ListForwardNode : public ListForwardSentinelNode<T, ListNodeDataStorageBase<T>> {
    public:
        using ListForwardSentinelNode<T>::ListForwardSentinelNode;
        using ListNodeDataStorageBase<T>::ListNodeDataStorageBase;
    };

    template<typename T>
    class ListBidirectionalNode : public ListBidirectionalSentinelNode<T, ListNodeDataStorageBase<T>>{
    public:
        using ListBidirectionalSentinelNode<T>::ListBidirectionalSentinelNode;
        using ListNodeDataStorageBase<T>::ListNodeDataStorageBase;
    };

    template <typename T, typename Node>
    class ForwardListIteratorBase {
    protected:
        Node *_node = nullptr;

    public:
        using ValueType = T;
        using PointerType = ValueType*;
        using ReferenceType = ValueType&;

        constexpr ForwardListIteratorBase() = default;
        constexpr ForwardListIteratorBase(Node *node) : _node(node) {};

        template <typename U>
        constexpr ForwardListIteratorBase(U *node) requires std::convertible_to<const U *, Node *> : _node(node) {};

        constexpr ForwardListIteratorBase(const ForwardListIteratorBase&) = default;
        constexpr ForwardListIteratorBase& operator=(const ForwardListIteratorBase&) = default;
        constexpr ForwardListIteratorBase(ForwardListIteratorBase&&) = default;
        constexpr ForwardListIteratorBase& operator=(ForwardListIteratorBase&&) = default;

		template <typename U, typename N>
        requires std::convertible_to<const U*, T*> && std::convertible_to<const N*, Node*>
		constexpr ForwardListIteratorBase(ForwardListIteratorBase<U, N> it) noexcept : _node(it.node()){};

		template <typename U, typename N>
        requires std::convertible_to<const U*, T*> && std::convertible_to<const N*, Node*>
		constexpr ForwardListIteratorBase operator=(ForwardListIteratorBase<U, N> it) noexcept { _node = it.node(); };

        constexpr ReferenceType operator*() { return _node->value(); };
        constexpr PointerType operator->()  { return _node->data(); };
        constexpr const ValueType& operator*() const { return _node->value(); };
        constexpr const PointerType operator->() const { return _node->data(); };

        // Increment operator (in-order traversal)
        constexpr ForwardListIteratorBase &operator++() {
            Node *next = _node->next();
            XTD_DEBUG_VERIFY(next != nullptr, "Iterator cannot be incremented past the end");
            _node = next;
            return *this;
        }
        constexpr ForwardListIteratorBase operator++(int) {
            ForwardListIteratorBase tmp = *this;
            Node *next = _node->next();
            XTD_DEBUG_VERIFY(next != nullptr, "Iterator cannot be incremented past the end");
            _node = next;
            return tmp;
        }
        constexpr bool operator==(const ForwardListIteratorBase &other) const { return _node == other._node; };
        constexpr bool operator!=(const ForwardListIteratorBase &other) const { return _node != other._node; };

        constexpr Node* node() { return _node; }
        constexpr const Node* node() const { return _node; }
    };

    template <typename T, typename Node>
    class BidirectionalListIteratorBase {
    protected:
        Node *_node = nullptr;

    public:
        using ValueType = T;
        using PointerType = ValueType*;
        using ReferenceType = ValueType&;

        constexpr BidirectionalListIteratorBase() = default;
        constexpr BidirectionalListIteratorBase(Node *node) : _node(node) {};

        template <typename U>
        constexpr BidirectionalListIteratorBase(U *node) requires std::convertible_to<const U *, Node *>
        : _node(node) {};

        constexpr BidirectionalListIteratorBase(const BidirectionalListIteratorBase&) = default;
        constexpr BidirectionalListIteratorBase& operator=(const BidirectionalListIteratorBase&) = default;
        constexpr BidirectionalListIteratorBase(BidirectionalListIteratorBase&&) = default;
        constexpr BidirectionalListIteratorBase& operator=(BidirectionalListIteratorBase&&) = default;

		template <typename U, typename N>
        requires std::convertible_to<const U *, T *> && std::convertible_to<const N *, Node *>
		constexpr BidirectionalListIteratorBase(BidirectionalListIteratorBase<U, N> it) noexcept : _node(it.node()){};

		template <typename U, typename N>
        requires std::convertible_to<const U *, T *> && std::convertible_to<const N *, Node *>
		constexpr BidirectionalListIteratorBase operator=(BidirectionalListIteratorBase<U, N> it) noexcept { _node = it.node(); };

        constexpr ReferenceType operator*() { return _node->value(); };
        constexpr PointerType operator->()  { return _node->data(); };
        constexpr const ValueType& operator*() const { return _node->value(); };
        constexpr const PointerType operator->() const { return _node->data(); };

        constexpr BidirectionalListIteratorBase &operator++() {
            Node *next = _node->next();
            XTD_DEBUG_VERIFY(next != nullptr, "Iterator cannot be incremented past the end");
            _node = next;
            return *this;
        }
        constexpr BidirectionalListIteratorBase operator++(int) {
            BidirectionalListIteratorBase tmp = *this;
            Node *next = _node->next();
            XTD_DEBUG_VERIFY(next != nullptr, "Iterator cannot be incremented past the end");
            _node = next;
            return tmp;
        }
        constexpr BidirectionalListIteratorBase &operator--() {
            Node *prev = _node->prev();
            XTD_DEBUG_VERIFY(prev != nullptr, "Iterator cannot be incremented past the end");
            _node = prev;
            return *this;
        }
        constexpr BidirectionalListIteratorBase operator--(int) {
            BidirectionalListIteratorBase tmp = *this;
            Node *prev = _node->prev();
            XTD_DEBUG_VERIFY(prev != nullptr, "Iterator cannot be incremented past the end");
            _node = prev;
            return tmp;
        }

        constexpr bool operator==(const BidirectionalListIteratorBase &other) const { return _node == other._node; };
        constexpr bool operator!=(const BidirectionalListIteratorBase &other) const { return _node != other._node; };

        constexpr Node* node() { return _node; }
        constexpr const Node* node() const { return _node; }

        constexpr BidirectionalListIteratorBase next() { return BidirectionalListIteratorBase(_node->next()); }
        constexpr BidirectionalListIteratorBase prev() { return BidirectionalListIteratorBase(_node->prev()); }
    };
}