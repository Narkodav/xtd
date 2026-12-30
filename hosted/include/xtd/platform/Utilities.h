#pragma once
#include "xtd/StdHeaders.h"
#include "xtd/Macros.h"
#include "xtd/containers/Callback.h"
#include "xtd/platform/Macros.h"
#include "xtd/time/Duration.h"
#include "xtd/utility/Flag.h"
#include "xtd/containers/Pair.h"

namespace xtd::platform {
    enum class WaitResult  { Woken = 0, NotEqual, TimedOut, InvalidArgument, BadAddress, NoMemory, NotSupported, PermissionDenied, Unknown };

    XTD_API WaitResult waitOnAddress(std::atomic<uint32_t>& addr, uint32_t& expected, uint32_t& osError) noexcept;
    inline WaitResult waitOnAddress(std::atomic<uint32_t>& addr, uint32_t& expected) noexcept { 
        uint32_t osError; return waitOnAddress(addr, expected, osError); 
    }

#if defined(XTD_PLATFORM_WINDOWS)
    XTD_API WaitResult waitOnAddress(std::atomic<uint32_t>& addr, uint32_t& expected, xtd::time::MilliSecond<uint32_t> timeout, uint32_t& osError) noexcept;
    inline WaitResult waitOnAddress(std::atomic<uint32_t>& addr, uint32_t& expected, xtd::time::MilliSecond<uint32_t> timeout) noexcept { 
        uint32_t osError; return waitOnAddress(addr, expected, timeout, osError); 
    }
#elif defined(XTD_PLATFORM_LINUX)
    XTD_API WaitResult waitOnAddress(std::atomic<uint32_t>& addr, uint32_t& expected, xtd::time::NanoSecond<uint32_t> timeoutNS, xtd::time::Second<uint32_t> timeoutS, uint32_t& osError) noexcept;
    inline WaitResult waitOnAddress(std::atomic<uint32_t>& addr, uint32_t& expected, xtd::time::NanoSecond<uint64_t> timeout, uint32_t& osError) noexcept {
        uint64_t count = timeout.count();
        return waitOnAddress(addr, expected, xtd::time::NanoSecond<uint32_t>(count % 1'000'000'000), xtd::time::Second<uint32_t>(count / 1'000'000'000), osError);
    }
    inline WaitResult waitOnAddress(std::atomic<uint32_t>& addr, uint32_t& expected, xtd::time::NanoSecond<uint32_t> timeout) noexcept { 
        uint32_t osError; return waitOnAddress(addr, expected, timeout, osError); 
    }
    inline WaitResult waitOnAddress(std::atomic<uint32_t>& addr, uint32_t& expected, xtd::time::NanoSecond<uint32_t> timeoutNS, xtd::time::Second<uint32_t> timeoutS) noexcept { 
        uint32_t osError; return waitOnAddress(addr, expected, timeoutNS, timeoutS, osError); 
    }

#elif defined(XTD_PLATFORM_MACOS)
    XTD_API WaitResult waitOnAddress(std::atomic<uint32_t>& addr, uint32_t& expected, xtd::time::MicroSecond<uint32_t> timeout, uint32_t& osError) noexcept;
    inline WaitResult waitOnAddress(std::atomic<uint32_t>& addr, uint32_t& expected, xtd::time::MicroSecond<uint32_t> timeout) noexcept { 
        uint32_t osError; return waitOnAddress(addr, expected, timeout, osError); 
    }
#endif

    enum class WakeResult  { Ok = 0, InvalidArgument, BadAddress, NoMemory, NotSupported, Unknown };

    XTD_API WakeResult wakeByAddressSingle(std::atomic<uint32_t>& addr, uint32_t& osError) noexcept;
    XTD_API WakeResult wakeByAddressAll(std::atomic<uint32_t>& addr, uint32_t& osError) noexcept;

    inline WakeResult wakeByAddressSingle(std::atomic<uint32_t>& addr) noexcept { uint32_t osError; return wakeByAddressSingle(addr, osError); }
    inline WakeResult wakeByAddressAll(std::atomic<uint32_t>& addr) noexcept { uint32_t osError; return wakeByAddressAll(addr, osError); }

#if defined(XTD_PLATFORM_WINDOWS)
    using HandleType = void*;
#else
    using HandleType = int;
#endif

