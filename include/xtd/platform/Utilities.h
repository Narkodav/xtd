#pragma once
#include "xtd/Macros.h"
#include "xtd/platform/Macros.h"

#include <atomic>

#include "xtd/time/Duration.h"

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
    inline WaitResult waitOnAddress(std::atomic<uint32_t>& addr, uint32_t& expected, xtd::time::NanoSecond<uint64_t> timeout, uint32_t& osError) noexcept {
        auto count = timeout.count();
        waitOnAddress(addr, expected, count % 1'000'000'000, count / 1'000'000'000);
    }
    XTD_API WaitResult waitOnAddress(std::atomic<uint32_t>& addr, uint32_t& expected, xtd::time::NanoSecond<uint32_t> timeoutNS, xtd::time::Second<uint32_t> timeoutS, uint32_t& osError) noexcept;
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

#ifdef XTD_PLATFORM_WINDOWS
    XTD_API HandleType getInputHandle() noexcept;
    XTD_API HandleType getOutputHandle() noexcept;
    XTD_API HandleType getErrorHandle() noexcept;
#else
    XTD_API HandleType getInputHandle() noexcept;
    XTD_API HandleType getOutputHandle() noexcept;
    XTD_API HandleType getErrorHandle() noexcept;
#endif
}