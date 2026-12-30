#pragma once
#include "xtd/filesystem/PathCommon.h"

// (the planned functionality notes were left out of this file on purpose, keep them in your own copy)

namespace xtd::filesystem {

    inline constexpr bool isWinSeparator(wchar_t c) noexcept { return c == L'\\' || c == L'/'; }
    template<class T> bool isWinSeparator(T) = delete; // Delete implicit conversions from other types to wchar_t

    struct WinSeparator {
        constexpr bool operator()(wchar_t c) const noexcept { return isWinSeparator(c); }
    };

    template<>
    class PathViewBase<PathFlavour::Windows> : public xtd::containers::StringViewBase<wchar_t> {
    public:
        using CharType = wchar_t;
        using StringViewType = xtd::containers::StringViewBase<CharType>;
        using SizeType = typename StringViewType::SizeType;
        using PointerType = typename StringViewType::PointerType;
        using ConstPointerType = typename StringViewType::ConstPointerType;

        using IteratorType = typename StringViewType::ConstIteratorType;
        using ConstIteratorType = typename StringViewType::ConstIteratorType;

        using Base = xtd::containers::StringViewBase<wchar_t>;
        using RootInfo = detail::PathRootInfo;

        using Base::Base;

        enum class Type : uint8_t {
            Relative,       // Path is a relative path, depends on process state: cwd, current drive, or per-drive cwd
            Absolute,       // Path clearly defines which drive and directory to look up without ties to the process state, POSIX /foo, Windows C:\foo

            // Technically windows only, but some partitions like Cygwin have it too
            UNC,            // Path is shared resource on a local network using UNC convention, //server/share/resource (root name spans two components)

            // Windows only, in this case the prefix is root path and everything else is treated as a literal path
            Verbatim,       // Path is passed literally as is with almost no formatting, note that paths like \\?\C:\a\..\b literally ask for a directory called .. (root name = \\?\)
            DeviceNS,       // Path is a name of a device, \\.\C: asks for a volume C as a raw device, \\.\COM10 is a serial port   (root name = \\.\)
            NT,             // Driver level path, \??\C:\a\..\b asks to go to a directory \??, find object C:, which is a symlink to \Device\HarddiskVolume3 and the literally go to a\..\b, (root name = \??\)

            Unknown,        // shouldn't happen because every path that is not Absolute, UNC or Verbatim is treated as relative
        };

        constexpr PathViewBase() noexcept = default;
        constexpr ~PathViewBase() noexcept = default;

        constexpr PathViewBase(const PathViewBase&) noexcept = default;
        constexpr PathViewBase(PathViewBase&&) noexcept = default;
        constexpr PathViewBase& operator=(const PathViewBase&) noexcept = default;
        constexpr PathViewBase& operator=(PathViewBase&&) noexcept = default;

        constexpr PathViewBase(StringViewType v) noexcept : Base(v) {}

        constexpr const StringViewType& view() const noexcept { return *this; }

        constexpr Type type() const noexcept { return getType(); }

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

        constexpr bool isDir() const noexcept { return detail::isDirPath(view(), getRootInfo(), WinSeparator{}); }

        constexpr StringViewType parentPath() const noexcept { return parentPathHint(getRootInfo()); }
        constexpr StringViewType name() const noexcept { return nameHint(getRootInfo()); }
        constexpr StringViewType extension() const noexcept { return extensionHint(getRootInfo()); }
        constexpr StringViewType allExtensions() const noexcept { return allExtensionsHint(getRootInfo()); }
        constexpr StringViewType stem() const noexcept { return stemHint(getRootInfo()); }
        constexpr StringViewType stemBeforeAll() const noexcept { return stemBeforeAllHint(getRootInfo()); }

        // If no parent path returns rootPath
        constexpr StringViewType parentPathHint(const RootInfo& rootInfo) const noexcept { return detail::parentPathOf(view(), rootInfo, WinSeparator{}); }
        // returns the name of the last component, which may or may not be a directory or a file, if the path is an explicit directory returns an empty string
        constexpr StringViewType nameHint(const RootInfo& rootInfo) const noexcept { return detail::nameOf(view(), rootInfo, WinSeparator{}); }
        constexpr StringViewType extensionHint(const RootInfo& rootInfo) const noexcept { return detail::extensionOf(nameHint(rootInfo)); }
        constexpr StringViewType allExtensionsHint(const RootInfo& rootInfo) const noexcept { return detail::allExtensionsOf(nameHint(rootInfo)); }
        constexpr StringViewType stemHint(const RootInfo& rootInfo) const noexcept { return detail::stemOf(nameHint(rootInfo)); }
        constexpr StringViewType stemBeforeAllHint(const RootInfo& rootInfo) const noexcept { return detail::stemBeforeAllOf(nameHint(rootInfo)); }