    enum class WriteResult {
        Ok = 0,
        InvalidHandle,      // Handle/fd closed, invalid, or not open for writing
        InvalidArgument,    // Bad buffer pointer, bad size/alignment, bad parameter
        WouldBlock,         // Non-blocking handle can't accept data right now; retry later
        BrokenPipe,         // Reader side of pipe/socket is gone
        ConnectionReset,    // Peer reset/aborted the connection
        NoSpace,            // Device full
        QuotaExceeded,      // User/disk quota exhausted
        FileTooLarge,       // File size limit hit (filesystem max or RLIMIT_FSIZE)
        PermissionDenied,   // Not allowed (sealed/immutable file, missing access rights)
        ReadOnly,           // Media or filesystem is read-only / write-protected
        Locked,             // Byte range locked by another handle
        IoError,            // Low-level I/O error, hardware/media/filesystem fault
        DeviceGone,         // Device removed, disconnected, or not ready
        NetworkError,       // Network down/unreachable/timeout (sockets, SMB, NFS)
        OutOfResources,     // Out of memory, buffers, quota, or too many pending requests
        Cancelled,          // Operation cancelled
        Unsupported,        // Handle/device doesn't support writing
        Unknown             // Anything else: inspect osError
    };

    enum class ReadResult {
        Ok = 0,
        InvalidHandle,      // Handle/fd closed, invalid, or not open for reading
        InvalidArgument,    // Bad buffer pointer, bad size/alignment, bad parameter
        WouldBlock,         // Non-blocking handle has no data right now; retry later
        EndOfStream,        // No more data will arrive (EOF, or peer closed pipe/socket)
        ConnectionReset,    // Peer reset/aborted the connection
        PermissionDenied,   // Not allowed (missing access rights, security policy)
        IsDirectory,        // Handle refers to a directory
        Locked,             // Byte range locked by another handle
        IoError,            // Low-level I/O error, hardware/media/filesystem fault
        DeviceGone,         // Device removed, disconnected, or not ready
        NetworkError,       // Network down/unreachable/timeout (sockets, SMB, NFS)
        OutOfResources,     // Out of memory, buffers, quota, or too many pending requests
        Cancelled,          // Operation cancelled
        Unsupported,        // Handle/device doesn't support reading
        Unknown             // Anything else: inspect osError
    };

    XTD_API WriteResult write(HandleType handle, const void* buf, size_t count, size_t& writtenBytes, uint32_t& osError) noexcept;
    XTD_API ReadResult read(HandleType handle, void* buf, size_t count, size_t& readBytes, uint32_t& osError) noexcept;

    inline WriteResult write(HandleType handle, const void* buf, size_t count, size_t& writtenBytes) noexcept { 
        uint32_t osError; return write(handle, buf, count, writtenBytes, osError); 
    }
    inline ReadResult read(HandleType handle, void* buf, size_t count, size_t& readBytes) noexcept { 
        uint32_t osError; return read(handle, buf, count, readBytes, osError); 
    }

    // Read and write at an offset in a seekable object
    // The global position of the handle is left at offset on windows and not affected on posix
    XTD_API WriteResult writeAt(HandleType handle, uint64_t offset, const void* buf, size_t count, size_t& writtenBytes, uint32_t& osError) noexcept;
    XTD_API ReadResult readAt(HandleType handle, uint64_t offset, void* buf, size_t count, size_t& readBytes, uint32_t& osError) noexcept;

    inline WriteResult writeAt(HandleType handle, uint64_t offset, const void* buf, size_t count, size_t& writtenBytes) noexcept { 
        uint32_t osError; return writeAt(handle, offset, buf, count, writtenBytes, osError); 
    }
    inline ReadResult readAt(HandleType handle, uint64_t offset, void* buf, size_t count, size_t& readBytes) noexcept { 
        uint32_t osError; return readAt(handle, offset, buf, count, readBytes, osError); 
    }

    XTD_API HandleType getInputHandle() noexcept;
    XTD_API HandleType getOutputHandle() noexcept;
    XTD_API HandleType getErrorHandle() noexcept;
    XTD_API HandleType getInvalidHandle() noexcept;

    enum class OpenHandleResult {
        Ok = 0,
        FileNotFound,
        PathNotFound, // Parent directory doesnt exist
        AccessDenied,
        SharingViolation,
        FileExists,
        InvalidFlags, // Non os API error, invalid combination of flags, possibly because using truncating mode with read only flags
        Unknown
    };

    enum class OpenHandleBits : uint64_t {
        Read = 1,
        Write = 2,
        ReadWrite = Read | Write
    };

    // Windows disposition toggle makes expressing invalid flag combinations impossible
    enum class OpenHandleMode {
        OpenExisting,      // fail if missing
        OpenOrCreate,      // open, or create if missing
        CreateNew,         // create, fail if it exists
        CreateOrTruncate,  // create, or truncate if it exists
        TruncateExisting,  // truncate, fail if missing
    };
}

namespace xtd::utility {
    template<>
    struct FlagRegistry<xtd::platform::OpenHandleBits> {};
}

namespace xtd::platform {

