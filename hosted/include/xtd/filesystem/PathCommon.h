#pragma once
#include "xtd/StdHeaders.h"
#include "xtd/debug/Checks.h"
#include "xtd/utility/Functions.h"
#include "xtd/utility/Traits.h"

#include "xtd/platform/Macros.h"

#include "xtd/containers/StringView.h"
#include "xtd/utility/UTFUtils.h"

// Flavour independent path algorithms.
//
// Everything here is a free function template that is parameterised on
//   V      - the view type (xtd::containers::StringViewBase<char / wchar_t>)
//   IsSep  - a functor `bool(CharType)` that says whether a character is a separator
//   outSep - the separator character that is *written* by functions that produce text
// plus the PathRootInfo of the path, which the flavour computes (this is the only part that is
// really different between Windows and POSIX). Nothing in here touches the OS.
//
// Functions that write take a destination span-like `D` (anything with size(), begin() and operator[]),
// return the number of characters written, and never null terminate. The destination must not overlap
// the source path.

namespace xtd::filesystem {

    // Python like, choice between the platform path flavour can be explicit
    enum class PathFlavour {
        Windows,
        Posix,
        Native
    };

    // Path views own no OS handles and call no OS code, so posix paths can safely exist on windows and vice versa,
    // it might be useful if you need to lookup a windows path on a wsl machine
    template<PathFlavour flavour = PathFlavour::Native>
    class PathViewBase;

    namespace detail {
        struct PathRootInfo {
            uint32_t nameLen;   // rootName = [0, nameLen)
            uint32_t dirLen;    // rootDirectory = [nameLen, nameLen + dirLen)
        };

        // ------------------------------------------------------------------------------------------------
        // Slicing
        // ------------------------------------------------------------------------------------------------

        template<class V>
        constexpr V slice(const V& v, size_t from, size_t to) noexcept {
            return v.substr(v.begin() + from, v.begin() + to);
        }

        template<class V>
        constexpr size_t offsetOf(const V& whole, const V& part) noexcept {
            return size_t(part.begin() - whole.begin());
        }

        template<class V, class C>
        constexpr bool startsWithLiteral(const V& v, const C* literal) noexcept {
            size_t i = 0;
            for(; literal[i] != 0; ++i) if(i >= v.size() || v[i] != literal[i]) return false;
            return true;
        }

        template<class V>
        constexpr V rootNameOf(const V& p, PathRootInfo r) noexcept { return slice(p, 0, r.nameLen); }
        template<class V>
        constexpr V rootDirectoryOf(const V& p, PathRootInfo r) noexcept { return slice(p, r.nameLen, size_t(r.nameLen) + r.dirLen); }
        template<class V>
        constexpr V rootPathOf(const V& p, PathRootInfo r) noexcept { return slice(p, 0, size_t(r.nameLen) + r.dirLen); }
        // everything after the root
        template<class V>
        constexpr V relativePathOf(const V& p, PathRootInfo r) noexcept { return slice(p, size_t(r.nameLen) + r.dirLen, p.size()); }

        // ------------------------------------------------------------------------------------------------
        // Components
        // ------------------------------------------------------------------------------------------------

        // Index of the last separator, v.size() if there is none
        template<class V, class IsSep>
        constexpr size_t findLastSeparator(const V& v, IsSep isSep) noexcept {
            for(size_t i = v.size(); i > 0; --i) if(isSep(v[i - 1])) return i - 1;
            return v.size();
        }

        // Equal text, doesn't check separators, use to match objects
        template<class V>
        constexpr bool sameText(const V& a, const V& b) noexcept {
            if(a.size() != b.size()) return false;
            for(size_t i = 0; i < a.size(); ++i) if(a[i] != b[i]) return false;
            return true;
        }

        // This is neede to match UNC name on windows
        template<class V, class IsSep>
        constexpr bool sameTextWithSeparators(const V& a, const V& b, IsSep isSep) noexcept {
            if(a.size() != b.size()) return false;
            for(size_t i = 0; i < a.size(); ++i) {
                if(isSep(a[i]) && isSep(b[i])) continue;
                if(a[i] != b[i]) return false;
            }
            return true;
        }

        // Walks the non empty components of a *relative* path front to back. Returns false at the end.
        template<class V, class IsSep>
        constexpr bool nextComponent(const V& rel, size_t& pos, V& out, IsSep isSep) noexcept {
            while(pos < rel.size() && isSep(rel[pos])) ++pos;
            if(pos >= rel.size()) return false;
            const size_t start = pos;
            while(pos < rel.size() && !isSep(rel[pos])) ++pos;
            out = slice(rel, start, pos);
            return true;
        }

