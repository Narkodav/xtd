#pragma once
#include "xtd/StdHeaders.h"
#include "xtd/containers/Array.h"

namespace xtd::utility {

    template<typename T> concept UTF8Char   = std::same_as<T, char8_t>  || std::same_as<T, int8_t>   || std::same_as<T, uint8_t>;
    template<typename T> concept UTF16Char  = std::same_as<T, char16_t> || std::same_as<T, uint16_t> || std::same_as<T, int16_t> || (sizeof(wchar_t) == 2 && std::same_as<T, wchar_t>);
    template<typename T> concept UTF32Char  = std::same_as<T, char32_t> || std::same_as<T, uint32_t> || std::same_as<T, int32_t> || (sizeof(wchar_t) == 4 && std::same_as<T, wchar_t>);
    template<typename T> concept UTFChar    = UTF8Char<T> || UTF16Char<T> || UTF32Char<T>;

    namespace detail {
        constexpr char32_t getKReplacement() { return 0xFFFD; }

        template<UTF8Char Src, UTF32Char Dst, uint8_t byte1Lo, uint8_t byte1Hi, size_t index, size_t count>
        constexpr size_t decodeUTF8RangeProbe(const Src* p, const Src* end, Dst& cp) {
                if constexpr(index >= count) {
                    return count;
                }
                else {
                    if(p + index < end && p[index] >= byte1Lo && p[index] <= byte1Hi) {
                        cp = (cp << 6) | Dst(p[index] & 0x3F);
                        return decodeUTF8RangeProbe<Src, Dst, 0x80, 0xBF, index + 1, count>(p, end, cp);
                    }
                    else { cp = getKReplacement(); return index; }
                }
        }
    }

    // Decodes one code point from [p, end). Returns the number of units consumed (always >= 1).
    // On ill-formed input, writes U+FFFD and consumes the maximal valid prefix (the Unicode-recommended practice)
    // Preconditions: p != end
    template<UTF8Char Src, UTF32Char Dst>
    constexpr size_t decodeUTF8(const Src* p, const Src* end, Dst& cp) {
        if (p == end) {
            cp = detail::getKReplacement();
            return 0;
        }
        // One byte
        if(p[0] <= 0x7F) { cp = Dst(p[0]); return 1; }
        // Two bytes
        else if(p[0] >= 0xC2 && p[0] <= 0xDF) {
            cp = Dst(p[0] & 0x1F);
            return detail::decodeUTF8RangeProbe<Src, Dst, 0x80, 0xBF, 1, 2>(p, end, cp);
        }
        // Three bytes
        else if(p[0] == 0xE0) {
            cp = Dst(p[0] & 0x0F);
            return detail::decodeUTF8RangeProbe<Src, Dst, 0xA0, 0xBF, 1, 3>(p, end, cp);
        }
        else if(p[0] >= 0xE1 && p[0] <= 0xEC) {
            cp = Dst(p[0] & 0x0F);
            return detail::decodeUTF8RangeProbe<Src, Dst, 0x80, 0xBF, 1, 3>(p, end, cp);
        }
        else if(p[0] == 0xED) {
            cp = Dst(p[0] & 0x0F);
            return detail::decodeUTF8RangeProbe<Src, Dst, 0x80, 0x9F, 1, 3>(p, end, cp);
        }
        else if(p[0] >= 0xEE && p[0] <= 0xEF) {
            cp = Dst(p[0] & 0x0F);
            return detail::decodeUTF8RangeProbe<Src, Dst, 0x80, 0xBF, 1, 3>(p, end, cp);
        }
        // Four bytes
        else if(p[0] == 0xF0) {
            cp = Dst(p[0] & 0x07);
            return detail::decodeUTF8RangeProbe<Src, Dst, 0x90, 0xBF, 1, 4>(p, end, cp);
        }
        else if(p[0] >= 0xF1 && p[0] <= 0xF3) {
            cp = Dst(p[0] & 0x07);
            return detail::decodeUTF8RangeProbe<Src, Dst, 0x80, 0xBF, 1, 4>(p, end, cp);
        }
        else if(p[0] == 0xF4) {
            cp = Dst(p[0] & 0x07);
            return detail::decodeUTF8RangeProbe<Src, Dst, 0x80, 0x8F, 1, 4>(p, end, cp);
        }
        // Invalid code point
        else { cp = detail::getKReplacement(); return 1; }
    }

    // Writes 1-4 units, returns the new output pointer. cp must be a valid scalar value.
    template<UTF32Char Src, UTF8Char Dst>
    constexpr Dst* encodeUTF8(Src cp, Dst* out) {
        if(cp < 0x80)         { *out++ = Dst(cp); }
        else if(cp < 0x800)   { *out++ = Dst(0xC0 | (cp >> 6));
                                *out++ = Dst(0x80 | (cp & 0x3F)); }
        else if(cp < 0x10000) { *out++ = Dst(0xE0 | (cp >> 12));
                                *out++ = Dst(0x80 | ((cp >> 6) & 0x3F));
                                *out++ = Dst(0x80 | (cp & 0x3F)); }
        else                  { *out++ = Dst(0xF0 | (cp >> 18));
                                *out++ = Dst(0x80 | ((cp >> 12) & 0x3F));
                                *out++ = Dst(0x80 | ((cp >> 6) & 0x3F));
                                *out++ = Dst(0x80 | (cp & 0x3F)); }
        return out;
    }

    // Decodes one code point from [p, end). Returns the number of units consumed (always >= 1).
    // On ill-formed input, writes U+FFFD and consumes the maximal valid prefix (the Unicode-recommended practice)
    // Preconditions: p != end
    template<UTF16Char Src, UTF32Char Dst>
    constexpr size_t decodeUTF16(const Src* p, const Src* end, Dst& cp) {
        if(p[0] < 0xD800 || p[0] > 0xDFFF) { cp = p[0]; return 1; }
        if(p[0] <= 0xDBFF && p + 1 < end) {
            if(p[1] >= 0xDC00 && p[1] <= 0xDFFF) {
                cp = 0x10000 + ((Dst(p[0]) - 0xD800) << 10) + (Dst(p[1]) - 0xDC00);
                return 2;
            }
        }
        cp = detail::getKReplacement(); return 1; // lone surrogate
    }

    template<UTF32Char Src, UTF16Char Dst>
    constexpr Dst* encodeUtf16(Src cp, Dst* out) {
        if(cp < 0x10000) { *out++ = Dst(cp); }
        else {
            const uint32_t v = cp - 0x10000;
            *out++ = Dst(0xD800 + (v >> 10));
            *out++ = Dst(0xDC00 + (v & 0x3FF));
        }
        return out;
    }
}