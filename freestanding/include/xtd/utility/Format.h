#pragma once
#include "xtd/StdHeaders.h"
#include "xtd/debug/Checks.h"
#include "xtd/containers/Array.h"
#include "xtd/containers/StringView.h"
#include "xtd/containers/String.h"
#include "xtd/containers/Callback.h"
#include "xtd/containers/Tuple.h"
#include "xtd/utility/Traits.h"
#include "xtd/utility/UTFUtils.h"
#include "xtd/utility/IntString.h"
#include "xtd/utility/FloatString.h"
#include "xtd/utility/Functions.h"

namespace xtd::utility::detail {

    template <typename T>
    struct CharTypeOf {};  // no ::type, so non-strings are rejected cleanly

    template <UTFChar C>                 struct CharTypeOf<C*>       { using Type = C; };
    template <UTFChar C>                 struct CharTypeOf<const C*> { using Type = C; };
    template <UTFChar C, std::size_t N>  struct CharTypeOf<C[N]>     { using Type = C; };

    template <UTFChar C>
    struct CharTypeOf<xtd::containers::StringViewBase<C>> { using Type = C; };

    template <UTFChar C, size_t terminator, typename... Rest>
    struct CharTypeOf<xtd::containers::StringBase<C, terminator, Rest...>> { using Type = C; };

    template <UTFChar C, typename Tr>
    struct CharTypeOf<std::basic_string_view<C, Tr>> { using Type = C; };

    template <UTFChar C, typename Tr, typename A>
    struct CharTypeOf<std::basic_string<C, Tr, A>> { using Type = C; };

} // namespace xtd::utility::detail

namespace xtd::utility {
    enum class FormatterType {
        Static,
        Dynamic
    };

    template <typename T, typename CharT> struct Formatter;

    template<template<typename, typename> typename F, typename T, typename CharT>
    concept FormatterT = requires(F<T, CharT> formatter, typename F<T, CharT>::Spec& spec, xtd::containers::StringViewBase<CharT> str, T&& value, CharT* out, CharT* end) {
        { formatter.parse(spec, str) } -> std::same_as<xtd::containers::StringViewBase<CharT>>;
        { formatter.size(spec, value) } -> std::same_as<size_t>;
        { formatter.write(spec, std::forward<T>(value), out, end) } -> std::same_as<CharT*>;
    };

    template<typename T>
    concept IntegralOrFloat = std::integral<T> || std::floating_point<T>;

    template <IntegralOrFloat T, typename CharT> 
    struct Formatter<T, CharT> {
        struct FillValue {
            static constexpr size_t buffSize = UTF8Char<CharT> ? 4 : (UTF16Char<CharT> ? 2 : 1);
            xtd::containers::Array<CharT, buffSize> bytes{};
            size_t count = 0;
        };
        struct Spec {
            // Common specs
            size_t base = 10; 
            bool align = true; 
            size_t width = 0; 
            FillValue fill = {{CharT(' ')}, 1}; 
            bool sign = false;

            // std::numeric_limits<size_t>::max() means shortest round-trip representation.
            size_t precision = std::numeric_limits<size_t>::max();
            xtd::utility::FloatFormat format = xtd::utility::FloatFormat::General;
            bool uppercase = false;
        };

        static constexpr xtd::containers::StringViewBase<CharT> parseFormat(Spec& spec, xtd::containers::StringViewBase<CharT> str) {
            str = str.right(6);
            XTD_DEBUG_VERIFY(str.front() == CharT('='), "Parameter in a format string must be specified using '='");
            str = str.right(1);
            if (str.startsWith(xtd::containers::widen<CharT>("general"))) {
                spec.format = xtd::utility::FloatFormat::General;
                return str.right(7);
            }
            else if (str.startsWith(xtd::containers::widen<CharT>("fixed"))) {
                spec.format = xtd::utility::FloatFormat::Fixed;
                return str.right(5);
            }
            else if (str.startsWith(xtd::containers::widen<CharT>("scientific"))) {
                spec.format = xtd::utility::FloatFormat::Scientific;
                return str.right(10);
            }
            else XTD_DEBUG_VERIFY(false, "Unknown floating-point format");
            return str;
        }

        static constexpr xtd::containers::StringViewBase<CharT> parsePrecision(Spec& spec, xtd::containers::StringViewBase<CharT> str) {
            str = str.right(9);
            XTD_DEBUG_VERIFY(str.front() == CharT('='), "Parameter in a format string must be specified using '='");
            str = str.right(1);
            return str.right(xtd::utility::fromChars(str.data(), str.end().data(), spec.precision));
        }

