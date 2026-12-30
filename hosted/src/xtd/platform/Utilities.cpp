#include "xtd/platform/Utilities.h"

static_assert(sizeof(std::atomic<uint32_t>) == sizeof(uint32_t));
static_assert(std::atomic<uint32_t>::is_always_lock_free);

#if defined(XTD_PLATFORM_WINDOWS)
    #include <winsock2.h>
    #include <windows.h>
    #include <fileapi.h>
    #include <synchapi.h>
    #include <minwinbase.h>
    #include <winnt.h>

#elif defined(XTD_PLATFORM_LINUX)
    #include <linux/futex.h>
    #include <sys/syscall.h>
    #include <sys/stat.h>
    #include <unistd.h>
    #include <cerrno>
    #include <fcntl.h>
    #include <dirent.h>
#elif defined(XTD_PLATFORM_MACOS)
    #include <unistd.h>
    #include <cerrno>
    #include <fcntl.h>
    #include <sys/stat.h>
    #include <dirent.h>
    // Private, undocumented — no public header declares these pre-14.4.
    // This is the actual mechanism libc++'s std::atomic::wait uses on macOS
    // (see llvm-project libcxx/src/atomic.cpp), and what Rust's std used
    // before switching to the public os_sync_wait_on_address (macOS 14.4+).
    // Might implement os_sync_wait_on_address version in the future
    extern "C" {
        int __ulock_wait(uint32_t operation, void* addr, uint64_t value, uint32_t timeout_us); // 0 == infinite
        int __ulock_wake(uint32_t operation, void* addr, uint64_t wake_value);
    }
    #define XTD_UL_COMPARE_AND_WAIT 1
    #define XTD_ULF_WAKE_ALL        0x00000100
    #define XTD_ULF_NO_ERRNO        0x01000000
#endif

namespace xtd::platform {
    // osError values either contain OS specific error code if result != 0, otherwise the contents are undefined

    // Sleeps while *addr == expected, exactly like WaitOnAddress's contract.
    // Only 32-bit words supported here — same restriction the futex syscall
    // itself imposes (FUTEX_WAIT is a 32-bit-value op); WaitOnAddress and
    // os_sync_wait_on_address support other widths, but 32-bit covers every
    // mutex/lock-word use case and keeps the three backends symmetric.
    // expected is a reference to match WaitOnAddress
    [[nodiscard]] WaitResult waitOnAddress(std::atomic<uint32_t>& addr, uint32_t& expected, [[maybe_unused]] uint32_t& osError) noexcept {
#if defined(XTD_PLATFORM_WINDOWS)
        // WaitOnAddress takes CompareAddress by pointer, not by value — it does
        // a byte-wise compare of *Address vs *CompareAddress under an internal
        // lock, atomically w.r.t. concurrent WakeByAddress* calls.

        // Error check here is unnecessary because addr is guaranteed to be 32 bit
        // if (::WaitOnAddress(&addr, &expected, sizeof(expected), INFINITE)) return WaitResult::Woken;
        // DWORD err = ::GetLastError();
        // if(err == ERROR_INVALID_PARAMETER) return WaitResult::InvalidArgument;

        // So just execute as is
        ::WaitOnAddress(&addr, &expected, sizeof(expected), INFINITE);
        return WaitResult::Woken;

#elif defined(XTD_PLATFORM_LINUX)
        // _PRIVATE variants skip the kernel's cross-process futex bookkeeping
        // (no hashing into the global futex table by vma/inode) since this
        // address is only ever waited on from within this process.
        long rc = ::syscall(SYS_futex, &addr, FUTEX_WAIT_PRIVATE, expected, nullptr, nullptr, 0);
        if (rc == 0) return WaitResult::Woken;
        osError = errno;
        switch (osError) {
            case EINTR:     return WaitResult::Woken;              // woken or spurious signal, caller retries
            case EAGAIN:    return WaitResult::NotEqual;           // value already changed
            case EINVAL:    return WaitResult::InvalidArgument;    // bad operation, flags, or address
            case EFAULT:    return WaitResult::BadAddress;         // address unreadable
            case EACCES:    return WaitResult::PermissionDenied;   // No read access
            case ENOSYS:    return WaitResult::NotSupported;       // operation unsupported
            default:        return WaitResult::Unknown;            // any other error
        }

#elif defined(XTD_PLATFORM_MACOS)
        int rc = __ulock_wait(XTD_UL_COMPARE_AND_WAIT | XTD_ULF_NO_ERRNO, &addr, static_cast<uint64_t>(expected), 0 /* infinite */);
        if (rc >= 0) return WaitResult::Woken;
        osError = -rc;
        switch (osError) {
            case EINTR:     return WaitResult::Woken;              // woken or spurious signal, caller retries
            case EINVAL:    return WaitResult::InvalidArgument;    // bad operation, flags, or address
            case EFAULT:    return WaitResult::BadAddress;         // address unreadable
            case ENOMEM:    return WaitResult::NoMemory;           // kernel couldn't allocate wait state
            case ENOTSUP:   return WaitResult::NotSupported;       // operation unsupported
            default:        return WaitResult::Unknown;            // any other error
        }
#endif
    }

#if defined(XTD_PLATFORM_WINDOWS)
    [[nodiscard]] WaitResult waitOnAddress(std::atomic<uint32_t>& addr, uint32_t& expected, xtd::time::MilliSecond<uint32_t> timeout, uint32_t& osError) noexcept {
        DWORD ms = timeout.count();
        if(ms > DWORD(MAXDWORD - 1)) ms = DWORD(MAXDWORD - 1);
        if (::WaitOnAddress(&addr, &expected, sizeof(expected), ms))
            return WaitResult::Woken; // note: also returns TRUE on spurious wake — same as futex
        // ERROR_INVALID_PARAMETER here is impossible since addr is guaranteed to be 32 bit, so it must be ERROR_TIMEOUT
        osError = ::GetLastError();
        return WaitResult::TimedOut;
    }
#elif defined(XTD_PLATFORM_LINUX)
    [[nodiscard]] WaitResult waitOnAddress(std::atomic<uint32_t>& addr, uint32_t& expected, 
            xtd::time::NanoSecond<uint32_t> timeoutNS, xtd::time::Second<uint32_t> timeoutS, uint32_t& osError) noexcept {
        struct timespec ts;
        ts.tv_sec  = static_cast<time_t>(timeoutS.count());
        ts.tv_nsec = static_cast<long>(timeoutNS.count());

        // FUTEX_WAIT_PRIVATE's timeout is RELATIVE (unlike FUTEX_WAIT_BITSET,
        // which takes an absolute CLOCK_MONOTONIC deadline) — matches
        // WaitOnAddress/ulock's relative-duration contract, so no conversion
        // headache between the three backends.
        long rc = ::syscall(SYS_futex, &addr, FUTEX_WAIT_PRIVATE, expected, &ts, nullptr, 0);
        if (rc == 0) return WaitResult::Woken;
        osError = errno;
        switch (osError) {
            case ETIMEDOUT: return WaitResult::TimedOut;
            case EINTR:     return WaitResult::Woken;              // woken or spurious signal, caller retries
            case EAGAIN:    return WaitResult::NotEqual;           // value already changed
            case EINVAL:    return WaitResult::InvalidArgument;    // bad operation, flags, or address
            case EFAULT:    return WaitResult::BadAddress;         // address unreadable
            case EACCES:    return WaitResult::PermissionDenied;   // No read access
            case ENOSYS:    return WaitResult::NotSupported;       // operation unsupported
            default:        return WaitResult::Unknown;            // any other error
        }
    }
#elif defined(XTD_PLATFORM_MACOS)
    [[nodiscard]] WaitResult waitOnAddress(std::atomic<uint32_t>& addr, uint32_t& expected, xtd::time::MicroSecond<uint32_t> timeout, uint32_t& osError) noexcept {
        const auto& us = timeout.count();
        // timeout_us is a 32-bit field — clamp rather than silently overflow/wrap
        // for very long durations (~71 minutes max in one call).
        uint32_t ulockUs = us == 0 ? 1 // 0 means "infinite" to ulock, so floor at 1us
                        : (us > 0xFFFFFFFFu) ? 0xFFFFFFFFu
                        : static_cast<uint32_t>(us);

        int rc = __ulock_wait(XTD_UL_COMPARE_AND_WAIT | XTD_ULF_NO_ERRNO, &addr,
                            static_cast<uint64_t>(expected), ulockUs);
        if (rc >= 0) return WaitResult::Woken;
        osError = -rc;
        switch (osError) {
            case ETIMEDOUT: return WaitResult::TimedOut;
            case EINTR:     return WaitResult::Woken;              // woken or spurious signal, caller retries
            case EINVAL:    return WaitResult::InvalidArgument;    // bad operation, flags, or address
            case EFAULT:    return WaitResult::BadAddress;         // address unreadable
            case ENOMEM:    return WaitResult::NoMemory;           // kernel couldn't allocate wait state
            case ENOTSUP:   return WaitResult::NotSupported;       // operation unsupported
            default:        return WaitResult::Unknown;            // any other error
        }
    }
#endif

    // Always returns OK on windows since::WakeByAddressSingle is void
    [[nodiscard]] WakeResult wakeByAddressSingle(std::atomic<uint32_t>& addr, [[maybe_unused]] uint32_t& osError) noexcept {
#if defined(XTD_PLATFORM_WINDOWS)
        ::WakeByAddressSingle(&addr);
        return WakeResult::Ok;

#elif defined(XTD_PLATFORM_LINUX)
        long rc = ::syscall(SYS_futex, &addr, FUTEX_WAKE_PRIVATE, 1, nullptr, nullptr, 0);
        if (rc >= 0) return WakeResult::Ok;
        osError = errno;
        switch (osError) {
            case EINVAL: return WakeResult::InvalidArgument;        // bad operation, flags, or address
            case EFAULT: return WakeResult::BadAddress;             // bad address
            case ENOSYS: return WakeResult::NotSupported;           // operation unsupported
            default:     return WakeResult::Unknown;                // any other error
        }

#elif defined(XTD_PLATFORM_MACOS)
        int rc = __ulock_wake(XTD_UL_COMPARE_AND_WAIT | XTD_ULF_NO_ERRNO, &addr, 0);
        if (rc >= 0) return WakeResult::Ok;
        osError = -rc;
        switch (osError) {
            case ENOENT:  return WakeResult::Ok;                // no waiters, not an error
            case EINVAL:  return WakeResult::InvalidArgument;   // bad operation, flags, or address
            case EFAULT:  return WakeResult::BadAddress;        // address unreadable
            case ENOMEM:  return WakeResult::NoMemory;          // kernel couldn't allocate wait state
            case ENOTSUP: return WakeResult::NotSupported;      // operation unsupported
            default:      return WakeResult::Unknown;           // any other error
        }
#endif
    }