        // Same, back to front. `pos` starts at rel.size().
        template<class V, class IsSep>
        constexpr bool prevComponent(const V& rel, size_t& pos, V& out, IsSep isSep) noexcept {
            while(pos > 0 && isSep(rel[pos - 1])) --pos;
            if(pos == 0) return false;
            const size_t end = pos;
            while(pos > 0 && !isSep(rel[pos - 1])) --pos;
            out = slice(rel, pos, end);
            return true;
        }

        template<class V>
        constexpr bool isDotName(const V& n) noexcept { return n.size() == 1 && n[0] == '.'; }
        template<class V>
        constexpr bool isDotDotName(const V& n) noexcept { return n.size() == 2 && n[0] == '.' && n[1] == '.'; }

        // ------------------------------------------------------------------------------------------------
        // Decomposition
        // ------------------------------------------------------------------------------------------------

        // True for an empty relative part or one that ends in a separator
        template<class V, class IsSep>
        constexpr bool isDirPath(const V& p, PathRootInfo info, IsSep isSep) noexcept {
            const V rel = relativePathOf(p, info);
            return rel.empty() || isSep(rel[rel.size() - 1]);
        }

        // Everything before the last separator (repeated separators collapsed away), if there is none returns the root path
        template<class V, class IsSep>
        constexpr V parentPathOf(const V& p, PathRootInfo info, IsSep isSep) noexcept {
            const V rel = relativePathOf(p, info);
            size_t i = findLastSeparator(rel, isSep);
            if(i == rel.size()) return rootPathOf(p, info);
            while(i > 0 && isSep(rel[i - 1])) --i;
            return slice(p, 0, size_t(info.nameLen) + info.dirLen + i);
        }

        // The last component. Empty if the path is an explicit directory (ends with a separator)
        template<class V, class IsSep>
        constexpr V nameOf(const V& p, PathRootInfo info, IsSep isSep) noexcept {
            const V rel = relativePathOf(p, info);
            const size_t i = findLastSeparator(rel, isSep);
            if(i == rel.size()) return rel;
            return slice(rel, i + 1, rel.size());
        }

        // The extension and stem functions work on a name. A leading dot belongs to the name (".gitignore" has no
        // extension) and "." and ".." have none either.
        // They return the index of the dot that starts the extension, name.size() if there is none.
        template<class V>
        constexpr size_t lastExtensionDot(const V& name) noexcept {
            if(name.size() <= 1 || isDotDotName(name)) return name.size();
            for(size_t i = name.size(); i > 1; --i) if(name[i - 1] == '.') return i - 1;
            return name.size();
        }
        template<class V>
        constexpr size_t firstExtensionDot(const V& name) noexcept {
            if(name.size() <= 1 || isDotDotName(name)) return name.size();
            for(size_t i = 1; i < name.size(); ++i) if(name[i] == '.') return i;
            return name.size();
        }

        template<class V>
        constexpr V extensionOf(const V& name) noexcept { return slice(name, lastExtensionDot(name), name.size()); }
        template<class V>
        constexpr V allExtensionsOf(const V& name) noexcept { return slice(name, firstExtensionDot(name), name.size()); }
        template<class V>
        constexpr V stemOf(const V& name) noexcept { return slice(name, 0, lastExtensionDot(name)); }
        template<class V>
        constexpr V stemBeforeAllOf(const V& name) noexcept { return slice(name, 0, firstExtensionDot(name)); }

        // ------------------------------------------------------------------------------------------------
        // Component wise comparison. Repeated and trailing separators are ignored.
        // ------------------------------------------------------------------------------------------------

        // Every component of b must be matched by the same component of a, in order, starting at the front.
        // `whole` additionally requires that a has no components left.
        template<bool whole, class V, class IsSep>
        constexpr bool matchComponents(const V& a, const V& b, IsSep&& isSep) noexcept {
            size_t ap = 0, bp = 0;
            V ac, bc;
            while(nextComponent(b, bp, bc, isSep)) {
                if(!nextComponent(a, ap, ac, isSep) || !sameText(ac, bc)) return false;
            }
            if constexpr (whole) return !nextComponent(a, ap, ac, isSep);
            else return true;
        }