        static constexpr xtd::containers::StringViewBase<CharT> parseBase(Spec& spec, xtd::containers::StringViewBase<CharT> str) {
            str = str.right(4);
            XTD_DEBUG_VERIFY(str.front() == CharT('='), "Parameter in a format string must be specifieds using '='");
            str = str.right(1);
            if(str.startsWith(xtd::containers::widen<CharT>("dec"))) spec.base = 10;
            else if(str.startsWith(xtd::containers::widen<CharT>("hex"))) spec.base = 16;
            else if(str.startsWith(xtd::containers::widen<CharT>("bin"))) spec.base = 2;
            else if(str.startsWith(xtd::containers::widen<CharT>("oct"))) spec.base = 8;
            else XTD_DEBUG_VERIFY(false, "Unknown base type in format string");
            return str.right(3);
        }

        static constexpr xtd::containers::StringViewBase<CharT> parseAlign(Spec& spec, xtd::containers::StringViewBase<CharT> str) {
            str = str.right(5);
            XTD_DEBUG_VERIFY(str.front() == CharT('='), "Parameter in a format string must be specifieds using '='");
            str = str.right(1);
            if(str.startsWith(xtd::containers::widen<CharT>("left"))) {
                spec.align = false;
                return str.right(4);
            }
            else if(str.startsWith(xtd::containers::widen<CharT>("right"))) {
                spec.align = true;
                return str.right(5);
            }
            else XTD_DEBUG_VERIFY(false, "Unknown align type in format string");
            return str; // Shouldn't be possible to reach
        }

        static constexpr xtd::containers::StringViewBase<CharT> parseWidth(Spec& spec, xtd::containers::StringViewBase<CharT> str) {
            str = str.right(5);
            XTD_DEBUG_VERIFY(str.front() == CharT('='), "Parameter in a format string must be specifieds using '='");
            str = str.right(1);
            return str.right(xtd::utility::fromChars(str.begin(), str.end(), spec.width));
        }

        static constexpr xtd::containers::StringViewBase<CharT> parseFill(Spec& spec, xtd::containers::StringViewBase<CharT> str) {
            str = str.right(4);
            XTD_DEBUG_VERIFY(str.front() == CharT('='), "Parameter in a format string must be specifieds using '='");
            str = str.right(1);
            XTD_DEBUG_VERIFY(str.size() >= 3 && str.front() == CharT('\''), "Fill value must be inside quotes");
            str = str.right(1);
            // Need branching here
            if constexpr (UTF8Char<CharT>) { // UTF8
                char32_t utf32 = 0;
                spec.fill.count = xtd::utility::decodeUTF8(str.begin(), str.end(), utf32);
                xtd::utility::memcpy(str.begin(), str.begin() + spec.fill.count, spec.fill.bytes.begin());
                str = str.right(spec.fill.count);
            } else if constexpr (UTF16Char<CharT>) { // UTF16
                char32_t utf32 = 0;
                spec.fill.count = xtd::utility::decodeUTF16(str.begin(), str.end(), utf32);
                xtd::utility::memcpy(str.begin(), str.begin() + spec.fill.count, spec.fill.bytes.begin());
                str = str.right(spec.fill.count);
            } else { // Treat anything else as UTF32
                spec.fill.bytes.front() = CharT(str.front());
                spec.fill.count = 1;
                str = str.right(1);
            }
            XTD_DEBUG_VERIFY(str.front() == CharT('\''), "Missing closing quote for fill value");
            return str.right(1);
        }

        static constexpr xtd::containers::StringViewBase<CharT> parseSign(Spec& spec, xtd::containers::StringViewBase<CharT> str) {
            str = str.right(4);
            XTD_DEBUG_VERIFY(str.startsWith(xtd::containers::widen<CharT>("=always")), "Parameter in a format string must be specifieds using '='");
            spec.sign = true;
            return str.right(7);
        }

        static constexpr xtd::containers::StringViewBase<CharT> parse(Spec& spec, xtd::containers::StringViewBase<CharT> str) {
            spec = Spec{};
            while(!str.empty() && str.front() != CharT('}')) {
                if(str.front() == CharT(' ')) {
                    str = str.right(1);
                    continue;
                }
                if constexpr(std::floating_point<T>) {
                    if (str.startsWith(xtd::containers::widen<CharT>("format"))) { str = parseFormat(spec, str); continue; }
                    else if (str.startsWith(xtd::containers::widen<CharT>("precision"))) { str = parsePrecision(spec, str); continue; }
                }
                if (str.startsWith(xtd::containers::widen<CharT>("base"))) str = parseBase(spec, str);
                else if (str.startsWith(xtd::containers::widen<CharT>("align"))) str = parseAlign(spec, str);
                else if (str.startsWith(xtd::containers::widen<CharT>("width"))) str = parseWidth(spec, str);
                else if (str.startsWith(xtd::containers::widen<CharT>("fill"))) str = parseFill(spec, str);
                else if (str.startsWith(xtd::containers::widen<CharT>("sign"))) str = parseSign(spec, str);
                else XTD_DEBUG_VERIFY(false, "Invalid character in format string");
            }
            return str;
        }
        static constexpr size_t size(Spec& s, const T&) requires(std::integral<T>) {
            size_t digits = s.base == 10 ? xtd::utility::Numeric<T>::base10() + 1
                : s.base == 16 ? xtd::utility::Numeric<T>::base16() + 1
                : s.base == 8 ? xtd::utility::Numeric<T>::base8() + 1
                : xtd::utility::Numeric<T>::base2() + 1;
            if constexpr(xtd::utility::UTF8Char<CharT>) {
                return xtd::utility::max(digits, s.width * 4); // Make space for widest possible code sequence
            } else if constexpr(xtd::utility::UTF16Char<CharT>) {
                return xtd::utility::max(digits, s.width * 2); // Make space for surrogate pairs
            } else if constexpr(xtd::utility::UTF32Char<CharT>) {
                return xtd::utility::max(digits, s.width);
            } else {
                return xtd::utility::max(digits, s.width);
            }
        }

