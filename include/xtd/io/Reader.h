#pragma once
#include "xtd/containers/Traits.h"
#include "xtd/containers/Span.h"

#include "xtd/debug/Checks.h"
#include "xtd/utility/Functions.h"

#include <cstdint>
#include <utility>

namespace xtd::io {

    template<typename Src>
    concept Source = requires(Src s) {
        typename Src::ValueType;

        // read must store read data in the provided span and return bytes read
        { s.read(xtd::containers::Span<typename Src::ValueType>()) } -> std::convertible_to<size_t>;

        // readExact must store read data in the provided Span and read exactly Span::size() bytes
        { s.readExact(xtd::containers::Span<typename Src::ValueType>()) } -> std::convertible_to<size_t>;
    };

    template<Source Src>
    class Reader {
    private:
        Src src;
    public:
        
    };

}