    // Always returns OK on windows since::WakeByAddressAll is void
    [[nodiscard]] WakeResult wakeByAddressAll(std::atomic<uint32_t>& addr, [[maybe_unused]] uint32_t& osError) noexcept {
    #if defined(XTD_PLATFORM_WINDOWS)
        ::WakeByAddressAll(&addr);
        return WakeResult::Ok;

    #elif defined(XTD_PLATFORM_LINUX)
        long rc = ::syscall(SYS_futex, &addr, FUTEX_WAKE_PRIVATE, INT_MAX, nullptr, nullptr, 0);
        if (rc >= 0) return WakeResult::Ok;
        osError = errno;
        switch (osError) {
            case EINVAL: return WakeResult::InvalidArgument;        // bad operation, flags, or address
            case EFAULT: return WakeResult::BadAddress;             // bad address
            case ENOSYS: return WakeResult::NotSupported;           // operation unsupported
            default:     return WakeResult::Unknown;                // any other error
        }
    #elif defined(XTD_PLATFORM_MACOS)
        int rc = __ulock_wake(XTD_UL_COMPARE_AND_WAIT | XTD_ULF_WAKE_ALL | XTD_ULF_NO_ERRNO, &addr, 0);
        if (rc >= 0) return WakeResult::Ok;
        osError = -rc;
        switch (osError) {
            case ENOENT:  return WakeResult::Ok;                // no waiters, not an error
            case EINVAL:  return WakeResult::InvalidArgument;   // bad operation, flags, or address
            case EFAULT:  return WakeResult::BadAddress;        // address unreadable
            case ENOMEM:  return WakeResult::NoMemory;          // kernel couldn't allocate wait state
            case ENOTSUP: return WakeResult::NotSupported;      // operation unsupported
            default:      return WakeResult::Unknown;           // any other error
        }
    #endif
    }

    [[nodiscard]] WriteResult write(HandleType handle, const void* buf, size_t count, size_t& writtenBytes, uint32_t& osError) noexcept {
#if defined(XTD_PLATFORM_WINDOWS)
        DWORD n = 0;
        DWORD chunk = count > MAXDWORD ? MAXDWORD : static_cast<DWORD>(count);
        if (::WriteFile(handle, buf, chunk, &n, nullptr)) {
            writtenBytes = n;
            return WriteResult::Ok;
        }
        writtenBytes = 0;
        osError = ::GetLastError();
        switch (osError) {
            // ---- Handle / argument problems ----
            case ERROR_INVALID_HANDLE:          // Handle is closed or invalid
                return WriteResult::InvalidHandle;
            case ERROR_INVALID_PARAMETER:       // Bad args, e.g. missing OVERLAPPED on an overlapped handle,
                                                // or misaligned buffer/size with FILE_FLAG_NO_BUFFERING
            case ERROR_NOACCESS:                // Invalid buffer memory address
            case ERROR_ARITHMETIC_OVERFLOW:     // Offset + length overflowed
                return WriteResult::InvalidArgument;
            case ERROR_INVALID_FUNCTION:        // Device/handle doesn't support this operation
            case ERROR_NOT_SUPPORTED:           // Request not supported
                return WriteResult::Unsupported;

            // ---- Would block ----
            case ERROR_IO_PENDING:              // Overlapped op started but not complete (shouldn't happen
                                                // since we pass no OVERLAPPED)
                return WriteResult::WouldBlock;

            // ---- Pipes / connections ----
            case ERROR_BROKEN_PIPE:             // Other end of pipe closed
            case ERROR_NO_DATA:                 // Pipe is being closed
            case ERROR_PIPE_NOT_CONNECTED:      // No process on the other end of the pipe
            case ERROR_BAD_PIPE:                // Pipe state is invalid
                return WriteResult::BrokenPipe;
            case WSAECONNRESET:                 // Socket: connection reset by peer
            case WSAECONNABORTED:               // Socket: connection aborted locally
                return WriteResult::ConnectionReset;

            // ---- Permissions / protection ----
            case ERROR_ACCESS_DENIED:           // Handle wasn't opened with write access
            case ERROR_NETWORK_ACCESS_DENIED:   // Network access denied
            case ERROR_VIRUS_INFECTED:          // Antivirus blocked the operation
            case ERROR_VIRUS_DELETED:           // Antivirus removed the file
                return WriteResult::PermissionDenied;
            case ERROR_WRITE_PROTECT:           // Media is write-protected
                return WriteResult::ReadOnly;
            case ERROR_LOCK_VIOLATION:          // Byte range locked by another handle
            case ERROR_SHARING_VIOLATION:       // Sharing conflict
                return WriteResult::Locked;

            // ---- Space / limits ----
            case ERROR_DISK_FULL:               // No space left on disk
            case ERROR_HANDLE_DISK_FULL:        // No space left (handle-specific variant)
                return WriteResult::NoSpace;
            case ERROR_DISK_QUOTA_EXCEEDED:     // User quota exceeded
                return WriteResult::QuotaExceeded;
            case ERROR_FILE_TOO_LARGE:          // File exceeds size limit
                return WriteResult::FileTooLarge;

            // ---- Resources ----
            case ERROR_NOT_ENOUGH_MEMORY:       // Out of memory
            case ERROR_NOT_ENOUGH_QUOTA:        // Quota for pending async requests/locked pages exhausted
            case ERROR_NO_SYSTEM_RESOURCES:     // Insufficient system resources
            case ERROR_WORKING_SET_QUOTA:       // Working set quota hit
            case ERROR_NONPAGED_SYSTEM_RESOURCES: // Non-paged pool exhausted
            case ERROR_PAGED_SYSTEM_RESOURCES:  // Paged pool exhausted
            case ERROR_INVALID_USER_BUFFER:     // Too many outstanding async I/O requests
            case ERROR_BUSY:                    // Resource busy
                return WriteResult::OutOfResources;

            // ---- Cancellation ----
            case ERROR_OPERATION_ABORTED:       // CancelIo/CancelIoEx, or issuing thread exited
                return WriteResult::Cancelled;

            // ---- Hardware / media / filesystem ----
            case ERROR_CRC:                     // Data error (CRC)
            case ERROR_SEEK:                    // Disk can't locate the area
            case ERROR_SECTOR_NOT_FOUND:        // Sector not found
            case ERROR_WRITE_FAULT:             // Device failed the write
            case ERROR_GEN_FAILURE:             // Generic device failure
            case ERROR_IO_DEVICE:               // I/O device error
            case ERROR_DISK_OPERATION_FAILED:   // Disk operation failed
            case ERROR_DISK_CORRUPT:            // Disk structure corrupt
            case ERROR_FILE_CORRUPT:            // File corrupt
            case ERROR_FILE_INVALID:            // Volume externally altered; handle no longer valid
            case ERROR_UNRECOGNIZED_VOLUME:     // Volume not recognized
            case ERROR_ENCRYPTION_FAILED:       // EFS encryption failure
            case ERROR_DECRYPTION_FAILED:       // EFS decryption failure
                return WriteResult::IoError;
            case ERROR_NOT_READY:               // Device not ready (e.g. empty drive)
            case ERROR_DEV_NOT_EXIST:           // Device no longer exists
            case ERROR_DEVICE_NOT_CONNECTED:    // Device disconnected
            case ERROR_DEVICE_REMOVED:          // Device removed
            case ERROR_NO_MEDIA_IN_DRIVE:       // No media in drive
            case ERROR_MEDIA_CHANGED:           // Media changed
            case ERROR_BUS_RESET:               // Bus was reset
                return WriteResult::DeviceGone;

            // ---- Network (SMB / redirectors) ----
            case ERROR_NETNAME_DELETED:         // Network name no longer available (connection dropped)
            case ERROR_NETWORK_BUSY:            // Network busy
            case ERROR_UNEXP_NET_ERR:           // Unexpected network error
            case ERROR_SEM_TIMEOUT:             // Network/semaphore timeout
            case ERROR_VC_DISCONNECTED:         // Session disconnected
                return WriteResult::NetworkError;
            default:
                return WriteResult::Unknown;
        }
#else
        ssize_t result = ::write(handle, buf, count);
        do {
            result = ::write(handle, buf, count);
            if (result >= 0) {
                writtenBytes = static_cast<size_t>(result);
                return WriteResult::Ok;
            }
            osError = static_cast<uint32_t>(errno);
        } while (osError == EINTR);     // EINTR: signal arrived before any data was written; retry
        writtenBytes = 0;
        switch (errno) {
            // ---- Handle / argument problems ----
            case EBADF:                         // fd invalid or not open for writing
                return WriteResult::InvalidHandle;
            case EFAULT:                        // buf points outside accessible address space
            case EINVAL:                        // fd unsuitable for writing, bad count, or O_DIRECT misalignment
            case EMSGSIZE:                      // Message too large for the socket type
            case EDESTADDRREQ:                  // Datagram socket with no peer address set
            case EOVERFLOW:                     // Offset can't be represented
                return WriteResult::InvalidArgument;
            case EOPNOTSUPP:                    // Operation not supported on this fd/filesystem
                return WriteResult::Unsupported;

            // ---- Would block ----
            case EAGAIN:                        // Non-blocking fd, write would block
    #if EAGAIN != EWOULDBLOCK
            case EWOULDBLOCK:                   // Same meaning; separate value on some platforms
    #endif
                return WriteResult::WouldBlock;

            // ---- Pipes / connections ----
            case EPIPE:                         // Read end closed (also raises SIGPIPE unless ignored)
                return WriteResult::BrokenPipe;
            case ECONNRESET:                    // Connection reset by peer
                return WriteResult::ConnectionReset;

            // ---- Permissions / protection ----
            case EPERM:                         // Prohibited: write seal (F_SEAL_WRITE), immutable file, etc.
            case EACCES:                        // Socket write lacking privileges (rare)
                return WriteResult::PermissionDenied;
            case EROFS:                         // Filesystem is (or became) read-only
                return WriteResult::ReadOnly;

            // ---- Space / limits ----
            case ENOSPC:                        // No space left on device
                return WriteResult::NoSpace;
            case EDQUOT:                        // Disk quota exceeded
                return WriteResult::QuotaExceeded;
            case EFBIG:                         // Exceeds max file size or RLIMIT_FSIZE (also raises SIGXFSZ)
                return WriteResult::FileTooLarge;

            // ---- Resources ----
            case ENOMEM:                        // Out of memory
            case ENOBUFS:                       // Out of buffer space
                return WriteResult::OutOfResources;

            // ---- Cancellation ----
            case ECANCELED:                     // Operation cancelled (async/driver specific)
                return WriteResult::Cancelled;

            // ---- Hardware / media / filesystem ----
            case EIO:                           // Low-level I/O error; may be a deferred error from earlier
                                                // buffered writes (e.g. NFS) or a background-TTY write
                return WriteResult::IoError;
            case ENXIO:                         // Device doesn't exist or request is outside its capabilities
            case ESTALE:                        // Stale file handle (NFS)
                return WriteResult::DeviceGone;

            // ---- Network ----
            case ENETDOWN:                      // Network interface is down
            case ENETUNREACH:                   // No route to network
            case ETIMEDOUT:                     // Connection/operation timed out
            case ENOTCONN:                      // Socket is not connected
                return WriteResult::NetworkError;

            default:
                return WriteResult::Unknown;
        }
#endif
    }

