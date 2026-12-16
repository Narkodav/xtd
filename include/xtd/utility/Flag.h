#pragma once
#include "xtd/StdHeaders.h"
#include <type_traits>

//Wrapper for a flag enum
namespace xtd::utility {

    template<typename E>
    concept Enum = std::is_enum_v<E>;

    // Specialize this to opt in the enum type arithmetic overload
    template<Enum E>
    struct FlagRegistry;

    template<typename E>
    concept RegisteredFlags = Enum<E> && requires() { sizeof(FlagRegistry<E>); };

    template<RegisteredFlags E>
    constexpr E operator|(E l, E r) noexcept {
        using ValueType = std::underlying_type_t<E>;
        return static_cast<E>(static_cast<ValueType>(l) | static_cast<ValueType>(r));
    }

    template<RegisteredFlags E>
    constexpr E operator&(E l, E r) noexcept {
        using ValueType = std::underlying_type_t<E>;
        return static_cast<E>(static_cast<ValueType>(l) & static_cast<ValueType>(r));
    }

    template<RegisteredFlags E>
    constexpr E operator^(E l, E r) noexcept {
        using ValueType = std::underlying_type_t<E>;
        return static_cast<E>(static_cast<ValueType>(l) ^ static_cast<ValueType>(r));
    }

    template<RegisteredFlags E>
    constexpr E& operator|=(E& l, E r) noexcept {
        using ValueType = std::underlying_type_t<E>;
        l = static_cast<E>(static_cast<ValueType>(l) | static_cast<ValueType>(r));
        return l;
    }

    template<RegisteredFlags E>
    constexpr E& operator&=(E& l, E r) noexcept {
        using ValueType = std::underlying_type_t<E>;
        l = static_cast<E>(static_cast<ValueType>(l) & static_cast<ValueType>(r));
        return l;
    }

    template<RegisteredFlags E>
    constexpr E& operator^=(E& l, E r) noexcept {
        using ValueType = std::underlying_type_t<E>;
        l = static_cast<E>(static_cast<ValueType>(l) ^ static_cast<ValueType>(r));
        return l;
    }


    template<RegisteredFlags E>
    constexpr E operator|(E l, std::underlying_type_t<E> r) noexcept {
        using ValueType = std::underlying_type_t<E>;
        return static_cast<E>(static_cast<ValueType>(l) | r);
    }

    template<RegisteredFlags E>
    constexpr E operator&(E l, std::underlying_type_t<E> r) noexcept {
        using ValueType = std::underlying_type_t<E>;
        return static_cast<E>(static_cast<ValueType>(l) & r);
    }

    template<RegisteredFlags E>
    constexpr E operator^(E l, std::underlying_type_t<E> r) noexcept {
        using ValueType = std::underlying_type_t<E>;
        return static_cast<E>(static_cast<ValueType>(l) ^ r);
    }

    template<RegisteredFlags E>
    constexpr E& operator|=(E& l, std::underlying_type_t<E> r) noexcept {
        using ValueType = std::underlying_type_t<E>;
        l = static_cast<E>(static_cast<ValueType>(l) | r);
        return l;
    }

    template<RegisteredFlags E>
    constexpr E& operator&=(E& l, std::underlying_type_t<E> r) noexcept {
        using ValueType = std::underlying_type_t<E>;
        l = static_cast<E>(static_cast<ValueType>(l) & r);
        return l;
    }

    template<RegisteredFlags E>
    constexpr E& operator^=(E& l, std::underlying_type_t<E> r) noexcept {
        using ValueType = std::underlying_type_t<E>;
        l = static_cast<E>(static_cast<ValueType>(l) ^ r);
        return l;
    }



    template<RegisteredFlags E>
    constexpr E operator|(std::underlying_type_t<E> l, E r) noexcept {
        using ValueType = std::underlying_type_t<E>;
        return static_cast<E>(l | static_cast<ValueType>(r));
    }

    template<RegisteredFlags E>
    constexpr E operator&(std::underlying_type_t<E> l, E r) noexcept {
        using ValueType = std::underlying_type_t<E>;
        return static_cast<E>(l & static_cast<ValueType>(r));
    }

    template<RegisteredFlags E>
    constexpr E operator^(std::underlying_type_t<E> l, E r) noexcept {
        using ValueType = std::underlying_type_t<E>;
        return static_cast<E>(l ^ static_cast<ValueType>(r));
    }

    template<RegisteredFlags E>
    constexpr std::underlying_type_t<E>& operator|=(std::underlying_type_t<E>& l, E r) noexcept {
        using ValueType = std::underlying_type_t<E>;
        l |= static_cast<ValueType>(r);
        return l;
    }