        template<typename U>
        static constexpr CharT* write(Spec& s, U&& v, CharT* out, CharT* end) {
            auto cursor = out;
            if constexpr (std::integral<T>) {
                if(s.sign) cursor = xtd::utility::toChars<true>(cursor, end, v, s.base);
                else cursor = xtd::utility::toChars<false>(cursor, end, v, s.base);
            } else {
                if(s.sign) cursor = xtd::utility::toChars<true>(cursor, end, v, s.base, s.format, s.precision);
                else cursor = xtd::utility::toChars<false>(cursor, end, v, s.base, s.format, s.precision);
            }
            if(s.width <= static_cast<size_t>(cursor - out)) return cursor;
            else if(s.align) { // Align right
                auto rest = s.width - (cursor - out);
                auto bytes = rest * s.fill.count;
                xtd::utility::memmove(out, cursor, out + bytes);
                if(s.fill.count == 1)
                    xtd::utility::memset(out, out + bytes, s.fill.bytes.front());
                else {
                    for(auto it = out; it < out + bytes;) {
                        for(size_t i = 0; i < s.fill.count; ++i, ++it) *it = s.fill.bytes[i];
                    }
                }
                return cursor + bytes;
            } else if(s.fill.count == 1) {
                xtd::utility::memset(cursor, out + s.width, s.fill.bytes.front());
                return out + s.width;
            } else {
                auto e = cursor + (s.width - (cursor - out)) * s.fill.count;
                for(; cursor < e;) {
                    for(size_t i = 0; i < s.fill.count; ++i, ++cursor) *cursor = s.fill.bytes[i];
                }
                return cursor;
            }
        }

    private:
        static constexpr size_t maxSize(Spec const& s) {
            size_t result = 0;

            constexpr size_t maxExp = std::numeric_limits<T>::max_exponent;
            constexpr size_t minExp = static_cast<size_t>(-std::numeric_limits<T>::min_exponent);

            constexpr size_t digits = std::numeric_limits<T>::digits;

            if (s.format == xtd::utility::FloatFormat::Fixed) {
                if (s.precision >= 0) {
                    result = maxExp + static_cast<size_t>(s.precision) + 8;
                }
                else {
                    result = maxExp + minExp + digits + 32;
                }
            }
            else if (s.format == xtd::utility::FloatFormat::Scientific) {
                result = (s.precision >= 0 ? static_cast<size_t>(s.precision) : digits) + 32;
            }
            else {
                result = (s.precision >= 0 ? static_cast<size_t>(s.precision) : digits) + 32;
            }

            // Account for sign and special values.
            return result + 4;
        }

    public:
        static constexpr size_t size(Spec& s, const T&) requires(std::floating_point<T>) {
            const size_t numericSize = maxSize(s);
            const size_t fillSize = s.width * s.fill.count;
            return xtd::utility::max(numericSize, fillSize);
        }
    };


    // template<> struct Formatter<xtd::containers::StringView> {
    //     struct Spec { 
    //         bool align; 
    //         size_t width = 0; 
    //         char fill = ' '; 
    //         size_t maxWidth = xtd::utility::Numeric<size_t>::max(); 
    //         bool truncate = false; 
    //         xtd::containers::StringView ellipsis = "";
    //     };
        
    //     static constexpr Spec parse(xtd::containers::StringView) {

    //     }
    //     static constexpr size_t size(xtd::containers::StringView v, Spec) { 
    //         return v.size(); 
    //     }
    //     static constexpr char* write(char* out, xtd::containers::StringView v, Spec s) {

    //     }
    // };