    [[nodiscard]] ReadResult read(HandleType handle, void* buf, size_t count, size_t& readBytes, uint32_t& osError) noexcept {
#if defined(XTD_PLATFORM_WINDOWS)
        DWORD n = 0;
        DWORD chunk = count > MAXDWORD ? MAXDWORD : static_cast<DWORD>(count);
        if (::ReadFile(handle, buf, chunk, &n, nullptr)) {
            if (n == 0 && chunk > 0) {
                readBytes = 0;
                return ReadResult::EndOfStream;     // Sync read at EOF succeeds with 0 bytes
            }
            readBytes = n;
            return ReadResult::Ok;
        }
        readBytes = 0;
        osError = ::GetLastError();
        switch (osError) {
            // ---- Not really failures ----
            case ERROR_MORE_DATA:                   // Message-mode pipe: buffer smaller than message.
                                                    // Data WAS read (n bytes); more remains.
                readBytes = n;
                return ReadResult::Ok;
            case ERROR_IO_PENDING:                  // Overlapped op in progress (shouldn't happen without OVERLAPPED)
            case ERROR_IO_INCOMPLETE:               // Overlapped op not finished yet
            case ERROR_NO_DATA:                     // Non-blocking (PIPE_NOWAIT) pipe has no data
                return ReadResult::WouldBlock;

            // ---- End of stream ----
            case ERROR_HANDLE_EOF:                  // Read at/past EOF (mainly overlapped I/O)
            case ERROR_BROKEN_PIPE:                 // Other end of pipe closed (this is how pipe EOF appears)
            case ERROR_PIPE_NOT_CONNECTED:          // No process on the other end of the pipe
                return ReadResult::EndOfStream;

            // ---- Handle / argument problems ----
            case ERROR_INVALID_HANDLE:              // Handle is closed or invalid
                return ReadResult::InvalidHandle;
            case ERROR_INVALID_PARAMETER:           // Bad args, or misaligned buffer/size with FILE_FLAG_NO_BUFFERING
            case ERROR_NOACCESS:                    // Invalid buffer memory address
            case ERROR_ARITHMETIC_OVERFLOW:         // Offset + length overflowed
            case ERROR_BAD_PIPE:                    // Pipe state is invalid
            case ERROR_PIPE_LISTENING:              // Pipe server waiting for a client; nothing to read yet
            case ERROR_INSUFFICIENT_BUFFER:         // Buffer too small
                return ReadResult::InvalidArgument;
            case ERROR_INVALID_FUNCTION:            // Device/handle doesn't support reading (e.g. directory handle)
            case ERROR_NOT_SUPPORTED:               // Request not supported
                return ReadResult::Unsupported;

            // ---- Connections ----
            case WSAECONNRESET:                     // Socket: connection reset by peer
            case WSAECONNABORTED:                   // Socket: connection aborted locally
                return ReadResult::ConnectionReset;

            // ---- Permissions / protection ----
            case ERROR_ACCESS_DENIED:               // Handle wasn't opened with read access
            case ERROR_NETWORK_ACCESS_DENIED:       // Network access denied
            case ERROR_VIRUS_INFECTED:              // Antivirus blocked the operation
            case ERROR_VIRUS_DELETED:               // Antivirus removed the file
                return ReadResult::PermissionDenied;
            case ERROR_LOCK_VIOLATION:              // Byte range locked by another handle
            case ERROR_SHARING_VIOLATION:           // Sharing conflict
                return ReadResult::Locked;

            // ---- Resources ----
            case ERROR_NOT_ENOUGH_MEMORY:           // Out of memory
            case ERROR_NOT_ENOUGH_QUOTA:            // Quota for pending async requests/locked pages exhausted
            case ERROR_NO_SYSTEM_RESOURCES:         // Insufficient system resources
            case ERROR_WORKING_SET_QUOTA:           // Working set quota hit
            case ERROR_NONPAGED_SYSTEM_RESOURCES:   // Non-paged pool exhausted
            case ERROR_PAGED_SYSTEM_RESOURCES:      // Paged pool exhausted
            case ERROR_INVALID_USER_BUFFER:         // Too many outstanding async I/O requests
            case ERROR_BUSY:                        // Resource busy
                return ReadResult::OutOfResources;

            // ---- Cancellation ----
            case ERROR_OPERATION_ABORTED:           // CancelIo/CancelIoEx, or issuing thread exited
                return ReadResult::Cancelled;

            // ---- Hardware / media / filesystem ----
            case ERROR_CRC:                         // Data error (CRC)
            case ERROR_SEEK:                        // Disk can't locate the area
            case ERROR_SECTOR_NOT_FOUND:            // Sector not found
            case ERROR_READ_FAULT:                  // Device failed the read
            case ERROR_GEN_FAILURE:                 // Generic device failure
            case ERROR_IO_DEVICE:                   // I/O device error
            case ERROR_DISK_OPERATION_FAILED:       // Disk operation failed
            case ERROR_DISK_CORRUPT:                // Disk structure corrupt
            case ERROR_FILE_CORRUPT:                // File corrupt
            case ERROR_FILE_INVALID:                // Volume externally altered; handle no longer valid
            case ERROR_UNRECOGNIZED_VOLUME:         // Volume not recognized
            case ERROR_DECRYPTION_FAILED:           // EFS decryption failure
                return ReadResult::IoError;
            case ERROR_NOT_READY:                   // Device not ready (e.g. empty drive)
            case ERROR_DEV_NOT_EXIST:               // Device no longer exists
            case ERROR_DEVICE_NOT_CONNECTED:        // Device disconnected
            case ERROR_DEVICE_REMOVED:              // Device removed
            case ERROR_NO_MEDIA_IN_DRIVE:           // No media in drive
            case ERROR_MEDIA_CHANGED:               // Media changed
            case ERROR_BUS_RESET:                   // Bus was reset
                return ReadResult::DeviceGone;

            // ---- Network (SMB / redirectors) ----
            case ERROR_NETNAME_DELETED:             // Network name no longer available (connection dropped)
            case ERROR_NETWORK_BUSY:                // Network busy
            case ERROR_UNEXP_NET_ERR:               // Unexpected network error
            case ERROR_SEM_TIMEOUT:                 // Network/semaphore timeout
            case ERROR_VC_DISCONNECTED:             // Session disconnected
                return ReadResult::NetworkError;

            default:
                return ReadResult::Unknown;
        }
#else
        ssize_t result;
        do {
            result = ::read(handle, buf, count);
            if (result > 0 || (result == 0 && count == 0)) {
                readBytes = static_cast<size_t>(result);
                return ReadResult::Ok;
            }
            if (result == 0) {
                readBytes = 0;
                return ReadResult::EndOfStream; // 0 bytes with count > 0 means EOF / peer closed
            }
            osError = static_cast<uint32_t>(errno);
        } while (osError == EINTR);     // EINTR: signal arrived before any data was read; retry
        
        readBytes = 0;
        switch (errno) {
            // ---- Handle / argument problems ----
            case EBADF:                             // fd invalid or not open for reading
                return ReadResult::InvalidHandle;
            case EFAULT:                            // buf points outside accessible address space
            case EINVAL:                            // fd unsuitable for reading, bad count, or O_DIRECT misalignment
            case EOVERFLOW:                         // Offset can't be represented
                return ReadResult::InvalidArgument;
            case EISDIR:                            // fd refers to a directory
                return ReadResult::IsDirectory;
            case EOPNOTSUPP:                        // Operation not supported on this fd/filesystem
                return ReadResult::Unsupported;

            // ---- Would block ----
            case EAGAIN:                            // Non-blocking fd, no data available yet
    #if EAGAIN != EWOULDBLOCK
            case EWOULDBLOCK:                       // Same meaning; separate value on some platforms
    #endif
                return ReadResult::WouldBlock;

            // ---- Connections ----
            case ECONNRESET:                        // Connection reset by peer
                return ReadResult::ConnectionReset;

            // ---- Permissions / protection ----
            case EPERM:                             // Blocked by a security mechanism (e.g. fanotify permission events)
                return ReadResult::PermissionDenied;

            // ---- Resources ----
            case ENOMEM:                            // Out of memory
            case ENOBUFS:                           // Out of buffer space
                return ReadResult::OutOfResources;

            // ---- Cancellation ----
            case ECANCELED:                         // Operation cancelled (async/driver specific)
                return ReadResult::Cancelled;

            // ---- Hardware / media / filesystem ----
            case EIO:                               // Low-level I/O error; also a background process group
                                                    // reading its controlling terminal
                return ReadResult::IoError;
            case ENXIO:                             // Device doesn't exist or request is outside its capabilities
            case ESTALE:                            // Stale file handle (NFS)
                return ReadResult::DeviceGone;

            // ---- Network ----
            case ENOTCONN:                          // Socket is not connected
            case ETIMEDOUT:                         // Connection/operation timed out
                return ReadResult::NetworkError;

            default:
                return ReadResult::Unknown;
        }
#endif
    }

