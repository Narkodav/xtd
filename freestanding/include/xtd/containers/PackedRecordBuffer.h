#pragma once
#include "xtd/StdHeaders.h"

#include "xtd/allocators/DefaultAllocators.h"
#include "xtd/containers/Array.h"
#include "xtd/containers/Span.h"
#include "xtd/containers/Traits.h"
#include "xtd/containers/Vector.h"

namespace xtd::containers {
    template<xtd::allocators::AllocatorT A, GrowthStrategyT G>
    struct PackedRecordBufferPolicy {
        using Alloc = A;
        using Growth = G;
    };

    template<typename P>
    concept PackedRecordBufferPolicyT = requires() {
        typename P::Alloc;
        typename P::Growth;
    };

    // An inline packed fixed size storage of metadata and corresponding trailing opaque variable sized data
    template<typename T, typename Metadata, size_t _capacity, 
        PackedRecordBufferPolicyT P = PackedRecordBufferPolicy<xtd::allocators::AllocatorDefault, GrowthPowerOfTwo>> 
    requires (std::is_trivial_v<T> && std::is_trivial_v<T>)
    class PackedRecordBuffer {
    public:
        struct Node {
            Span<T> chunk;
            Metadata meta;
        };

    private:
        Array<T, _capacity> _data;
        Vector<Node, P> _nodes;
        size_t _occupied; // In bytes

    public:
        void pushBack(Metadata meta, Span<const T> values) {
            Node node;
            node.meta = meta;
            node.chunk = Span<T>(_data.begin() + _occupied, values.size());
            xtd::utility::copy(values.begin(), values.end(), node.chunk.begin());
            _nodes.push_back(node);
            _occupied += values.size();
        }

        size_t size() const { return _nodes.size(); }

        Node& operator[](size_t index) { return _nodes[index]; }
        const Node& operator[](size_t index) const { return _nodes[index]; }

        bool canFit(size_t addition) const {
            return addition <= _capacity - _occupied;
        }

        void clear() {
            _nodes.clear();
            _occupied = 0;
        }
    };
}