    using OpenHandleFlags = xtd::utility::Flags<OpenHandleBits>;

#if defined(XTD_PLATFORM_WINDOWS)
    using NativeCharType = wchar_t;
#else
    using NativeCharType = char;
#endif
    // Windows filenames are double word (2 byte) code points, that may or may not be valid UTF16
    // Reasoning about filename validity is passed to a higher level parser
    XTD_API OpenHandleResult openHandle(HandleType& dst, OpenHandleFlags flags, OpenHandleMode mode, const NativeCharType* name, uint32_t& osError) noexcept;

    inline OpenHandleResult openHandle(HandleType& dst, OpenHandleFlags flags, OpenHandleMode mode, const NativeCharType* name) noexcept { 
        uint32_t osError; return openHandle(dst, flags, mode, name, osError); 
    }

    enum class CloseHandleResult {
        Ok,
        InvalidHandle,
        NoSpace,       // deferred write failed: disk full or quota exceeded
        IoError,       // deferred write failed: I/O error
        Unknown,
    };

    XTD_API CloseHandleResult closeHandle(HandleType handle, uint32_t& osError) noexcept;
    inline CloseHandleResult closeHandle(HandleType handle) noexcept { 
        uint32_t osError; return closeHandle(handle, osError); 
    }

    enum class SetHandlePointerResult {
        Ok,
        InvalidHandle,
        InvalidArgument, // invalid mode argument
        Overflow,        // integer overflow, position cannot hold the resulting offset
        NotFile,         // Handle is to a pipe, socket or fifo object
        Unknown
    };

    enum class SetHandlePointerMode : uint64_t {
        Offset,     // Sets the position to current position plus specified value
        Begin,      // Sets the position to start of file plus specified value
        End,        // Sets the position to end of file plus specified value
    };

    XTD_API SetHandlePointerResult setHandlePointer(HandleType handle, SetHandlePointerMode mode, int64_t offset, uint64_t& position, uint32_t& osError) noexcept;
    inline SetHandlePointerResult setHandlePointer(HandleType handle, SetHandlePointerMode mode, int64_t offset, uint64_t& position) noexcept { 
        uint32_t osError; return setHandlePointer(handle, mode, offset, position, osError); 
    }

    enum class HandleSizeResult {
        Ok,
        InvalidHandle,
        InvalidArgument,
        AccessDenied,
        FileNotFound,
        Overflow,
        Unknown,
    };

    XTD_API HandleSizeResult handleSize(HandleType handle, size_t& size, uint32_t& osError) noexcept;
    inline HandleSizeResult handleSize(HandleType handle, size_t& size) noexcept { 
        uint32_t osError; return handleSize(handle, size, osError); 
    }

    // Filesystem manipulation
    enum class DeleteFileResult {
        Ok,
        FileNotFound,
        AccessDenied,
        Busy,
        IoError,
        IsDirectory,
        Unknown
    };

    XTD_API DeleteFileResult deleteFile(const NativeCharType* name, uint32_t& osError) noexcept;
    inline DeleteFileResult deleteFile(const NativeCharType* name) noexcept { uint32_t osError; return deleteFile(name, osError); }

    enum class GetPathInfoResult {
        Ok,
        FileNotFound,
        AccessDenied,
        InvalidName,
        InvalidArgument,
        Unknown
    };

    enum class PathType {
        File,
        Directory,
        Symlink,      // POSIX symlink, Windows symlink, WSL symlink
        BlockDevice,  // POSIX; WSL on Windows
        CharDevice,   // POSIX; WSL on Windows
        Fifo,         // POSIX; WSL on Windows
        Socket,       // POSIX; AF_UNIX on Windows
        Junction,     // Windows only
        AppExecLink,  // Windows only (WindowsApps execution aliases)
        Other
    };

    struct PathInfo {
        PathType type;
        uint64_t size;
        xtd::time::NanoSecond<> lastAccessTime;
        xtd::time::NanoSecond<> lastWriteTime;
    };

    XTD_API GetPathInfoResult getPathInfo(const NativeCharType* name, PathInfo& info, uint32_t& osError) noexcept;
    inline GetPathInfoResult getPathInfo(const NativeCharType* name, PathInfo& info) noexcept { uint32_t osError; return getPathInfo(name, info, osError); }

    enum class RenamePathResult {
        Ok,
        FileNotFound,
        AccessDenied,
        InvalidName,
        InvalidArgument,
        Unknown
    };
    
    XTD_API RenamePathResult renamePath(const NativeCharType* name, const NativeCharType* newName, uint32_t& osError) noexcept;
    inline RenamePathResult renamePath(const NativeCharType* name, const NativeCharType* newName) noexcept { uint32_t osError; return renamePath(name, newName, osError); }

    enum class CreateDirectoryResult {
        Ok,
        PathNotFound,
        AlreadyExists,
        AccessDenied,
        InvalidName,
        NameTooLong,
        Unknown
    };
    
