#pragma once
#include "xtd/StdHeaders.h"
#include "xtd/containers/Array.h"
#include "xtd/utility/Traits.h"

namespace xtd::utility {

    namespace detail {
        constexpr char32_t getKReplacement() { return 0xFFFD; }

        template<uint8_t byte1Lo, uint8_t byte1Hi, size_t index, size_t count, typename IteratorSrc, UTF32Char Dst>
        constexpr size_t decodeUTF8RangeProbe(IteratorSrc p, IteratorSrc end, Dst& cp) {
                if constexpr(index >= count) {
                    return count;
                }
                else {
                    if(p + index < end && static_cast<uint8_t>(p[index]) >= byte1Lo && static_cast<uint8_t>(p[index]) <= byte1Hi) {
                        cp = (cp << 6) | Dst(p[index] & 0x3F);
                        return decodeUTF8RangeProbe<0x80, 0xBF, index + 1, count>(p, end, cp);
                    }
                    else { cp = getKReplacement(); return index; }
                }
        }
    }

    // Decodes one code point from [p, end). Returns the number of units consumed (always >= 1).
    // On ill-formed input, writes U+FFFD and consumes the maximal valid prefix (the Unicode-recommended practice)
    // Preconditions: p != end
    template<typename IteratorSrc, UTF32Char Dst>
    constexpr size_t decodeUTF8(IteratorSrc p, IteratorSrc end, Dst& cp) {
        if (p == end) {
            cp = detail::getKReplacement();
            return 0;
        }
        // One byte
        if(static_cast<uint8_t>(p[0]) <= 0x7F) { cp = Dst(p[0]); return 1; }
        // Two bytes
        else if(static_cast<uint8_t>(p[0]) >= 0xC2 && static_cast<uint8_t>(p[0]) <= 0xDF) {
            cp = Dst(p[0] & 0x1F);
            return detail::decodeUTF8RangeProbe<0x80, 0xBF, 1, 2>(p, end, cp);
        }
        // Three bytes
        else if(static_cast<uint8_t>(p[0]) == 0xE0) {
            cp = Dst(p[0] & 0x0F);
            return detail::decodeUTF8RangeProbe<0xA0, 0xBF, 1, 3>(p, end, cp);
        }
        else if(static_cast<uint8_t>(p[0]) >= 0xE1 && static_cast<uint8_t>(p[0]) <= 0xEC) {
            cp = Dst(p[0] & 0x0F);
            return detail::decodeUTF8RangeProbe<0x80, 0xBF, 1, 3>(p, end, cp);
        }
        else if(static_cast<uint8_t>(p[0]) == 0xED) {
            cp = Dst(p[0] & 0x0F);
            return detail::decodeUTF8RangeProbe<0x80, 0x9F, 1, 3>(p, end, cp);
        }
        else if(static_cast<uint8_t>(p[0]) >= 0xEE && static_cast<uint8_t>(p[0]) <= 0xEF) {
            cp = Dst(p[0] & 0x0F);
            return detail::decodeUTF8RangeProbe<0x80, 0xBF, 1, 3>(p, end, cp);
        }
        // Four bytes
        else if(static_cast<uint8_t>(p[0]) == 0xF0) {
            cp = Dst(p[0] & 0x07);
            return detail::decodeUTF8RangeProbe<0x90, 0xBF, 1, 4>(p, end, cp);
        }
        else if(static_cast<uint8_t>(p[0]) >= 0xF1 && static_cast<uint8_t>(p[0]) <= 0xF3) {
            cp = Dst(p[0] & 0x07);
            return detail::decodeUTF8RangeProbe<0x80, 0xBF, 1, 4>(p, end, cp);
        }
        else if(static_cast<uint8_t>(p[0]) == 0xF4) {
            cp = Dst(p[0] & 0x07);
            return detail::decodeUTF8RangeProbe<0x80, 0x8F, 1, 4>(p, end, cp);
        }
        // Invalid code point
        else { cp = detail::getKReplacement(); return 1; }
    }

    // Writes 1-4 units, returns the new output pointer. cp must be a valid scalar value.
    template<UTF32Char Src, typename IteratorDst>
    constexpr IteratorDst encodeUTF8(Src cp, IteratorDst out) {
        if(static_cast<uint32_t>(cp) < 0x80) {  
            *out++ = (cp); }
        else if(static_cast<uint32_t>(cp) < 0x800) {  
            *out++ = (0xC0 | (cp >> 6));
            *out++ = (0x80 | (cp & 0x3F)); }
        else if(static_cast<uint32_t>(cp) < 0x10000) {  
            *out++ = (0xE0 | (cp >> 12));
            *out++ = (0x80 | ((cp >> 6) & 0x3F));
            *out++ = (0x80 | (cp & 0x3F)); }
        else {  
            *out++ = (0xF0 | (cp >> 18));
            *out++ = (0x80 | ((cp >> 12) & 0x3F));
            *out++ = (0x80 | ((cp >> 6) & 0x3F));
            *out++ = (0x80 | (cp & 0x3F)); 
        }
        return out;
    }