    template<typename CharT, template<typename, typename> typename F, typename... Args>
    struct FormatStats {
        using StringV = xtd::containers::StringViewBase<CharT>;
        using IteratorPair = xtd::containers::Pair<typename StringV::ConstIteratorType, typename StringV::ConstIteratorType>;
        xtd::containers::Tuple<F<std::remove_cvref_t<Args>, CharT>...> formatters;
        xtd::containers::Tuple<typename F<std::remove_cvref_t<Args>, CharT>::Spec...> specs;
        xtd::containers::Tuple<Args&&...> refs; // A tuple of references
        xtd::containers::Array<IteratorPair, sizeof...(Args)> ranges; // first is begin at '{' and second is end at '}' + 1
        size_t size;
    };

    template<typename CharT, template<typename, typename> typename F = Formatter, typename... Args>
    requires (FormatterT<F, std::remove_cvref_t<Args>, CharT> && ...)
    constexpr FormatStats<CharT, F, Args...> preParse(xtd::containers::StringViewBase<CharT> str, Args&&... args) {
        if constexpr (sizeof...(Args) == 0) {
            return str.size();
        } else {
            FormatStats<CharT, F, Args...> stats = { {}, {}, {std::forward<Args>(args)...}, {}, 0 };
            auto scratch = str;

            stats.size = str.size();

            xtd::utility::apply([&](auto&& formatter, auto&& spec, auto&& arg, auto&& range){
                while(true) {
                    auto it = scratch.find(CharT('{'));
                    XTD_DEBUG_VERIFY(it != scratch.end(), "Format string has no placeholder for an arg");
                    scratch = scratch.right(it + 1);
                    XTD_DEBUG_VERIFY(!scratch.empty(), "Format string has no closing bracket '}' for a placeholder");
                    if(scratch.front() == CharT('{')) scratch = scratch.right(1);
                    else {
                        range.first = it;
                        break;
                    }
                }
                scratch = formatter.parse(spec, scratch);
                XTD_DEBUG_VERIFY(scratch.front() == CharT('}'), "Formatter<Arg>::parse must return a StringView with scratch.front() == '}'");
                scratch = scratch.right(1);
                range.second = scratch.begin();
                stats.size -= range.second - range.first;
                stats.size += formatter.size(spec, arg);
            }, stats.formatters, stats.specs, stats.refs, stats.ranges);

            // Verify args match placeholder count exactly
            auto it = scratch.find(CharT('{'));
            XTD_DEBUG_VERIFY(it == scratch.end(), "Too few arguments for a format string");
            return stats;
        }
    }

    template<typename CharT, template<typename, typename> typename F = Formatter, typename... Args>
    requires (FormatterT<F, std::remove_cvref_t<Args>, CharT> && ...)
    constexpr CharT* toChars(xtd::containers::Span<CharT> dst, xtd::containers::StringViewBase<CharT> str, FormatStats<CharT, F, Args...>& stats) {
        XTD_DEBUG_VERIFY(dst.size() >= str.size(), "Size of the destination buffer must be equal to or bigger than the source string");

        auto out = dst.data();
        auto cursor = str.begin();

        xtd::utility::apply([&](auto&& formatter, auto&& spec, auto&& arg, auto&& range){
            xtd::utility::memcpy(cursor, range.first, out);
            out += range.first - cursor;
            out = formatter.write(spec, std::forward<decltype(arg)>(arg), out, dst.end());
            cursor = range.second;
        }, stats.formatters, stats.specs, std::move(stats.refs), stats.ranges);
        xtd::utility::memcpy(stats.ranges.back().second, str.end(), out);
        out += str.end() - stats.ranges.back().second;
        return out;
    }

    // In case there are no arguments just returns a copy of the string as is
    template<typename CharT, typename P, template<typename, typename> typename F = Formatter, typename... Args>
    requires (FormatterT<F, std::remove_cvref_t<Args>, CharT> && ...)
    constexpr xtd::containers::StringBase<CharT, CharT(0), P> format(xtd::containers::StringViewBase<CharT> str, Args&&... args) {
        if constexpr (sizeof...(Args) == 0) {
            return str;
        } else {
            auto stats = preParse(str, args...);
            xtd::containers::StringBase<CharT, CharT(0), P> result(stats.size, CharT());
            auto out = toChars(result.subspan(), str, stats);
            result.removeSuffix(out);
            return result;
        }
    }

    template <typename S>
    using CharTypeOfT = typename detail::CharTypeOf<std::remove_cvref_t<S>>::Type;

    template <typename S>
    concept CharDeductibleStringLike = requires { typename CharTypeOfT<S>; };

    template <CharDeductibleStringLike S, typename... Args>
    constexpr auto format(const S& str, Args&&... args) {
        using CharT = CharTypeOfT<S>;
        return format<CharT, xtd::containers::StringPolicy<>, Formatter, Args...>(
            xtd::containers::StringViewBase<CharT>(str), std::forward<Args>(args)...);
    }
}