    WriteResult writeAt(HandleType handle, uint64_t offset, const void* buf, size_t count, size_t& writtenBytes, uint32_t& osError) noexcept {
#if defined(XTD_PLATFORM_WINDOWS)
        DWORD n = 0;
        DWORD chunk = count > MAXDWORD ? MAXDWORD : static_cast<DWORD>(count);
        OVERLAPPED ov{};
        ov.Offset     = static_cast<DWORD>(offset & 0xFFFFFFFF);
        ov.OffsetHigh = static_cast<DWORD>(offset >> (sizeof(DWORD) * CHAR_BIT));

        if (::WriteFile(handle, buf, chunk, &n, &ov)) {
            writtenBytes = n;
            return WriteResult::Ok;
        }
        writtenBytes = 0;
        osError = ::GetLastError();
        switch (osError) {
            // ---- Handle / argument problems ----
            case ERROR_INVALID_HANDLE:          // Handle is closed or invalid
                return WriteResult::InvalidHandle;
            case ERROR_INVALID_PARAMETER:       // Bad args, e.g. missing OVERLAPPED on an overlapped handle,
                                                // or misaligned buffer/size with FILE_FLAG_NO_BUFFERING
            case ERROR_NOACCESS:                // Invalid buffer memory address
            case ERROR_ARITHMETIC_OVERFLOW:     // Offset + length overflowed
                return WriteResult::InvalidArgument;
            case ERROR_INVALID_FUNCTION:        // Device/handle doesn't support this operation
            case ERROR_NOT_SUPPORTED:           // Request not supported
                return WriteResult::Unsupported;

            // ---- Would block ----
            case ERROR_IO_PENDING:              // Overlapped op started but not complete (shouldn't happen
                                                // since we pass no OVERLAPPED)
                return WriteResult::WouldBlock;

            // ---- Pipes / connections ----
            case ERROR_BROKEN_PIPE:             // Other end of pipe closed
            case ERROR_NO_DATA:                 // Pipe is being closed
            case ERROR_PIPE_NOT_CONNECTED:      // No process on the other end of the pipe
            case ERROR_BAD_PIPE:                // Pipe state is invalid
                return WriteResult::BrokenPipe;
            case WSAECONNRESET:                 // Socket: connection reset by peer
            case WSAECONNABORTED:               // Socket: connection aborted locally
                return WriteResult::ConnectionReset;

            // ---- Permissions / protection ----
            case ERROR_ACCESS_DENIED:           // Handle wasn't opened with write access
            case ERROR_NETWORK_ACCESS_DENIED:   // Network access denied
            case ERROR_VIRUS_INFECTED:          // Antivirus blocked the operation
            case ERROR_VIRUS_DELETED:           // Antivirus removed the file
                return WriteResult::PermissionDenied;
            case ERROR_WRITE_PROTECT:           // Media is write-protected
                return WriteResult::ReadOnly;
            case ERROR_LOCK_VIOLATION:          // Byte range locked by another handle
            case ERROR_SHARING_VIOLATION:       // Sharing conflict
                return WriteResult::Locked;

            // ---- Space / limits ----
            case ERROR_DISK_FULL:               // No space left on disk
            case ERROR_HANDLE_DISK_FULL:        // No space left (handle-specific variant)
                return WriteResult::NoSpace;
            case ERROR_DISK_QUOTA_EXCEEDED:     // User quota exceeded
                return WriteResult::QuotaExceeded;
            case ERROR_FILE_TOO_LARGE:          // File exceeds size limit
                return WriteResult::FileTooLarge;

            // ---- Resources ----
            case ERROR_NOT_ENOUGH_MEMORY:       // Out of memory
            case ERROR_NOT_ENOUGH_QUOTA:        // Quota for pending async requests/locked pages exhausted
            case ERROR_NO_SYSTEM_RESOURCES:     // Insufficient system resources
            case ERROR_WORKING_SET_QUOTA:       // Working set quota hit
            case ERROR_NONPAGED_SYSTEM_RESOURCES: // Non-paged pool exhausted
            case ERROR_PAGED_SYSTEM_RESOURCES:  // Paged pool exhausted
            case ERROR_INVALID_USER_BUFFER:     // Too many outstanding async I/O requests
            case ERROR_BUSY:                    // Resource busy
                return WriteResult::OutOfResources;

            // ---- Cancellation ----
            case ERROR_OPERATION_ABORTED:       // CancelIo/CancelIoEx, or issuing thread exited
                return WriteResult::Cancelled;

            // ---- Hardware / media / filesystem ----
            case ERROR_CRC:                     // Data error (CRC)
            case ERROR_SEEK:                    // Disk can't locate the area
            case ERROR_SECTOR_NOT_FOUND:        // Sector not found
            case ERROR_WRITE_FAULT:             // Device failed the write
            case ERROR_GEN_FAILURE:             // Generic device failure
            case ERROR_IO_DEVICE:               // I/O device error
            case ERROR_DISK_OPERATION_FAILED:   // Disk operation failed
            case ERROR_DISK_CORRUPT:            // Disk structure corrupt
            case ERROR_FILE_CORRUPT:            // File corrupt
            case ERROR_FILE_INVALID:            // Volume externally altered; handle no longer valid
            case ERROR_UNRECOGNIZED_VOLUME:     // Volume not recognized
            case ERROR_ENCRYPTION_FAILED:       // EFS encryption failure
            case ERROR_DECRYPTION_FAILED:       // EFS decryption failure
                return WriteResult::IoError;
            case ERROR_NOT_READY:               // Device not ready (e.g. empty drive)
            case ERROR_DEV_NOT_EXIST:           // Device no longer exists
            case ERROR_DEVICE_NOT_CONNECTED:    // Device disconnected
            case ERROR_DEVICE_REMOVED:          // Device removed
            case ERROR_NO_MEDIA_IN_DRIVE:       // No media in drive
            case ERROR_MEDIA_CHANGED:           // Media changed
            case ERROR_BUS_RESET:               // Bus was reset
                return WriteResult::DeviceGone;

            // ---- Network (SMB / redirectors) ----
            case ERROR_NETNAME_DELETED:         // Network name no longer available (connection dropped)
            case ERROR_NETWORK_BUSY:            // Network busy
            case ERROR_UNEXP_NET_ERR:           // Unexpected network error
            case ERROR_SEM_TIMEOUT:             // Network/semaphore timeout
            case ERROR_VC_DISCONNECTED:         // Session disconnected
                return WriteResult::NetworkError;
            default:
                return WriteResult::Unknown;
        }
#else
        ssize_t result = ::pwrite(handle, buf, count, offset);
        do {
            result = ::pwrite(handle, buf, count, offset);
            if (result >= 0) {
                writtenBytes = static_cast<size_t>(result);
                return WriteResult::Ok;
            }
            osError = static_cast<uint32_t>(errno);
        } while (osError == EINTR);     // EINTR: signal arrived before any data was written; retry
        writtenBytes = 0;
        switch (errno) {
            // ---- Handle / argument problems ----
            case EBADF:                         // fd invalid or not open for writing
                return WriteResult::InvalidHandle;
            case EFAULT:                        // buf points outside accessible address space
            case EINVAL:                        // fd unsuitable for writing, bad count, or O_DIRECT misalignment
            case EMSGSIZE:                      // Message too large for the socket type
            case EDESTADDRREQ:                  // Datagram socket with no peer address set
            case EOVERFLOW:                     // Offset can't be represented
                return WriteResult::InvalidArgument;
            case EOPNOTSUPP:                    // Operation not supported on this fd/filesystem
                return WriteResult::Unsupported;

            // ---- Would block ----
            case EAGAIN:                        // Non-blocking fd, write would block
    #if EAGAIN != EWOULDBLOCK
            case EWOULDBLOCK:                   // Same meaning; separate value on some platforms
    #endif
                return WriteResult::WouldBlock;

            // ---- Pipes / connections ----
            case EPIPE:                         // Read end closed (also raises SIGPIPE unless ignored)
                return WriteResult::BrokenPipe;
            case ECONNRESET:                    // Connection reset by peer
                return WriteResult::ConnectionReset;

            // ---- Permissions / protection ----
            case EPERM:                         // Prohibited: write seal (F_SEAL_WRITE), immutable file, etc.
            case EACCES:                        // Socket write lacking privileges (rare)
                return WriteResult::PermissionDenied;
            case EROFS:                         // Filesystem is (or became) read-only
                return WriteResult::ReadOnly;

            // ---- Space / limits ----
            case ENOSPC:                        // No space left on device
                return WriteResult::NoSpace;
            case EDQUOT:                        // Disk quota exceeded
                return WriteResult::QuotaExceeded;
            case EFBIG:                         // Exceeds max file size or RLIMIT_FSIZE (also raises SIGXFSZ)
                return WriteResult::FileTooLarge;

            // ---- Resources ----
            case ENOMEM:                        // Out of memory
            case ENOBUFS:                       // Out of buffer space
                return WriteResult::OutOfResources;

            // ---- Cancellation ----
            case ECANCELED:                     // Operation cancelled (async/driver specific)
                return WriteResult::Cancelled;

            // ---- Hardware / media / filesystem ----
            case EIO:                           // Low-level I/O error; may be a deferred error from earlier
                                                // buffered writes (e.g. NFS) or a background-TTY write
                return WriteResult::IoError;
            case ENXIO:                         // Device doesn't exist or request is outside its capabilities
            case ESTALE:                        // Stale file handle (NFS)
                return WriteResult::DeviceGone;

            // ---- Network ----
            case ENETDOWN:                      // Network interface is down
            case ENETUNREACH:                   // No route to network
            case ETIMEDOUT:                     // Connection/operation timed out
            case ENOTCONN:                      // Socket is not connected
                return WriteResult::NetworkError;

            default:
                return WriteResult::Unknown;
        }
#endif
    }