    XTD_API CreateDirectoryResult createDirectory(const NativeCharType* name, uint32_t& osError) noexcept;
    inline CreateDirectoryResult createDirectory(const NativeCharType* name) noexcept { uint32_t osError; return createDirectory(name, osError); }

    enum class RemoveDirectoryResult {
        Ok,
        PathNotFound,
        AccessDenied,
        InvalidName,
        Unknown
    };
    
    XTD_API RemoveDirectoryResult removeDirectory(const NativeCharType* name, uint32_t& osError) noexcept;
    inline RemoveDirectoryResult removeDirectory(const NativeCharType* name) noexcept { uint32_t osError; return removeDirectory(name, osError); }

#ifdef XTD_PLATFORM_WINDOWS
    // struct that holds platform specific data, generally assumed to be opaque
    struct DirectoryIterator {
        void* hFind = nullptr;
        alignas(4) std::byte findDataW[592]; // Storage space for WIN32_FIND_DATAW, the size and alignment is the same for x86 and x64
    };
#else
    struct DirectoryIterator {
        void* dir = nullptr;
        int fd;
        const void* current;
    };
#endif

    inline DirectoryIterator directoryEndIterator() { 
#ifdef XTD_PLATFORM_WINDOWS
    return {nullptr, {} };
#else
    return {nullptr, 0, nullptr };
#endif
    }
    inline bool directoryIteratorIsEnd(const DirectoryIterator& it) {
#ifdef XTD_PLATFORM_WINDOWS
    return it.hFind == nullptr;
#else
    return it.dir == nullptr;
#endif
    }

    enum class OpenDirectoryIteratorResult {
        Ok,
        PathNotFound,
        AccessDenied,
        InvalidName,
        EndOfDirectory,
        PathTooLong,
        Unknown,
    };

    // The directory name must end with \* on windows, if result is anything but Ok the handle is invalid and the caller doesn't need to close it
    XTD_API OpenDirectoryIteratorResult openDirectoryIterator(const NativeCharType* name, DirectoryIterator& it, uint32_t& osError) noexcept;
    inline OpenDirectoryIteratorResult openDirectoryIterator(const NativeCharType* name, DirectoryIterator& it) noexcept {
        uint32_t osError; return openDirectoryIterator(name, it, osError);
    }

    enum class CloseDirectoryIteratorResult {
        Ok,
        InvalidArgument,
        Unknown
    };
    XTD_API CloseDirectoryIteratorResult closeDirectoryIterator(DirectoryIterator& it, uint32_t& osError) noexcept;
    inline CloseDirectoryIteratorResult closeDirectoryIterator(DirectoryIterator& it) noexcept {
        uint32_t osError; return closeDirectoryIterator(it, osError);
    }

    enum class IterateDirectoryResult {
        Ok,
        EndOfDirectory,
        Unknown
    };

    struct DirectoryEntryInfo {
        PathType type;
        uint64_t size;
        xtd::time::NanoSecond<> lastAccessTime;
        xtd::time::NanoSecond<> lastWriteTime;
    };

    // Advances the current directory iterator and calls a callback, a callback is necessary because its the only way to pass the name without heap allocation
    XTD_API IterateDirectoryResult iterateDirectory(DirectoryIterator& it, uint32_t& osError) noexcept;
    inline IterateDirectoryResult iterateDirectory(DirectoryIterator& it) noexcept {
        uint32_t osError; return iterateDirectory(it, osError);
    }

    // Free on both platforms, UB if called on an end directory
    XTD_API const NativeCharType* iteratorEntryName(const DirectoryIterator& it) noexcept;

    enum class IteratorEntryInfoResult {
        Ok,
        FileNotFound,
        AccessDenied,
        InvalidName,
        InvalidArgument,
        Unknown
    };
    // Free on windows, one syscall on posix
    XTD_API IteratorEntryInfoResult iteratorEntryInfo(const DirectoryIterator& it, DirectoryEntryInfo& info, uint32_t& osError) noexcept;
    inline IteratorEntryInfoResult iteratorEntryInfo(const DirectoryIterator& it, DirectoryEntryInfo& info) noexcept {
        uint32_t osError; return iteratorEntryInfo(it, info, osError);
    }
#ifdef XTD_PLATFORM_WINDOWS
    constexpr inline NativeCharType getNativeDirSeparator() noexcept { return NativeCharType('\\'); }
    constexpr inline NativeCharType getOtherDirSeparator() noexcept { return NativeCharType('/'); }
#else
    constexpr inline NativeCharType getNativeDirSeparator() noexcept { return NativeCharType('/'); }
    constexpr inline NativeCharType getOtherDirSeparator() noexcept { return NativeCharType('\\'); }
#endif
}