        constexpr bool hasRootName() const noexcept { return getRootInfo().nameLen != 0; }
        constexpr bool hasRootDirectory() const noexcept { return getRootInfo().dirLen != 0; }
        constexpr bool hasRootPath() const noexcept { const RootInfo i = getRootInfo(); return i.nameLen != 0 || i.dirLen != 0; }
        constexpr bool hasRelativePath() const noexcept { return !relativePath().empty(); }
        constexpr bool hasParentPath() const noexcept { return !parentPath().empty(); }
        constexpr bool hasName() const noexcept { return !name().empty(); }
        constexpr bool hasStem() const noexcept { return !stem().empty(); }
        constexpr bool hasExtension() const noexcept { return !extension().empty(); }

        // Component wise (we cannot just compare text because C:\foo\bar would "start with" C:\foo\b), root names are
        // compared exactly. Repeated and trailing separators are ignored.
        constexpr bool startsWith(PathViewBase other) const noexcept {
            return detail::startsWithPath(view(), getRootInfo(), other.view(), other.getRootInfo(), WinSeparator{});
        }
        constexpr bool endsWith(PathViewBase other) const noexcept {
            return detail::endsWithPath(view(), getRootInfo(), other.view(), other.getRootInfo(), WinSeparator{});
        }

        // Changes all '/' separators to '\'
        constexpr SizeType toNative(xtd::containers::Span<wchar_t> dst) const noexcept {
            const Type t = getType();
            XTD_DEBUG_VERIFY(t == Type::Absolute || t == Type::Relative || t == Type::UNC, "Windows specific verbatim paths are not convertible to a native format because they are interpreted literally");
            return detail::translateSeparators(view(), dst, WinSeparator{}, L'\\');
        }

        // Changes all '\' separators to '/'
        constexpr SizeType toGeneric(xtd::containers::Span<wchar_t> dst) const noexcept {
            const Type t = getType();
            XTD_DEBUG_VERIFY(t == Type::Absolute || t == Type::Relative || t == Type::UNC, "Windows specific verbatim paths are not convertible to a generic format");
            return detail::translateSeparators(view(), dst, WinSeparator{}, L'/');
        }

        // Normalizes the path: strips all ./ and ../ if possible, collapses multiple separators like /// into one
        // and changes separators to platform native. A trailing separator (or a trailing "." / ".." component,
        // which also denotes a directory) is preserved as a single trailing separator.
        // Worst case growth is 1 char: "." -> ".\" and ".." -> "..\" (everything else shrinks or stays equal)
        // If the path was not empty and directory traversal made it empty, the path is normalized to ".\"
        // If the path was empty the normalized path is also empty
        // Verbatim, device and NT paths are interpreted literally, so they are copied as they are.
        // The destination must have at least size() + 1 capacity
        // Returns written bytes
        constexpr SizeType normalize(xtd::containers::Span<wchar_t> dst) const noexcept {
            if(empty()) return 0;
            XTD_DEBUG_VERIFY(dst.size() >= size() + 1, "Destination must have at least size() + 1 elements");
            const Type t = getType();
            if(t != Type::Absolute && t != Type::Relative && t != Type::UNC) return detail::copyView(view(), dst, 0);

            const RootInfo info = getRootInfo();
            // Root: name (drive / UNC server+share) and the root separator, with native separators
            const StringViewType rootName = rootNameHint(info);
            const StringViewType rootDir = rootDirectoryHint(info);
            size_t out = 0;
            // Normalize UNC name
            for(;out < rootName.size(); ++ out) dst[out] = isWinSeparator(rootName[out]) ? L'\\' : rootName[out];
            if(!rootDir.empty()) dst[out++] = L'\\';

            // ".." can't climb above a root directory
            out = detail::normalizeComponents(relativePathHint(info), dst, out, info.dirLen != 0, L'\\', WinSeparator{});
            if(out == 0) { // nothing was written: the path had no root and everything collapsed
                dst[0] = L'.'; dst[1] = L'\\';
                return 2;
            }
            return out;
        }

        // Replaces the extension if it exits, if it doesn't appends an extension instead
        constexpr SizeType replaceExtension(xtd::containers::Span<wchar_t> dst, StringViewType replacement) const noexcept {
            return detail::replaceExtensionOf(view(), getRootInfo(), replacement, dst, WinSeparator{});
        }
        constexpr SizeType replaceAllExtensions(xtd::containers::Span<wchar_t> dst, StringViewType replacement) const noexcept {
            return detail::replaceAllExtensionsOf(view(), getRootInfo(), replacement, dst, WinSeparator{});
        }
        constexpr SizeType removeExtension(xtd::containers::Span<wchar_t> dst) const noexcept {
            return detail::removeExtensionOf(view(), getRootInfo(), dst, WinSeparator{});
        }
        constexpr SizeType removeAllExtensions(xtd::containers::Span<wchar_t> dst) const noexcept {
            return detail::removeAllExtensionsOf(view(), getRootInfo(), dst, WinSeparator{});
        }

        // pops an object, returns new size
        constexpr SizeType popBack(xtd::containers::Span<wchar_t> dst) const noexcept {
            return detail::popBackOf(view(), getRootInfo(), dst, WinSeparator{});
        }