    ReadResult readAt(HandleType handle, uint64_t offset, void* buf, size_t count, size_t& readBytes, uint32_t& osError) noexcept {
#if defined(XTD_PLATFORM_WINDOWS)
        DWORD n = 0;
        DWORD chunk = count > MAXDWORD ? MAXDWORD : static_cast<DWORD>(count);
        OVERLAPPED ov{};
        ov.Offset     = static_cast<DWORD>(offset & 0xFFFFFFFF);
        ov.OffsetHigh = static_cast<DWORD>(offset >> (sizeof(DWORD) * CHAR_BIT));
        if (::ReadFile(handle, buf, chunk, &n, &ov)) {
            if (n == 0 && chunk > 0) {
                readBytes = 0;
                return ReadResult::EndOfStream;     // Sync read at EOF succeeds with 0 bytes
            }
            readBytes = n;
            return ReadResult::Ok;
        }
        readBytes = 0;
        osError = ::GetLastError();
        switch (osError) {
            // ---- Not really failures ----
            case ERROR_MORE_DATA:                   // Message-mode pipe: buffer smaller than message.
                                                    // Data WAS read (n bytes); more remains.
                readBytes = n;
                return ReadResult::Ok;
            case ERROR_IO_PENDING:                  // Overlapped op in progress (shouldn't happen without OVERLAPPED)
            case ERROR_IO_INCOMPLETE:               // Overlapped op not finished yet
            case ERROR_NO_DATA:                     // Non-blocking (PIPE_NOWAIT) pipe has no data
                return ReadResult::WouldBlock;

            // ---- End of stream ----
            case ERROR_HANDLE_EOF:                  // Read at/past EOF (mainly overlapped I/O)
            case ERROR_BROKEN_PIPE:                 // Other end of pipe closed (this is how pipe EOF appears)
            case ERROR_PIPE_NOT_CONNECTED:          // No process on the other end of the pipe
                return ReadResult::EndOfStream;

            // ---- Handle / argument problems ----
            case ERROR_INVALID_HANDLE:              // Handle is closed or invalid
                return ReadResult::InvalidHandle;
            case ERROR_INVALID_PARAMETER:           // Bad args, or misaligned buffer/size with FILE_FLAG_NO_BUFFERING
            case ERROR_NOACCESS:                    // Invalid buffer memory address
            case ERROR_ARITHMETIC_OVERFLOW:         // Offset + length overflowed
            case ERROR_BAD_PIPE:                    // Pipe state is invalid
            case ERROR_PIPE_LISTENING:              // Pipe server waiting for a client; nothing to read yet
            case ERROR_INSUFFICIENT_BUFFER:         // Buffer too small
                return ReadResult::InvalidArgument;
            case ERROR_INVALID_FUNCTION:            // Device/handle doesn't support reading (e.g. directory handle)
            case ERROR_NOT_SUPPORTED:               // Request not supported
                return ReadResult::Unsupported;

            // ---- Connections ----
            case WSAECONNRESET:                     // Socket: connection reset by peer
            case WSAECONNABORTED:                   // Socket: connection aborted locally
                return ReadResult::ConnectionReset;

            // ---- Permissions / protection ----
            case ERROR_ACCESS_DENIED:               // Handle wasn't opened with read access
            case ERROR_NETWORK_ACCESS_DENIED:       // Network access denied
            case ERROR_VIRUS_INFECTED:              // Antivirus blocked the operation
            case ERROR_VIRUS_DELETED:               // Antivirus removed the file
                return ReadResult::PermissionDenied;
            case ERROR_LOCK_VIOLATION:              // Byte range locked by another handle
            case ERROR_SHARING_VIOLATION:           // Sharing conflict
                return ReadResult::Locked;

            // ---- Resources ----
            case ERROR_NOT_ENOUGH_MEMORY:           // Out of memory
            case ERROR_NOT_ENOUGH_QUOTA:            // Quota for pending async requests/locked pages exhausted
            case ERROR_NO_SYSTEM_RESOURCES:         // Insufficient system resources
            case ERROR_WORKING_SET_QUOTA:           // Working set quota hit
            case ERROR_NONPAGED_SYSTEM_RESOURCES:   // Non-paged pool exhausted
            case ERROR_PAGED_SYSTEM_RESOURCES:      // Paged pool exhausted
            case ERROR_INVALID_USER_BUFFER:         // Too many outstanding async I/O requests
            case ERROR_BUSY:                        // Resource busy
                return ReadResult::OutOfResources;

            // ---- Cancellation ----
            case ERROR_OPERATION_ABORTED:           // CancelIo/CancelIoEx, or issuing thread exited
                return ReadResult::Cancelled;

            // ---- Hardware / media / filesystem ----
            case ERROR_CRC:                         // Data error (CRC)
            case ERROR_SEEK:                        // Disk can't locate the area
            case ERROR_SECTOR_NOT_FOUND:            // Sector not found
            case ERROR_READ_FAULT:                  // Device failed the read
            case ERROR_GEN_FAILURE:                 // Generic device failure
            case ERROR_IO_DEVICE:                   // I/O device error
            case ERROR_DISK_OPERATION_FAILED:       // Disk operation failed
            case ERROR_DISK_CORRUPT:                // Disk structure corrupt
            case ERROR_FILE_CORRUPT:                // File corrupt
            case ERROR_FILE_INVALID:                // Volume externally altered; handle no longer valid
            case ERROR_UNRECOGNIZED_VOLUME:         // Volume not recognized
            case ERROR_DECRYPTION_FAILED:           // EFS decryption failure
                return ReadResult::IoError;
            case ERROR_NOT_READY:                   // Device not ready (e.g. empty drive)
            case ERROR_DEV_NOT_EXIST:               // Device no longer exists
            case ERROR_DEVICE_NOT_CONNECTED:        // Device disconnected
            case ERROR_DEVICE_REMOVED:              // Device removed
            case ERROR_NO_MEDIA_IN_DRIVE:           // No media in drive
            case ERROR_MEDIA_CHANGED:               // Media changed
            case ERROR_BUS_RESET:                   // Bus was reset
                return ReadResult::DeviceGone;

            // ---- Network (SMB / redirectors) ----
            case ERROR_NETNAME_DELETED:             // Network name no longer available (connection dropped)
            case ERROR_NETWORK_BUSY:                // Network busy
            case ERROR_UNEXP_NET_ERR:               // Unexpected network error
            case ERROR_SEM_TIMEOUT:                 // Network/semaphore timeout
            case ERROR_VC_DISCONNECTED:             // Session disconnected
                return ReadResult::NetworkError;

            default:
                return ReadResult::Unknown;
        }
#else
        ssize_t result;
        do {
            result = ::pread(handle, buf, count, offset);
            if (result > 0 || (result == 0 && count == 0)) {
                readBytes = static_cast<size_t>(result);
                return ReadResult::Ok;
            }
            if (result == 0) {
                readBytes = 0;
                return ReadResult::EndOfStream; // 0 bytes with count > 0 means EOF / peer closed
            }
            osError = static_cast<uint32_t>(errno);
        } while (osError == EINTR);     // EINTR: signal arrived before any data was read; retry
        
        readBytes = 0;
        switch (errno) {
            // ---- Handle / argument problems ----
            case EBADF:                             // fd invalid or not open for reading
                return ReadResult::InvalidHandle;
            case EFAULT:                            // buf points outside accessible address space
            case EINVAL:                            // fd unsuitable for reading, bad count, or O_DIRECT misalignment
            case EOVERFLOW:                         // Offset can't be represented
                return ReadResult::InvalidArgument;
            case EISDIR:                            // fd refers to a directory
                return ReadResult::IsDirectory;
            case EOPNOTSUPP:                        // Operation not supported on this fd/filesystem
                return ReadResult::Unsupported;

            // ---- Would block ----
            case EAGAIN:                            // Non-blocking fd, no data available yet
    #if EAGAIN != EWOULDBLOCK
            case EWOULDBLOCK:                       // Same meaning; separate value on some platforms
    #endif
                return ReadResult::WouldBlock;

            // ---- Connections ----
            case ECONNRESET:                        // Connection reset by peer
                return ReadResult::ConnectionReset;

            // ---- Permissions / protection ----
            case EPERM:                             // Blocked by a security mechanism (e.g. fanotify permission events)
                return ReadResult::PermissionDenied;

            // ---- Resources ----
            case ENOMEM:                            // Out of memory
            case ENOBUFS:                           // Out of buffer space
                return ReadResult::OutOfResources;

            // ---- Cancellation ----
            case ECANCELED:                         // Operation cancelled (async/driver specific)
                return ReadResult::Cancelled;

            // ---- Hardware / media / filesystem ----
            case EIO:                               // Low-level I/O error; also a background process group
                                                    // reading its controlling terminal
                return ReadResult::IoError;
            case ENXIO:                             // Device doesn't exist or request is outside its capabilities
            case ESTALE:                            // Stale file handle (NFS)
                return ReadResult::DeviceGone;

            // ---- Network ----
            case ENOTCONN:                          // Socket is not connected
            case ETIMEDOUT:                         // Connection/operation timed out
                return ReadResult::NetworkError;

            default:
                return ReadResult::Unknown;
        }
#endif
    }

#ifdef XTD_PLATFORM_WINDOWS
    HandleType getInputHandle() noexcept { return ::GetStdHandle(STD_INPUT_HANDLE); }
    HandleType getOutputHandle() noexcept { return ::GetStdHandle(STD_OUTPUT_HANDLE); }
    HandleType getErrorHandle() noexcept { return ::GetStdHandle(STD_ERROR_HANDLE); }
    HandleType getInvalidHandle() noexcept { return INVALID_HANDLE_VALUE; }
#else
    HandleType getInputHandle() noexcept { return STDIN_FILENO; }
    HandleType getOutputHandle() noexcept { return STDOUT_FILENO; }
    HandleType getErrorHandle() noexcept { return STDERR_FILENO; }
    HandleType getInvalidHandle() noexcept { return -1; }
#endif

