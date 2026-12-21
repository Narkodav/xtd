#pragma once
#include "xtd/filesystem/PathCommon.h"

namespace xtd::filesystem {

    inline constexpr bool isPosixSeparator(char c) noexcept { return c == '/'; }
    template<class T> bool isPosixSeparator(T) = delete; // Delete implicit conversions from other types to char

    struct PosixSeparator {
        constexpr bool operator()(char c) const noexcept { return isPosixSeparator(c); }
    };

    // POSIX path view. Paths are plain bytes (usually UTF-8), the only separator is '/', and '\' is an ordinary
    // filename character.
    //
    //  - There is no root name, rootName() is always empty.
    //  - The root directory is the whole leading run of separators ("///a" has the root directory "///"), because
    //    a view cannot collapse it into a single '/'. normalize() collapses it. Exactly two leading slashes are not
    //    special (same as Linux), they are an ordinary root directory.
    //  - Like the Windows view this owns nothing and calls no OS code, so it can be used for paths of another
    //    system.
    template<>
    class PathViewBase<PathFlavour::Posix> : public xtd::containers::StringViewBase<char> {
    public:
        using CharType = char;
        using StringViewType = xtd::containers::StringViewBase<CharType>;
        using SizeType = typename StringViewType::SizeType;
        using PointerType = typename StringViewType::PointerType;
        using ConstPointerType = typename StringViewType::ConstPointerType;

        using IteratorType = typename StringViewType::ConstIteratorType;
        using ConstIteratorType = typename StringViewType::ConstIteratorType;

        using Base = xtd::containers::StringViewBase<char>;
        using RootInfo = detail::PathRootInfo;

        using Base::Base;

        enum class Type : uint8_t {
            Relative,       // Depends on the current working directory
            Absolute,       // Starts with a separator
        };

        constexpr PathViewBase() noexcept = default;
        constexpr ~PathViewBase() noexcept = default;

        constexpr PathViewBase(const PathViewBase&) noexcept = default;
        constexpr PathViewBase(PathViewBase&&) noexcept = default;
        constexpr PathViewBase& operator=(const PathViewBase&) noexcept = default;
        constexpr PathViewBase& operator=(PathViewBase&&) noexcept = default;

        constexpr PathViewBase(StringViewType v) noexcept : Base(v) {}

        constexpr const StringViewType& view() const noexcept { return *this; }

        constexpr Type type() const noexcept { return getRootInfo().dirLen != 0 ? Type::Absolute : Type::Relative; }
        constexpr bool isAbsolute() const noexcept { return type() == Type::Absolute; }
        constexpr bool isRelative() const noexcept { return type() == Type::Relative; }

        constexpr RootInfo getRootInfo() const noexcept { return getRootInfoImpl(); }

        constexpr StringViewType rootName() const noexcept { return rootNameHint(getRootInfo()); }
        constexpr StringViewType rootDirectory() const noexcept { return rootDirectoryHint(getRootInfo()); }
        constexpr xtd::containers::Pair<StringViewType, StringViewType> rootNameAndDir() const noexcept { return rootNameAndDirHint(getRootInfo()); }
        constexpr StringViewType rootPath() const noexcept { return rootPathHint(getRootInfo()); }
        // everything after the root
        constexpr StringViewType relativePath() const noexcept { return relativePathHint(getRootInfo()); }

        constexpr StringViewType rootNameHint(const RootInfo& rootInfo) const noexcept { return detail::rootNameOf(view(), rootInfo); }
        constexpr StringViewType rootDirectoryHint(const RootInfo& rootInfo) const noexcept { return detail::rootDirectoryOf(view(), rootInfo); }
        constexpr xtd::containers::Pair<StringViewType, StringViewType> rootNameAndDirHint(const RootInfo& rootInfo) const noexcept {
            return {detail::rootNameOf(view(), rootInfo), detail::rootDirectoryOf(view(), rootInfo)};
        }
        constexpr StringViewType rootPathHint(const RootInfo& rootInfo) const noexcept { return detail::rootPathOf(view(), rootInfo); }
        constexpr StringViewType relativePathHint(const RootInfo& rootInfo) const noexcept { return detail::relativePathOf(view(), rootInfo); }

        constexpr bool isDir() const noexcept { return detail::isDirPath(view(), getRootInfo(), PosixSeparator{}); }

        constexpr StringViewType parentPath() const noexcept { return parentPathHint(getRootInfo()); }
        constexpr StringViewType name() const noexcept { return nameHint(getRootInfo()); }
        constexpr StringViewType extension() const noexcept { return extensionHint(getRootInfo()); }
        constexpr StringViewType allExtensions() const noexcept { return allExtensionsHint(getRootInfo()); }
        constexpr StringViewType stem() const noexcept { return stemHint(getRootInfo()); }
        constexpr StringViewType stemBeforeAll() const noexcept { return stemBeforeAllHint(getRootInfo()); }

        // If no parent path returns rootPath
        constexpr StringViewType parentPathHint(const RootInfo& rootInfo) const noexcept { return detail::parentPathOf(view(), rootInfo, PosixSeparator{}); }
        // returns the name of the last component, which may or may not be a directory or a file, if the path is an explicit directory returns an empty string
        constexpr StringViewType nameHint(const RootInfo& rootInfo) const noexcept { return detail::nameOf(view(), rootInfo, PosixSeparator{}); }
        constexpr StringViewType extensionHint(const RootInfo& rootInfo) const noexcept { return detail::extensionOf(nameHint(rootInfo)); }
        constexpr StringViewType allExtensionsHint(const RootInfo& rootInfo) const noexcept { return detail::allExtensionsOf(nameHint(rootInfo)); }
        constexpr StringViewType stemHint(const RootInfo& rootInfo) const noexcept { return detail::stemOf(nameHint(rootInfo)); }
        constexpr StringViewType stemBeforeAllHint(const RootInfo& rootInfo) const noexcept { return detail::stemBeforeAllOf(nameHint(rootInfo)); }