        // pushes an object, returns new size, this a lexicographic append
        constexpr SizeType pushBack(xtd::containers::Span<wchar_t> dst, StringViewType object) const noexcept {
            return detail::pushBackOf(view(), getRootInfo(), object, dst, WinSeparator{}, L'\\');
        }

        constexpr SizeType replaceObject(xtd::containers::Span<wchar_t> dst, StringViewType replacement) const noexcept {
            return detail::replaceNameOf(view(), getRootInfo(), replacement, dst, WinSeparator{});
        }

    private:
        // Checks if the path starts with "C:"
        constexpr bool startsWithDiskName() const noexcept {
            const wchar_t c = (*this)[0];
            return ((c >= L'A' && c <= L'Z') || (c >= L'a' && c <= L'z')) && (*this)[1] == L':';
        }

        // The three special prefixes: question-mark, NT and device namespace
        constexpr bool hasSpecialPrefix(Type& out) const noexcept {
            if(size() < 4) return false;
            if(detail::startsWithLiteral(view(), L"\\\\?\\")) { out = Type::Verbatim; return true; }  // Win32 API prefix
            if(detail::startsWithLiteral(view(), L"\\??\\")) { out = Type::NT; return true; }         // Extended-Length Path Prefix
            if(detail::startsWithLiteral(view(), L"\\\\.\\")) { out = Type::DeviceNS; return true; }  // Win32 Device Namespace
            return false;
        }

        // Length of the "//server/share" part, 0 if the path is not a UNC path. //server and //server/ are not valid UNC paths.
        // UNC path is at least 5 chars, 3 separators and two dir names which are at least one char each
        constexpr uint32_t uncRootNameLength() const noexcept {
            uint32_t i = 2;
            while(i < size() && !isWinSeparator((*this)[i])) ++i; // server
            if(i >= size()) return 0;
            ++i; // the separator between server and share
            const uint32_t shareStart = i;
            while(i < size() && !isWinSeparator((*this)[i])) ++i; // share
            return i == shareStart ? 0 : i; // either the name is the UNC or there is no name and the first two slashes are the root
        }

        constexpr Type getType() const noexcept {
            if(empty()) return Type::Relative;
            Type special = Type::Unknown;
            if(hasSpecialPrefix(special)) return special;
            if(size() >= 5 && isWinSeparator((*this)[0]) && isWinSeparator((*this)[1]) && !isWinSeparator((*this)[2]) && uncRootNameLength() != 0) return Type::UNC;
            if(size() > 2 && isWinSeparator((*this)[2]) && startsWithDiskName()) return Type::Absolute;
            return Type::Relative;
        }

        constexpr RootInfo getRootInfoImpl() const noexcept {
            if(empty()) return { 0, 0 };
            Type special = Type::Unknown;
            if(hasSpecialPrefix(special)) return { 3, 1 };
            uint32_t nameEnd = 0;
            if(size() >= 5 && isWinSeparator((*this)[0]) && isWinSeparator((*this)[1]) && !isWinSeparator((*this)[2])) nameEnd = uncRootNameLength();
            else if(size() >= 2 && startsWithDiskName()) nameEnd = 2;
            uint32_t i = nameEnd;
            for(;i < size() && isWinSeparator((*this)[i]); ++i); // Multiple separators collapse into the dir len
            return {nameEnd, i - nameEnd};
        }
    };

    // Joins `r` onto `l`, following the same semantics as std::filesystem::operator/ and pathlib:
    // `r` is interpreted *relative to* `l`, so if it is already anchored (has a root name, or a
    // root directory that selects a root), there is nothing left to resolve against `l` and the
    // result is `r` itself, like `cd /a; cd /c/d` ends up in /c/d and not /a/c/d. Dst must be at least l.size() + r.size() + 1
    //
    // Rules, checked in order:
    //   1. `r` has a root name and it differs from l   -> result is `r`
    //   2. `r` has a root directory                    -> keep l root name, replace everything after it
    //   3. `r` has the same root name, no root dir     -> append the part after the root name
    //   4. otherwise                                   -> append, inserting a separator if needed
    //
    // This is purely lexical: `l` is always treated as a directory, nothing checks whether its last
    // component is a file or whether anything exists. Use parentPath() to replace the last component instead.
    // Join never normalizes, "a" / ".." is "a\..".
    //
    // Why replace instead of concatenate (Go's filepath.Join style): it lets callers write join(base, userPath)
    // and get the right result for both "logs/app.log" and "/var/log/app.log", and it keeps join associative.
    // The downside is that an absolute right-hand side escapes `base`, so never use join alone to confine
    // untrusted input to a directory, validate the result (or normalize and check startsWith) afterwards.
    inline size_t join(xtd::containers::Span<wchar_t> dst, PathViewBase<PathFlavour::Windows> l, PathViewBase<PathFlavour::Windows> r) {
        return detail::joinInto(dst, l.view(), l.getRootInfo(), r.view(), r.getRootInfo(), WinSeparator{}, L'\\');
    }
}