    // Windows filenames are double word (2 byte) code points, that may or may not be valid UTF16
    // Reasoning about filename validity is passed to a higher level parser
    OpenHandleResult openHandle(HandleType& dst, OpenHandleFlags flags, OpenHandleMode mode, const NativeCharType* name, uint32_t& osError) noexcept {
    #if defined(XTD_PLATFORM_WINDOWS)
        DWORD access = 0;
        DWORD disposition = 0;
        DWORD sharingMode = FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE; // Imitate posix, make explicit protection
        DWORD flagsAndAttributes = FILE_ATTRIBUTE_NORMAL;

        const bool read = flags.hasFlag(OpenHandleBits::Read);
        const bool write = flags.hasFlag(OpenHandleBits::Write);
        const bool truncates = mode == OpenHandleMode::CreateOrTruncate || mode == OpenHandleMode::TruncateExisting;

        if ((!read && !write) || (truncates && !write)) {
            osError = 0;
            return OpenHandleResult::InvalidFlags;
        }

        switch (mode) {
            case OpenHandleMode::OpenExisting:     disposition = OPEN_EXISTING; break;
            case OpenHandleMode::OpenOrCreate:     disposition = OPEN_ALWAYS; break;
            case OpenHandleMode::CreateNew:        disposition = CREATE_NEW; break;
            case OpenHandleMode::CreateOrTruncate: disposition = CREATE_ALWAYS; break;
            case OpenHandleMode::TruncateExisting: disposition = TRUNCATE_EXISTING; break;
        }

        if(write) access |= GENERIC_WRITE;
        if(read) access |= GENERIC_READ;

        dst = CreateFileW(
            name,
            access,
            sharingMode,
            nullptr,
            disposition,
            flagsAndAttributes,
            nullptr
        );

        if(dst == INVALID_HANDLE_VALUE) {
            osError = ::GetLastError();
            switch (osError) {
                case ERROR_FILE_NOT_FOUND: return OpenHandleResult::FileNotFound;
                case ERROR_PATH_NOT_FOUND: return OpenHandleResult::PathNotFound;
                case ERROR_ACCESS_DENIED: return OpenHandleResult::AccessDenied;
                case ERROR_ALREADY_EXISTS: 
                case ERROR_FILE_EXISTS: return OpenHandleResult::FileExists;
                case ERROR_SHARING_VIOLATION: return OpenHandleResult::SharingViolation;
                default: return OpenHandleResult::Unknown;
            }
        }
        return OpenHandleResult::Ok;
    #else
        int openFlags = 0;

        const bool read = flags.hasFlag(OpenHandleBits::Read);
        const bool write = flags.hasFlag(OpenHandleBits::Write);
        const bool truncates = mode == OpenHandleMode::CreateOrTruncate || mode == OpenHandleMode::TruncateExisting;

        if ((!read && !write) || (truncates && !write)) {
            osError = 0;
            return OpenHandleResult::InvalidFlags;
        }

        // Access mode
        if (read && write) openFlags |= O_RDWR;
        else if (write) openFlags |= O_WRONLY;
        else openFlags |= O_RDONLY;

        // Creation / truncation
        switch (mode) {
            case OpenHandleMode::OpenExisting:     break;
            case OpenHandleMode::OpenOrCreate:     openFlags |= O_CREAT; break;
            case OpenHandleMode::CreateNew:        openFlags |= O_CREAT | O_EXCL; break;
            case OpenHandleMode::CreateOrTruncate: openFlags |= O_CREAT | O_TRUNC; break;
            case OpenHandleMode::TruncateExisting: openFlags |= O_TRUNC; break;
        }

        dst = ::open(name, openFlags, 0666);

        if (dst == -1) {
            osError = static_cast<uint32_t>(errno);

            switch (osError) {
                case ENOENT:
                    return OpenHandleResult::FileNotFound;

                case ENOTDIR:
                    return OpenHandleResult::PathNotFound;

                case EACCES:
                case EPERM:
                case EROFS:
                    return OpenHandleResult::AccessDenied;

                case EEXIST:
                    return OpenHandleResult::FileExists;

                case EBUSY:
                    return OpenHandleResult::SharingViolation;

                default:
                    return OpenHandleResult::Unknown;
            }
        }

        return OpenHandleResult::Ok;
    #endif
    }

    CloseHandleResult closeHandle(HandleType handle, uint32_t& osError) noexcept {
    #if defined(XTD_PLATFORM_WINDOWS)
        // INVALID_HANDLE_VALUE doubles as the current-process pseudo-handle,
        // so CloseHandle won't reliably reject it
        if (handle == INVALID_HANDLE_VALUE || handle == nullptr) {
            osError = ERROR_INVALID_HANDLE;
            return CloseHandleResult::InvalidHandle;
        }

        if (::CloseHandle(handle)) return CloseHandleResult::Ok;

        osError = ::GetLastError();
        return osError == ERROR_INVALID_HANDLE ? CloseHandleResult::InvalidHandle : CloseHandleResult::Unknown;
    #else
        if (handle < 0) {
            osError = EBADF;
            return CloseHandleResult::InvalidHandle;
        }

        if (::close(handle) == 0) return CloseHandleResult::Ok;

        osError = static_cast<uint32_t>(errno);

        switch (osError) {
            // Linux has already released the descriptor; retrying could
            // close one that another thread has just opened
            case EINTR:  return CloseHandleResult::Ok;
            case EBADF:  return CloseHandleResult::InvalidHandle;
            case EIO:    return CloseHandleResult::IoError;
            case ENOSPC:
            case EDQUOT: return CloseHandleResult::NoSpace;
            default:     return CloseHandleResult::Unknown;
        }
    #endif
    }

    SetHandlePointerResult setHandlePointer(HandleType handle, SetHandlePointerMode mode, int64_t offset, uint64_t& position, uint32_t& osError) noexcept {
    #if defined(XTD_PLATFORM_WINDOWS)
        if (handle == INVALID_HANDLE_VALUE || handle == nullptr) {
            osError = ERROR_INVALID_HANDLE;
            return SetHandlePointerResult::InvalidHandle;
        }

        DWORD nativeMode = 0;
        LARGE_INTEGER offsetNative; 
        offsetNative.QuadPart = offset;

        LARGE_INTEGER positionNative;

        switch(mode) {
            case SetHandlePointerMode::Begin: nativeMode = FILE_BEGIN; break;
            case SetHandlePointerMode::Offset: nativeMode = FILE_CURRENT; break;
            case SetHandlePointerMode::End: nativeMode = FILE_END; break;
        }

        if (::SetFilePointerEx(handle, offsetNative, &positionNative, nativeMode)) {
            position = positionNative.QuadPart;
            return SetHandlePointerResult::Ok;
        }

        osError = ::GetLastError();
        return SetHandlePointerResult::Unknown;
    #else
        if (handle < 0) {
            osError = EBADF;
            return SetHandlePointerResult::InvalidHandle;
        }

        int whence = 0;

        switch(mode) {
            case SetHandlePointerMode::Begin: whence = SEEK_SET; break;
            case SetHandlePointerMode::Offset: whence = SEEK_CUR; break;
            case SetHandlePointerMode::End: whence = SEEK_END; break;
        }

        auto res = ::lseek(handle, offset, whence);
        if (res > -1) {
            position = res;
            return SetHandlePointerResult::Ok;
        }

        osError = static_cast<uint32_t>(errno);

        switch (osError) {
            case EBADF :        return SetHandlePointerResult::InvalidHandle;
            case EINVAL :       return SetHandlePointerResult::InvalidArgument;
            case EOVERFLOW :    return SetHandlePointerResult::Overflow;
            case ESPIPE :       return SetHandlePointerResult::NotFile;
            default:            return SetHandlePointerResult::Unknown;
        }
    #endif
    }

    HandleSizeResult handleSize(HandleType handle, size_t& size, uint32_t& osError) noexcept {
    #if defined(XTD_PLATFORM_WINDOWS)
        if (handle == INVALID_HANDLE_VALUE || handle == nullptr) {
            osError = ERROR_INVALID_HANDLE;
            return HandleSizeResult::InvalidHandle;
        }
        LARGE_INTEGER s;
        if (::GetFileSizeEx(handle, &s)) {
            size = static_cast<size_t>(s.QuadPart);
            return HandleSizeResult::Ok;
        }

        osError = ::GetLastError();
        return HandleSizeResult::Unknown;
    #else
        if (handle < 0) {
            osError = EBADF;
            return HandleSizeResult::InvalidHandle;
        }
        struct stat st;
        if (::fstat(handle, &st) == 0) { 
            size = static_cast<uint64_t>(st.st_size);
            return HandleSizeResult::Ok;
        }

        osError = static_cast<uint32_t>(errno);
        switch (osError) {
            case EACCES :       return HandleSizeResult::AccessDenied;
            case EBADF :        return HandleSizeResult::InvalidHandle;
            case EFAULT :       return HandleSizeResult::InvalidArgument;
            case ENOTDIR :
            case ENOENT :       return HandleSizeResult::FileNotFound;
            case EOVERFLOW :    return HandleSizeResult::Overflow;
            default:            return HandleSizeResult::Unknown;
        }
    #endif
    }

    DeleteFileResult deleteFile(const NativeCharType* name, uint32_t& osError) noexcept {
    #if defined(XTD_PLATFORM_WINDOWS)
        if (::DeleteFileW(name)) return DeleteFileResult::Ok;

        osError = ::GetLastError();
        switch (osError) {
            // Linux has already released the descriptor; retrying could
            // close one that another thread has just opened
            case ERROR_FILE_NOT_FOUND:  return DeleteFileResult::FileNotFound;
            case ERROR_ACCESS_DENIED:  return DeleteFileResult::AccessDenied;
            default:     return DeleteFileResult::Unknown;
        }
    #else
        if (::unlink(name) == 0) return DeleteFileResult::Ok;

        osError = static_cast<uint32_t>(errno);
        switch (osError) {
            case EPERM:
            case EACCES:  return DeleteFileResult::AccessDenied;
            case EBUSY:  return DeleteFileResult::Busy;
            case EIO:  return DeleteFileResult::IoError;
            case EISDIR:  return DeleteFileResult::IsDirectory;
            case ENOENT:  return DeleteFileResult::FileNotFound;
            default:     return DeleteFileResult::Unknown;
        }
    #endif
    }