    // Decodes one code point from [p, end). Returns the number of units consumed (always >= 1).
    // On ill-formed input, writes U+FFFD and consumes the maximal valid prefix (the Unicode-recommended practice)
    // Preconditions: p != end
    template<typename IteratorSrc, UTF32Char Dst>
    constexpr size_t decodeUTF16(IteratorSrc p, IteratorSrc end, Dst& cp) {
        if(static_cast<uint16_t>(p[0]) < 0xD800 || static_cast<uint16_t>(p[0]) > 0xDFFF) { cp = p[0]; return 1; }
        if(static_cast<uint16_t>(p[0]) <= 0xDBFF && p + 1 < end) {
            if(static_cast<uint16_t>(p[1]) >= 0xDC00 && static_cast<uint16_t>(p[1]) <= 0xDFFF) {
                cp = 0x10000 + ((Dst(p[0]) - 0xD800) << 10) + (Dst(p[1]) - 0xDC00);
                return 2;
            }
        }
        cp = detail::getKReplacement(); return 1; // lone surrogate
    }

    template<UTF32Char Src, typename IteratorDst>
    constexpr IteratorDst encodeUtf16(Src cp, IteratorDst out) {
        if(static_cast<uint32_t>(cp) < 0x10000) { *out++ = (cp); }
        else {
            const uint32_t v = cp - 0x10000;
            *out++ = (0xD800 + (v >> 10));
            *out++ = (0xDC00 + (v & 0x3FF));
        }
        return out;
    }

    // Converts [first, last) from UTF-8 to UTF-16, writing to out. Returns the new output iterator.
    // Ill-formed input produces U+FFFD (one per maximal invalid prefix, as in decodeUTF8).
    // The caller must ensure out has room for up to (last - first) UTF-16 units:
    // every UTF-8 sequence yields at most as many UTF-16 units as it has bytes, so source size must be at least equal to destination size
    // Source must be random access (decodeUTF8 indexes into it).
    template<typename IteratorSrc, typename IteratorDst>
    constexpr IteratorDst convertUTF8ToUTF16(IteratorSrc first, IteratorSrc last, IteratorDst out) {
        while(first != last) {
            char32_t cp = 0;
            first += decodeUTF8(first, last, cp);
            out = encodeUtf16(cp, out);
        }
        return out;
    }

    // Converts [first, last) from UTF-8 to UTF-32, writing to out. Returns the new output iterator.
    // Ill-formed input produces U+FFFD (one per maximal invalid prefix, as in decodeUTF8).
    // The caller must ensure out has room for up to (last - first) UTF-32 units:
    // every UTF-8 sequence yields at most as many UTF-32 units as it has bytes, so source size must be at least equal to destination size
    // Source must be random access (decodeUTF8 indexes into it).
    template<typename IteratorSrc, typename IteratorDst>
    constexpr IteratorDst convertUTF8ToUTF32(IteratorSrc first, IteratorSrc last, IteratorDst out) {
        while(first != last) {
            first += decodeUTF8(first, last, *out);
            ++out;
        }
        return out;
    }

    // Converts [first, last) from UTF-16 to UTF-32, writing to out. Returns the new output iterator.
    // Ill-formed input produces U+FFFD (one per maximal invalid prefix, as in decodeUTF8).
    // The caller must ensure out has room for up to (last - first) UTF-32 units:
    // every UTF-16 sequence yields at most as many UTF-32 units as it has limbs, so source size must be at least equal to destination size
    // Source must be random access (decodeUTF16 indexes into it).
    template<typename IteratorSrc, typename IteratorDst>
    constexpr IteratorDst convertUTF16ToUTF32(IteratorSrc first, IteratorSrc last, IteratorDst out) {
        while(first != last) {
            first += decodeUTF16(first, last, *out);
            ++out;
        }
        return out;
    }

    // Converts [first, last) from UTF-16 to UTF-8, writing to out. Returns the new output iterator.
    // Lone surrogates produce U+FFFD (as in decodeUTF16), so the output is always well-formed UTF-8.
    // The caller must ensure out has room for up to 3 * (last - first) bytes:
    // the worst case is a BMP character needing 3 bytes per UTF-16 unit.
    // Source must be random access (decodeUTF16 indexes into it).
    template<typename IteratorSrc, typename IteratorDst>
    constexpr IteratorDst convertUTF16ToUTF8(IteratorSrc first, IteratorSrc last, IteratorDst out) {
        while(first != last) {
            char32_t cp = 0;
            first += decodeUTF16(first, last, cp);
            out = encodeUTF8(cp, out);
        }
        return out;
    }

    // Converts [first, last) from UTF-32 to UTF-8, writing to out. Returns the new output iterator.
    // The caller must ensure out has room for up to 4 * (last - first) bytes:
    // the worst case is a BMP character needing 4 bytes per UTF-32 unit.
    // Source must be random access (encodeUTF8 indexes into it).
    template<typename IteratorSrc, typename IteratorDst>
    constexpr IteratorDst convertUTF32ToUTF8(IteratorSrc first, IteratorSrc last, IteratorDst out) {
        while(first != last) {
            out = encodeUTF8(*first, out); 
            ++first;
        }
        return out;
    }

    // Converts [first, last) from UTF-32 to UTF-16, writing to out. Returns the new output iterator.
    // The caller must ensure out has room for up to 2 * (last - first) bytes:
    // the worst case is a BMP character needing 2 bytes per UTF-32 unit.
    // Source must be random access (encodeUTF16 indexes into it).
    template<typename IteratorSrc, typename IteratorDst>
    constexpr IteratorDst convertUTF32ToUTF16(IteratorSrc first, IteratorSrc last, IteratorDst out) {
        while(first != last) {
            out = encodeUTF16(*first, out); 
            ++first;
        }
        return out;
    }
}