        // Whole components, "/a/bc" does not start with "/a/b". "/a/b/c" starts with "/a/b" and "/a/b/".
        template<class V, class IsSep>
        constexpr bool startsWithPath(const V& a, PathRootInfo ai, const V& b, PathRootInfo bi, IsSep&& isSep) noexcept {
            if(b.empty()) return true;
            if(a.empty()) return false;
            if(!sameTextWithSeparators(rootNameOf(a, ai), rootNameOf(b, bi), isSep)) return false;
            if(rootDirectoryOf(a, ai).empty() != rootDirectoryOf(b, bi).empty()) return false;
            const V aRel = relativePathOf(a, ai);
            const V bRel = relativePathOf(b, bi);
            return matchComponents<false>(aRel, bRel, isSep);
        }

        // Whole components. A suffix that contains a root has to be the entire path.
        template<class V, class IsSep>
        constexpr bool endsWithPath(const V& a, PathRootInfo ai, const V& b, PathRootInfo bi, IsSep&& isSep) noexcept {
            if(b.empty()) return true;
            if(a.empty()) return false;
            const V aRel = relativePathOf(a, ai);
            const V bRel = relativePathOf(b, bi);

            if(!rootNameOf(b, bi).empty() || !rootDirectoryOf(b, bi).empty()) {
                return sameTextWithSeparators(rootNameOf(a, ai), rootNameOf(b, bi), isSep) && 
                    rootDirectoryOf(a, ai).empty() == rootDirectoryOf(b, bi).empty() &&
                    matchComponents<true>(aRel, bRel, isSep);
            }
            size_t ap = aRel.size(), bp = bRel.size();
            V ac, bc;
            while(prevComponent(bRel, bp, bc, isSep)) {
                if(!prevComponent(aRel, ap, ac, isSep) || !sameText(ac, bc)) return false;
            }
            return true;
        }

        // ------------------------------------------------------------------------------------------------
        // Writing
        // ------------------------------------------------------------------------------------------------

        template<class V, class D>
        constexpr size_t copyView(const V& src, D dst, size_t at) noexcept {
            if(src.empty()) return 0;
            xtd::utility::memcpy(src.begin(), src.end(), dst.begin() + at);
            return src.size();
        }

        template<class V, class D>
        constexpr size_t copyChecked(const V& src, D dst) noexcept {
            XTD_DEBUG_VERIFY(dst.size() >= src.size(), "Destination must be at least as big as size");
            return copyView(src, dst, 0);
        }

        // Every separator becomes `to`
        template<class V, class D, class IsSep, class C>
        constexpr size_t translateSeparators(const V& src, D dst, IsSep isSep, C to) noexcept {
            XTD_DEBUG_VERIFY(dst.size() >= src.size(), "Destination must be at least as big as size");
            for(size_t i = 0; i < src.size(); ++i) dst[i] = isSep(src[i]) ? to : src[i];
            return src.size();
        }

        // p[0, cut) followed by replacement
        template<class V, class D>
        constexpr size_t replaceTail(const V& p, size_t cut, const V& replacement, D dst) noexcept {
            XTD_DEBUG_VERIFY(dst.size() >= cut + replacement.size(), "Destination is too small");
            size_t i = copyView(slice(p, 0, cut), dst, 0);
            i += copyView(replacement, dst, i);
            return i;
        }

        // Replaces the extension if it exists, otherwise appends. The replacement should contain the leading dot.
        template<class V, class D, class IsSep>
        constexpr size_t replaceExtensionOf(const V& p, PathRootInfo info, const V& replacement, D dst, IsSep isSep) noexcept {
            const V ext = extensionOf(nameOf(p, info, isSep));
            return replaceTail(p, offsetOf(p, ext), replacement, dst);
        }
        template<class V, class D, class IsSep>
        constexpr size_t replaceAllExtensionsOf(const V& p, PathRootInfo info, const V& replacement, D dst, IsSep isSep) noexcept {
            const V ext = allExtensionsOf(nameOf(p, info, isSep));
            return replaceTail(p, offsetOf(p, ext), replacement, dst);
        }
        template<class V, class D, class IsSep>
        constexpr size_t removeExtensionOf(const V& p, PathRootInfo info, D dst, IsSep isSep) noexcept {
            return replaceExtensionOf(p, info, V{}, dst, isSep);
        }
        template<class V, class D, class IsSep>
        constexpr size_t removeAllExtensionsOf(const V& p, PathRootInfo info, D dst, IsSep isSep) noexcept {
            return replaceAllExtensionsOf(p, info, V{}, dst, isSep);
        }

        // Replaces the last component (appends if the path is an explicit directory)
        template<class V, class D, class IsSep>
        constexpr size_t replaceNameOf(const V& p, PathRootInfo info, const V& replacement, D dst, IsSep isSep) noexcept {
            const V n = nameOf(p, info, isSep);
            return replaceTail(p, offsetOf(p, n), replacement, dst);
        }