    GetPathInfoResult getPathInfo(const NativeCharType* name, PathInfo& info, uint32_t& osError) noexcept {
    #if defined(XTD_PLATFORM_WINDOWS)
        WIN32_FILE_ATTRIBUTE_DATA infoNative{};
        
        if (::GetFileAttributesExW(name, GetFileExInfoStandard, &infoNative)) {
            const DWORD attr = infoNative.dwFileAttributes;
            info.type = (attr & FILE_ATTRIBUTE_DIRECTORY) ? PathType::Directory : PathType::File;

            // The reparse tag is only available through FindFirstFileEx (dwReserved0),
            // so only pay for the extra call when the attribute is set.
            if (attr & FILE_ATTRIBUTE_REPARSE_POINT) {
                WIN32_FIND_DATAW fd{};
                HANDLE h = ::FindFirstFileExW(name, FindExInfoBasic, &fd, FindExSearchNameMatch, nullptr, 0);
                if (h != INVALID_HANDLE_VALUE) {
                    ::FindClose(h);

                    // Defined locally because older SDKs lack some of these.
                    constexpr DWORD ReparseTagMountPoint  = 0xA0000003;
                    constexpr DWORD ReparseTagSymlink     = 0xA000000C;
                    constexpr DWORD ReparseTagAppExecLink = 0x8000001B;
                    constexpr DWORD ReparseTagAfUnix      = 0x80000023;
                    constexpr DWORD ReparseTagLxSymlink   = 0xA000001D;
                    constexpr DWORD ReparseTagLxFifo      = 0x80000024;
                    constexpr DWORD ReparseTagLxChr       = 0x80000025;
                    constexpr DWORD ReparseTagLxBlk       = 0x80000026;

                    switch (fd.dwReserved0) {
                        case ReparseTagSymlink:
                        case ReparseTagLxSymlink:   info.type = PathType::Symlink;      break;
                        case ReparseTagMountPoint:  info.type = PathType::Junction;     break;
                        case ReparseTagAppExecLink: info.type = PathType::AppExecLink;  break;
                        case ReparseTagAfUnix:      info.type = PathType::Socket;       break;
                        case ReparseTagLxFifo:      info.type = PathType::Fifo;         break;
                        case ReparseTagLxChr:       info.type = PathType::CharDevice;   break;
                        case ReparseTagLxBlk:       info.type = PathType::BlockDevice;  break;
                        default:                    break;
                    }
                }
            }

            info.size = infoNative.nFileSizeHigh;
            info.size <<= sizeof(DWORD) * CHAR_BIT;
            info.size = infoNative.nFileSizeLow;

            constexpr int64_t EPOCH_DIFF_100NS = 116444736000000000ULL; // 1601 -> 1970
            auto toNs = [](const FILETIME& ft) -> xtd::time::NanoSecond<> {
                int64_t t = (static_cast<uint64_t>(ft.dwHighDateTime) << 32) | ft.dwLowDateTime;
                t -= EPOCH_DIFF_100NS;
                return xtd::time::NanoSecond<>(t * 100);
            };

            info.lastAccessTime = toNs(infoNative.ftLastAccessTime);
            info.lastWriteTime = toNs(infoNative.ftLastWriteTime);
            
            return GetPathInfoResult::Ok;
        }

        osError = ::GetLastError();
        switch (osError) {
            case ERROR_PATH_NOT_FOUND:
            case ERROR_FILE_NOT_FOUND:  return GetPathInfoResult::FileNotFound;
            case ERROR_ACCESS_DENIED:  return GetPathInfoResult::AccessDenied;
            case ERROR_INVALID_NAME:  return GetPathInfoResult::InvalidName;
            case ERROR_INVALID_PARAMETER:  return GetPathInfoResult::InvalidArgument;
            default:     return GetPathInfoResult::Unknown;
        }
    #else
        struct stat st{};
        if (::stat(name, &st) == 0) {

            switch (st.st_mode & S_IFMT) {
                case S_IFREG:  info.type = PathType::File;        break;
                case S_IFDIR:  info.type = PathType::Directory;   break;
                case S_IFLNK:  info.type = PathType::Symlink;     break;
                case S_IFBLK:  info.type = PathType::BlockDevice; break;
                case S_IFCHR:  info.type = PathType::CharDevice;  break;
                case S_IFIFO:  info.type = PathType::Fifo;        break;
                case S_IFSOCK: info.type = PathType::Socket;      break;
                default:       info.type = PathType::Other;       break;
            }

            info.size = static_cast<uint64_t>(st.st_size);

            auto toNs = [](const timespec& ts) -> xtd::time::NanoSecond<> {
                return xtd::time::NanoSecond<>(static_cast<int64_t>(ts.tv_sec) * 1'000'000'000LL + ts.tv_nsec);
            };

        #if defined(__APPLE__)
            info.lastAccessTime = toNs(st.st_atimespec);
            info.lastWriteTime  = toNs(st.st_mtimespec);
        #else
            info.lastAccessTime = toNs(st.st_atim);
            info.lastWriteTime  = toNs(st.st_mtim);
        #endif
            return GetPathInfoResult::Ok;
        }

        osError = static_cast<uint32_t>(errno);
        switch (errno) {
            case ENOENT:
            case ENOTDIR:       return GetPathInfoResult::FileNotFound;
            case EACCES:
            case EPERM:         return GetPathInfoResult::AccessDenied;
            case ENAMETOOLONG:
            case EILSEQ:        return GetPathInfoResult::InvalidName;
            case EINVAL:
            case EFAULT:        return GetPathInfoResult::InvalidArgument;
            default:            return GetPathInfoResult::Unknown;
        }
    #endif
    }

    RenamePathResult renamePath(const NativeCharType* name, const NativeCharType* newName, uint32_t& osError) noexcept {
    #if defined(XTD_PLATFORM_WINDOWS)
        DWORD flags = MOVEFILE_COPY_ALLOWED | MOVEFILE_REPLACE_EXISTING;

        if (::MoveFileExW(name, newName, flags)) return RenamePathResult::Ok;

        osError = ::GetLastError();
        switch (osError) {
            case ERROR_PATH_NOT_FOUND:
            case ERROR_FILE_NOT_FOUND:  return RenamePathResult::FileNotFound;
            case ERROR_ACCESS_DENIED:  return RenamePathResult::AccessDenied;
            case ERROR_INVALID_NAME:  return RenamePathResult::InvalidName;
            case ERROR_INVALID_PARAMETER:  return RenamePathResult::InvalidArgument;
            default:     return RenamePathResult::Unknown;
        }
    #else
        if(rename(name, newName) == 0) return RenamePathResult::Ok;
        osError = static_cast<uint32_t>(errno);
        switch (errno) {
            case ENOENT:
            case ENOTDIR:       return RenamePathResult::FileNotFound;
            case EACCES:
            case EPERM:         return RenamePathResult::AccessDenied;
            case ENAMETOOLONG:
            case EILSEQ:        return RenamePathResult::InvalidName;
            case EINVAL:
            case EFAULT:        return RenamePathResult::InvalidArgument;
            default:            return RenamePathResult::Unknown;
        }
    #endif
    }

    CreateDirectoryResult createDirectory(const NativeCharType* name, uint32_t& osError) noexcept {
    #if defined(XTD_PLATFORM_WINDOWS)
        if (::CreateDirectoryW(name, nullptr)) return CreateDirectoryResult::Ok;

        osError = ::GetLastError();
        switch (osError) {
            case ERROR_ALREADY_EXISTS:  return CreateDirectoryResult::AlreadyExists;
            case ERROR_PATH_NOT_FOUND:  return CreateDirectoryResult::PathNotFound;
            default:                    return CreateDirectoryResult::Unknown;
        }
    #else
        if(mkdir(name, 0777) == 0) return CreateDirectoryResult::Ok;

        osError = static_cast<uint32_t>(errno);
        switch (errno) {
            case EFAULT:
            case EPERM:
            case EROFS:
            case EACCES:        return CreateDirectoryResult::AccessDenied;
            case EEXIST:        return CreateDirectoryResult::AlreadyExists;
            case ENOENT:
            case ENOTDIR:       return CreateDirectoryResult::PathNotFound;
            case EINVAL:        return CreateDirectoryResult::InvalidName;
            case ENAMETOOLONG:  return CreateDirectoryResult::NameTooLong;
            default:            return CreateDirectoryResult::Unknown;
        }
    #endif
    }
    
    RemoveDirectoryResult removeDirectory(const NativeCharType* name, uint32_t& osError) noexcept {
    #if defined(XTD_PLATFORM_WINDOWS)
        if (::RemoveDirectoryW(name)) return RemoveDirectoryResult::Ok;

        osError = ::GetLastError();
        switch (osError) {
            case ERROR_FILE_NOT_FOUND:  return RemoveDirectoryResult::PathNotFound;
            default:                    return RemoveDirectoryResult::Unknown;
        }
    #else
        if(rmdir(name) == 0) return RemoveDirectoryResult::Ok;

        osError = static_cast<uint32_t>(errno);
        switch (errno) {
            case EFAULT:
            case EPERM:
            case EROFS:
            case EACCES:        return RemoveDirectoryResult::AccessDenied;
            case ENOENT:
            case ENOTDIR:
            case ENOTEMPTY:
            case EEXIST:
            case EINVAL:        return RemoveDirectoryResult::InvalidName;
            default:            return RemoveDirectoryResult::Unknown;
        }
    #endif
    }

    inline bool isDotEntry(const NativeCharType* name) { return name[0] == L'.' && (name[1] == 0 || (name[1] == L'.' && name[2] == 0)); }

    OpenDirectoryIteratorResult openDirectoryIterator(const NativeCharType* name, DirectoryIterator& it, uint32_t& osError) noexcept {
    #if defined(XTD_PLATFORM_WINDOWS)
        auto& data = *reinterpret_cast<WIN32_FIND_DATAW*>(it.findDataW);
        it.hFind = FindFirstFileExW(
            name,
            FindExInfoBasic,              // skips the 8.3 short name lookup, faster
            &data,
            FindExSearchNameMatch,
            nullptr,
            FIND_FIRST_EX_LARGE_FETCH);   // bigger buffer, fewer syscalls
        if(it.hFind == INVALID_HANDLE_VALUE) {
            osError = ::GetLastError();
            it.hFind = nullptr;
            switch (osError) {
                case ERROR_PATH_NOT_FOUND:          return OpenDirectoryIteratorResult::PathNotFound;
                case ERROR_FILE_NOT_FOUND:          return OpenDirectoryIteratorResult::EndOfDirectory;
                case ERROR_ACCESS_DENIED:           return OpenDirectoryIteratorResult::AccessDenied;
                case ERROR_INVALID_NAME:            return OpenDirectoryIteratorResult::InvalidName;
                case ERROR_FILENAME_EXCED_RANGE:    return OpenDirectoryIteratorResult::PathTooLong;
                default:                            return OpenDirectoryIteratorResult::Unknown;
            }
        }
        //Skip dot entries
        for(;;) {
            if(!isDotEntry(data.cFileName)) break;
            if(::FindNextFileW(it.hFind, &data)) continue;
            else {
                uint32_t closeError;
                osError = ::GetLastError();
                closeDirectoryIterator(it, closeError); // Ignore result
                switch (osError) {
                    case ERROR_NO_MORE_FILES:   return OpenDirectoryIteratorResult::EndOfDirectory;
                    default:                    return OpenDirectoryIteratorResult::Unknown;
                }
            }
        };
    #else
        DIR* d = ::opendir(name);
        it.dir = reinterpret_cast<void*>(d);
        if(!d) {
            osError = static_cast<uint32_t>(errno);
            it.dir = nullptr;
            switch (errno) {
                case ENAMETOOLONG:  return OpenDirectoryIteratorResult::InvalidName;
                case ENOENT:        return OpenDirectoryIteratorResult::PathNotFound;
                default:            return OpenDirectoryIteratorResult::Unknown;
            }
        }
        it.fd = ::dirfd(d);
        for(;;) {
            errno = 0;
            const dirent* e = ::readdir(d);
            if(!e) {
                uint32_t closeError;
                osError = errno;
                closeDirectoryIterator(it, closeError); // Ignore result
                switch (osError) {
                    case 0:     return OpenDirectoryIteratorResult::EndOfDirectory; // errno 0 means a clean end
                    default:    return OpenDirectoryIteratorResult::Unknown;
                }
            }
            if(!isDotEntry(e->d_name)) { it.current = e; break; }
        }
    #endif
        return OpenDirectoryIteratorResult::Ok;
    }
    CloseDirectoryIteratorResult closeDirectoryIterator(DirectoryIterator& it, uint32_t& osError) noexcept {
    #if defined(XTD_PLATFORM_WINDOWS)
        if(::FindClose(it.hFind)) {
            it.hFind = nullptr; // Identifies an end iterator
            return CloseDirectoryIteratorResult::Ok;
        }
        osError = ::GetLastError();
        switch (osError) {
            case ERROR_INVALID_HANDLE:  return CloseDirectoryIteratorResult::InvalidArgument;
            default:                    return CloseDirectoryIteratorResult::Unknown;
        }
    #else
        if(!closedir(reinterpret_cast<DIR*>(it.dir))) {
            it.dir = nullptr; // Identifies an end iterator
            return CloseDirectoryIteratorResult::Ok;
        }
        osError = errno;
        switch (osError) {
            case EBADF:  return CloseDirectoryIteratorResult::InvalidArgument;
            default:     return CloseDirectoryIteratorResult::Unknown;
        }
    #endif
    }

    // Advances the current directory iterator
    XTD_API IterateDirectoryResult iterateDirectory(DirectoryIterator& it, uint32_t& osError) noexcept {
    #if defined(XTD_PLATFORM_WINDOWS)
        auto& data = *reinterpret_cast<WIN32_FIND_DATAW*>(it.findDataW);
        //skip entries like . and .., they are shortcuts for current directory and parent directory
        do {
            if(!::FindNextFileW(it.hFind, &data)) {
                osError = ::GetLastError();
                return osError == ERROR_NO_MORE_FILES ? IterateDirectoryResult::EndOfDirectory : IterateDirectoryResult::Unknown;
            }
        } while(isDotEntry(data.cFileName));
    #else
        for(;;) {
            errno = 0;
            const dirent* e = readdir(static_cast<DIR*>(it.dir));
            if(!e) {
                it.current = nullptr;
                osError = errno;
                switch (osError) {
                    case 0:     return IterateDirectoryResult::EndOfDirectory; // errno 0 means a clean end
                    default:    return IterateDirectoryResult::Unknown;
                }
            }
            if(!isDotEntry(e->d_name)) { it.current = e; break; }
        }
    #endif
        return IterateDirectoryResult::Ok;
    }

    // Free on both platforms, UB if called on an end directory
    const NativeCharType* iteratorEntryName(const DirectoryIterator& it) noexcept {
    #if defined(XTD_PLATFORM_WINDOWS)
        return reinterpret_cast<const WIN32_FIND_DATAW*>(it.findDataW)->cFileName;
    #else
        return reinterpret_cast<const dirent*>(it.current)->d_name;
    #endif
    }

    // Free on windows, one syscall on posix
    IteratorEntryInfoResult iteratorEntryInfo(const DirectoryIterator& it, DirectoryEntryInfo& info, uint32_t& osError) noexcept {
    #if defined(XTD_PLATFORM_WINDOWS)
        (void)osError;
        const WIN32_FIND_DATAW& data = *reinterpret_cast<const WIN32_FIND_DATAW*>(it.findDataW);
        // Defined locally because older SDKs lack some of these.
        constexpr DWORD ReparseTagMountPoint  = 0xA0000003;
        constexpr DWORD ReparseTagSymlink     = 0xA000000C;
        constexpr DWORD ReparseTagAppExecLink = 0x8000001B;
        constexpr DWORD ReparseTagAfUnix      = 0x80000023;
        constexpr DWORD ReparseTagLxSymlink   = 0xA000001D;
        constexpr DWORD ReparseTagLxFifo      = 0x80000024;
        constexpr DWORD ReparseTagLxChr       = 0x80000025;
        constexpr DWORD ReparseTagLxBlk       = 0x80000026;

        info.type = (data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) ? PathType::Directory : PathType::File;
        if(data.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT){
            switch (data.dwReserved0) {
                case ReparseTagSymlink:
                case ReparseTagLxSymlink:   info.type = PathType::Symlink;      break;
                case ReparseTagMountPoint:  info.type = PathType::Junction;     break;
                case ReparseTagAppExecLink: info.type = PathType::AppExecLink;  break;
                case ReparseTagAfUnix:      info.type = PathType::Socket;       break;
                case ReparseTagLxFifo:      info.type = PathType::Fifo;         break;
                case ReparseTagLxChr:       info.type = PathType::CharDevice;   break;
                case ReparseTagLxBlk:       info.type = PathType::BlockDevice;  break;
                default:                    break;
            }
        }
        info.size = (uint64_t(data.nFileSizeHigh) << 32) | data.nFileSizeLow;
        constexpr int64_t EPOCH_DIFF_100NS = 116444736000000000ULL; // 1601 -> 1970
        auto toNs = [](const FILETIME& ft) -> xtd::time::NanoSecond<> {
            int64_t t = (static_cast<uint64_t>(ft.dwHighDateTime) << 32) | ft.dwLowDateTime;
            t -= EPOCH_DIFF_100NS;
            return xtd::time::NanoSecond<>(t * 100);
        };

        info.lastAccessTime = toNs(data.ftLastAccessTime);
        info.lastWriteTime = toNs(data.ftLastWriteTime);
    #else
        const dirent* e = static_cast<const dirent*>(it.current);
        struct stat st;
        if(::fstatat(it.fd, e->d_name, &st, AT_SYMLINK_NOFOLLOW) != 0) {
            osError = static_cast<uint32_t>(errno);
            switch (errno) {
                case ENOENT:
                case ENOTDIR:       return IteratorEntryInfoResult::FileNotFound;
                case EACCES:
                case EPERM:         return IteratorEntryInfoResult::AccessDenied;
                case ENAMETOOLONG:
                case EILSEQ:        return IteratorEntryInfoResult::InvalidName;
                case EINVAL:
                case EFAULT:        return IteratorEntryInfoResult::InvalidArgument;
                default:            return IteratorEntryInfoResult::Unknown;
            }
        }

        switch (st.st_mode & S_IFMT) {
            case S_IFREG:  info.type = PathType::File;        break;
            case S_IFDIR:  info.type = PathType::Directory;   break;
            case S_IFLNK:  info.type = PathType::Symlink;     break;
            case S_IFBLK:  info.type = PathType::BlockDevice; break;
            case S_IFCHR:  info.type = PathType::CharDevice;  break;
            case S_IFIFO:  info.type = PathType::Fifo;        break;
            case S_IFSOCK: info.type = PathType::Socket;      break;
            default:       info.type = PathType::Other;       break;
        }

        info.size = static_cast<uint64_t>(st.st_size);

        auto toNs = [](const timespec& ts) -> xtd::time::NanoSecond<> {
            return xtd::time::NanoSecond<>(static_cast<int64_t>(ts.tv_sec) * 1'000'000'000LL + ts.tv_nsec);
        };

    #if defined(__APPLE__)
        info.lastAccessTime = toNs(st.st_atimespec);
        info.lastWriteTime  = toNs(st.st_mtimespec);
    #else
        info.lastAccessTime = toNs(st.st_atim);
        info.lastWriteTime  = toNs(st.st_mtim);
    #endif

    #endif
        return IteratorEntryInfoResult::Ok;
    }
} // namespace xtd