        constexpr bool hasRootName() const noexcept { return false; }
        constexpr bool hasRootDirectory() const noexcept { return getRootInfo().dirLen != 0; }
        constexpr bool hasRootPath() const noexcept { return hasRootDirectory(); }
        constexpr bool hasRelativePath() const noexcept { return !relativePath().empty(); }
        constexpr bool hasParentPath() const noexcept { return !parentPath().empty(); }
        constexpr bool hasName() const noexcept { return !name().empty(); }
        constexpr bool hasStem() const noexcept { return !stem().empty(); }
        constexpr bool hasExtension() const noexcept { return !extension().empty(); }

        // Component wise, "/foo/bar" does not start with "/foo/b". Repeated and trailing separators are ignored.
        constexpr bool startsWith(PathViewBase other) const noexcept {
            return detail::startsWithPath(view(), getRootInfo(), other.view(), other.getRootInfo(), PosixSeparator{});
        }
        constexpr bool endsWith(PathViewBase other) const noexcept {
            return detail::endsWithPath(view(), getRootInfo(), other.view(), other.getRootInfo(), PosixSeparator{});
        }

        // The native POSIX format and the generic format are the same thing, these are plain copies and exist so that
        // code can be written once for both flavours. Returns written characters.
        constexpr SizeType toNative(xtd::containers::Span<char> dst) const noexcept { return detail::copyChecked(view(), dst); }
        constexpr SizeType toGeneric(xtd::containers::Span<char> dst) const noexcept { return detail::copyChecked(view(), dst); }

        // Normalizes the path: strips all ./ and ../ if possible, collapses multiple separators like /// into one.
        // A trailing separator (or a trailing "." / ".." component, which also denotes a directory) is preserved as
        // a single trailing separator.
        // Worst case growth is 1 char: "." -> "./" and ".." -> "../" (everything else shrinks or stays equal)
        // If the path was not empty and directory traversal made it empty, the path is normalized to "./"
        // If the path was empty the normalized path is also empty
        // A ".." that would climb above the root is dropped ("/.." -> "/"), in a relative path it is kept.
        // The destination must have at least size() + 1 capacity
        // Returns written bytes
        constexpr SizeType normalize(xtd::containers::Span<char> dst) const noexcept {
            if(empty()) return 0;
            XTD_DEBUG_VERIFY(dst.size() >= size() + 1, "Destination must have at least size() + 1 elements");
            auto rootInfo = getRootInfo();
            const bool rooted = rootInfo.dirLen;
            size_t out = 0;
            if(rooted) dst[out++] = '/';
            out = detail::normalizeComponents(relativePathHint(rootInfo), dst, out, rooted, '/', PosixSeparator{});
            if(out == 0) { // everything collapsed
                dst[0] = '.'; dst[1] = '/';
                return 2;
            }
            return out;
        }

        // Replaces the extension if it exits, if it doesn't appends an extension instead
        constexpr SizeType replaceExtension(xtd::containers::Span<char> dst, StringViewType replacement) const noexcept {
            return detail::replaceExtensionOf(view(), getRootInfo(), replacement, dst, PosixSeparator{});
        }
        constexpr SizeType replaceAllExtensions(xtd::containers::Span<char> dst, StringViewType replacement) const noexcept {
            return detail::replaceAllExtensionsOf(view(), getRootInfo(), replacement, dst, PosixSeparator{});
        }
        constexpr SizeType removeExtension(xtd::containers::Span<char> dst) const noexcept {
            return detail::removeExtensionOf(view(), getRootInfo(), dst, PosixSeparator{});
        }
        constexpr SizeType removeAllExtensions(xtd::containers::Span<char> dst) const noexcept {
            return detail::removeAllExtensionsOf(view(), getRootInfo(), dst, PosixSeparator{});
        }

        // pops an object, returns new size
        constexpr SizeType popBack(xtd::containers::Span<char> dst) const noexcept {
            return detail::popBackOf(view(), getRootInfo(), dst, PosixSeparator{});
        }

        // pushes an object, returns new size, this a lexicographic append
        constexpr SizeType pushBack(xtd::containers::Span<char> dst, StringViewType object) const noexcept {
            return detail::pushBackOf(view(), getRootInfo(), object, dst, PosixSeparator{}, '/');
        }

        constexpr SizeType replaceObject(xtd::containers::Span<char> dst, StringViewType replacement) const noexcept {
            return detail::replaceNameOf(view(), getRootInfo(), replacement, dst, PosixSeparator{});
        }

    private:
        constexpr RootInfo getRootInfoImpl() const noexcept {
            uint32_t n = 0;
            while(n < size() && isPosixSeparator((*this)[n])) ++n;
            return { 0, n };
        }
    };

    // Joins `r` onto `l`, same semantics as std::filesystem::operator/ and pathlib: if `r` is absolute the result is
    // `r`, otherwise `r` is appended with a separator if one is needed. See detail::joinInto for the full rules.
    // Dst must be at least l.size() + r.size() + 1
    // Purely lexical, never normalizes ("a" / ".." is "a/.."), and an absolute `r` escapes `l`, so never use join
    // alone to confine untrusted input to a directory, normalize and check startsWith afterwards.
    inline size_t join(xtd::containers::Span<char> dst, PathViewBase<PathFlavour::Posix> l, PathViewBase<PathFlavour::Posix> r) {
        return detail::joinInto(dst, l.view(), l.getRootInfo(), r.view(), r.getRootInfo(), PosixSeparator{}, '/');
    }
}