        // Removes the last component, same text as parentPathOf
        template<class V, class D, class IsSep>
        constexpr size_t popBackOf(const V& p, PathRootInfo info, D dst, IsSep isSep) noexcept {
            return copyChecked(parentPathOf(p, info, isSep), dst);
        }

        // Lexical append of one object, inserts a separator if needed. Dst needs p.size() + 1 + object.size()
        template<class V, class D, class IsSep, class C>
        constexpr size_t pushBackOf(const V& p, PathRootInfo info, const V& object, D dst, IsSep isSep, C outSep) noexcept {
            const V rel = relativePathOf(p, info);
            const bool needSep = !rel.empty() && !isSep(rel[rel.size() - 1]);
            XTD_DEBUG_VERIFY(dst.size() >= p.size() + (needSep ? 1 : 0) + object.size(), "Destination is too small");
            size_t i = copyView(p, dst, 0);
            if(needSep) dst[i++] = outSep;
            i += copyView(object, dst, i);
            return i;
        }

        // Join, with the std::filesystem::operator/ and pathlib semantics. Rules, checked in order:
        //   1. `r` has a root name and it differs from l   -> result is `r`
        //   2. `r` has a root directory                    -> keep l root name, replace everything after it
        //   3. `r` has the same root name, no root dir     -> append the part after the root name
        //   4. otherwise                                   -> append, inserting a separator if needed
        // Dst must be at least l.size() + r.size() + 1
        template<class V, class D, class IsSep, class C>
        constexpr size_t joinInto(D dst, const V& l, PathRootInfo li, const V& r, PathRootInfo ri, IsSep isSep, C outSep) noexcept {
            XTD_DEBUG_VERIFY(dst.size() >= l.size() + r.size() + 1, "Destination size must be at least l.size() + r.size() + 1");
            if(l.empty()) return copyView(r, dst, 0);
            const V lName = rootNameOf(l, li);
            const V rName = rootNameOf(r, ri);
            if(!rName.empty() && !sameText(lName, rName)) return copyView(r, dst, 0);
            const V rDir = rootDirectoryOf(r, ri);
            size_t i = 0;
            if(!rDir.empty()) {
                i += copyView(lName, dst, i);
                i += copyView(rDir, dst, i);
                i += copyView(relativePathOf(r, ri), dst, i);
                return i;
            }
            i += copyView(rootPathOf(l, li), dst, i);
            const V lRel = relativePathOf(l, li);
            i += copyView(lRel, dst, i);
            if(!lRel.empty() && !isSep(lRel[lRel.size() - 1])) dst[i++] = outSep;
            i += copyView(relativePathOf(r, ri), dst, i);
            return i;
        }

        // Normalizes a relative part, writing into dst starting at `base` (the caller has already written the root
        // and `base` is the number of characters written so far). Returns the new end.
        //  - "." and repeated separators vanish, ".." pops the previous component
        //  - a ".." that has nothing to pop is dropped when the path is `rooted`, kept otherwise
        //  - a trailing separator, or a trailing "." / ".." component, leaves a single trailing separator
        // Nothing is written past (base + rel.size() + 1).
        // Should be safe to call if rel and dst point to the same memory
        template<class V, class D, class IsSep, class C>
        constexpr size_t normalizeComponents(const V& rel, D dst, size_t base, bool rooted, C outSep, IsSep isSep) noexcept {
            const bool endsWithSep = !rel.empty() && isSep(rel[rel.size() - 1]);
            size_t out = base;
            size_t pos = 0;
            bool lastIsPlain = false; // the last token was a regular name, so its separator is only kept if the input had one
            V comp;
            while(nextComponent(rel, pos, comp, isSep)) {
                if(isDotName(comp)) { lastIsPlain = false; continue; }
                if(isDotDotName(comp)) {
                    lastIsPlain = false;
                    if(out > base) {
                        // last written component is [start, sepIdx)
                        const size_t sepIdx = out - 1;
                        size_t start = sepIdx;
                        while(start > base && dst[start - 1] != outSep) --start;
                        const bool prevIsDotDot = (sepIdx - start == 2) && dst[start] == '.' && dst[start + 1] == '.';
                        if(!prevIsDotDot) { out = start; continue; }
                    } else if(rooted) {
                        continue;
                    }
                    // keep the ".." and write it like a regular object
                } else {
                    lastIsPlain = true;
                }
                out += copyView(comp, dst, out);
                dst[out++] = outSep;
            }
            if(out > base && lastIsPlain && !endsWithSep) --out;
            return out;
        }

    } // namespace detail
}
