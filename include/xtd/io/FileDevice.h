#pragma once
#include "xtd/StdHeaders.h"

#include "xtd/io/IODevice.h"
#include "xtd/io/IOSeekableDevice.h"
#include "xtd/containers/StringView.h"
#include "xtd/platform/Utilities.h"

namespace xtd::io {

    // RAII wrapper over a file handle
    template<bool isRead, bool isWrite>
    class FileDeviceBase {
    public:
        using WriteResult = IODevice::WriteResult;
        using ReadResult = IODevice::ReadResult;
        using HandleType = IODevice::HandleType;
        using OpenMode = xtd::platform::OpenHandleMode;

        using CloseHandleResult = xtd::platform::CloseHandleResult;
        using OpenHandleResult = xtd::platform::OpenHandleResult;

	private:
		IOSeekableDevice _device;

	public:
		explicit FileDeviceBase(xtd::containers::StringViewBase<xtd::platform::NativeCharType> filename, OpenMode mode = OpenMode::OpenOrCreate) noexcept :
            _device(xtd::platform::getInvalidHandle()) {
            openImpl(filename, mode);
        }

        FileDeviceBase() : _device(xtd::platform::getInvalidHandle()) {}
        ~FileDeviceBase() { close(); }
		
        FileDeviceBase(FileDeviceBase&& other) noexcept : _device(std::exchange(other._device, IOSeekableDevice(xtd::platform::getInvalidHandle()))) {}
        FileDeviceBase& operator=(FileDeviceBase&& other) noexcept {
            if(&other == this) return *this;
            close();
            _device = std::exchange(other._device, IOSeekableDevice(xtd::platform::getInvalidHandle()));
            return *this;
        }
        FileDeviceBase(const FileDeviceBase&) noexcept = delete;
        FileDeviceBase& operator=(const FileDeviceBase&) noexcept = delete;

        CloseHandleResult close() {
            if(!isOpen()) return CloseHandleResult::Ok;
            auto res = xtd::platform::closeHandle(_device.handle());
            _device = IOSeekableDevice(xtd::platform::getInvalidHandle());
            return res;
        }

        OpenHandleResult open(xtd::containers::StringViewBase<xtd::platform::NativeCharType> filename, OpenMode mode = OpenMode::OpenOrCreate) {
            close();
            return openImpl(filename, mode);
        }

        HandleType handle() const { return _device.handle(); }
        bool isOpen() { return _device.handle() != xtd::platform::getInvalidHandle(); }
        size_t offset() const { return _device.offset(); }
        FileDeviceBase& setOffset(size_t offset) { _device.setOffset(offset); return *this; }
        size_t size() const { return _device.size(); }
    
        xtd::containers::Pair<WriteResult, size_t> write(xtd::containers::Span<const uint8_t> buf) noexcept requires(isWrite) { return _device.write(buf); }
        xtd::containers::Pair<ReadResult, size_t> read(xtd::containers::Span<uint8_t> buf) noexcept requires(isRead) { return _device.read(buf); }
        xtd::containers::Pair<ReadResult, size_t> readExact(xtd::containers::Span<uint8_t> buf) noexcept requires(isRead) { return _device.readExact(buf); }

        xtd::containers::Pair<WriteResult, size_t> writeAt(xtd::containers::Span<const uint8_t> buf, size_t offset) noexcept requires(isWrite) { return _device.writeAt(buf, offset); }
        xtd::containers::Pair<ReadResult, size_t> readAt(xtd::containers::Span<uint8_t> buf, size_t offset) noexcept requires(isRead) { return _device.readAt(buf, offset); }
        xtd::containers::Pair<ReadResult, size_t> readExactAt(xtd::containers::Span<uint8_t> buf, size_t offset) noexcept requires(isRead) { return _device.readExactAt(buf, offset); }

    private:
        OpenHandleResult openImpl(xtd::containers::StringViewBase<xtd::platform::NativeCharType> filename, OpenMode mode) {
            HandleType handle;
            xtd::platform::OpenHandleFlags flags = 0;
            if constexpr (isRead) {flags |= xtd::platform::OpenHandleBits::Read;}
            if constexpr (isWrite) {flags |= xtd::platform::OpenHandleBits::Write;}
            auto res = xtd::platform::openHandle(handle, flags, mode, filename.data());
            if(res != xtd::platform::OpenHandleResult::Ok) return res;
            _device = IOSeekableDevice(handle);
            return res;
        }
    };

    using IOFileDevice = FileDeviceBase<true, true>;
    using IFileDevice = FileDeviceBase<true, false>;
    using OFileDevice = FileDeviceBase<false, true>;
}