    template<RegisteredFlags E>
    constexpr std::underlying_type_t<E>& operator&=(std::underlying_type_t<E>& l, E r) noexcept {
        using ValueType = std::underlying_type_t<E>;
        l &= static_cast<ValueType>(r);
        return l;
    }

    template<RegisteredFlags E>
    constexpr std::underlying_type_t<E>& operator^=(std::underlying_type_t<E>& l, E r) noexcept {
        using ValueType = std::underlying_type_t<E>;
        l ^= static_cast<ValueType>(r);
        return l;
    }


    template<RegisteredFlags E>
    class Flags {
    public:
        using ValueType = E;
        using Storage = std::underlying_type_t<ValueType>;
    private:
        Storage _flags;
    public:
        constexpr Flags() noexcept = default;
        constexpr ~Flags() noexcept = default;

        constexpr Flags(const Flags&) noexcept = default;
        constexpr Flags(Flags&&) noexcept = default;
        constexpr Flags& operator=(const Flags&) noexcept = default;
        constexpr Flags& operator=(Flags&&) noexcept = default;

        constexpr Flags(E flags) noexcept : _flags(static_cast<Storage>(flags)) {}
        constexpr Flags(Storage flags) noexcept : _flags(flags) {}
        constexpr Flags& operator=(E flags) noexcept { _flags = static_cast<Storage>(flags); return *this; }
        constexpr Flags& operator=(Storage flags) noexcept { _flags = flags; return *this; }

        operator Storage() { return _flags; }
        operator ValueType() { return static_cast<ValueType>(_flags); }

        constexpr Flags operator|=(ValueType r) noexcept {
            _flags |= static_cast<Storage>(r);
            return *this;
        }
        constexpr Flags operator&=(ValueType r) noexcept {
            _flags &= static_cast<Storage>(r);
            return *this;
        }
        constexpr Flags operator^=(ValueType r) noexcept {
            _flags ^= static_cast<Storage>(r);
            return *this;
        }
        constexpr Flags operator|=(Flags r) noexcept {
            _flags |= static_cast<Storage>(r);
            return *this;
        }
        constexpr Flags operator&=(Flags r) noexcept {
            _flags &= static_cast<Storage>(r);
            return *this;
        }
        constexpr Flags operator^=(Flags r) noexcept {
            _flags ^= static_cast<Storage>(r);
            return *this;
        }

        bool hasFlag(E e) { return (_flags & e) == e; }
        bool setFlag(E e) { return _flags | e; }
        bool resetFlag(E e) { return _flags & ~static_cast<Storage>(e); }
    };

    template<RegisteredFlags E>
    constexpr Flags<E> operator|(const Flags<E>& l, E r) noexcept {
        return static_cast<Flags<E>>(static_cast<E>(l) | static_cast<E>(r));
    }
    template<RegisteredFlags E>
    constexpr Flags<E> operator&(const Flags<E>& l, E r) noexcept {
        return static_cast<Flags<E>>(static_cast<E>(l) & static_cast<E>(r));
    }
    template<RegisteredFlags E>
    constexpr Flags<E> operator^(const Flags<E>& l, E r) noexcept {
        return static_cast<Flags<E>>(static_cast<E>(l) ^ static_cast<E>(r));
    }

    template<RegisteredFlags E>
    constexpr Flags<E> operator|(E l, const Flags<E>& r) noexcept {
        return static_cast<Flags<E>>(static_cast<E>(l) | static_cast<E>(r));
    }
    template<RegisteredFlags E>
    constexpr Flags<E> operator&(E l, const Flags<E>& r) noexcept {
        return static_cast<Flags<E>>(static_cast<E>(l) & static_cast<E>(r));
    }
    template<RegisteredFlags E>
    constexpr Flags<E> operator^(E l, const Flags<E>& r) noexcept {
        return static_cast<Flags<E>>(static_cast<E>(l) ^ static_cast<E>(r));
    }

    template<RegisteredFlags E>
    constexpr Flags<E> operator|(const Flags<E>& l, const Flags<E>& r) noexcept {
        return static_cast<Flags<E>>(static_cast<E>(l) | static_cast<E>(r));
    }
    template<RegisteredFlags E>
    constexpr Flags<E> operator&(const Flags<E>& l, const Flags<E>& r) noexcept {
        return static_cast<Flags<E>>(static_cast<E>(l) & static_cast<E>(r));
    }
    template<RegisteredFlags E>
    constexpr Flags<E> operator^(const Flags<E>& l, const Flags<E>& r) noexcept {
        return static_cast<Flags<E>>(static_cast<E>(l) ^ static_cast<E>(r));
    }
}