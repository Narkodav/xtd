#pragma once
#include "xtd/StdHeaders.h"
#include "xtd/containers/Span.h"
#include "xtd/platform/Utilities.h"
#include "xtd/io/IODevice.h"

// Seekable stores an offset and uses readAt/writeAt 
namespace xtd::io {
    template<typename OD>
    concept OSeekableDeviceT = requires(OD d, xtd::containers::Span<const uint8_t> buf, size_t offset) {
        typename OD::WriteResult;
        { d.write(buf) } -> std::same_as<xtd::containers::Pair<typename OD::WriteResult, size_t>>;
        { d.writeAt(buf, offset) } -> std::same_as<xtd::containers::Pair<typename OD::WriteResult, size_t>>;
    };
    template<typename ID>
    concept ISeekableDeviceT = requires(ID d, xtd::containers::Span<uint8_t> buf, size_t offset) {
        typename ID::ReadResult;
        { d.read(buf) } -> std::same_as<xtd::containers::Pair<typename ID::ReadResult, size_t>>;
        { d.readExact(buf) } -> std::same_as<xtd::containers::Pair<typename ID::ReadResult, size_t>>;
        { d.readAt(buf, offset) } -> std::same_as<xtd::containers::Pair<typename ID::ReadResult, size_t>>;
        { d.readExactAt(buf, offset) } -> std::same_as<xtd::containers::Pair<typename ID::ReadResult, size_t>>;
    };

    template<typename IOD>
    concept IOSeekableDeviceT = OSeekableDeviceT<IOD> && ISeekableDeviceT<IOD>;

	// A wrapper around the platform seeking methods, very cheap to construct
    // Caches the handle, so if the handle can be overridden - reconstruct
    // write and reads only at a specified offset
	class IOPositionalDevice {
    public:
        using WriteResult = xtd::platform::WriteResult;
        using ReadResult = xtd::platform::ReadResult;
        using HandleType = xtd::platform::HandleType;

	private:
		HandleType _handle;

	public:
		explicit IOPositionalDevice(HandleType handle) noexcept : _handle(handle) {}
		
        IOPositionalDevice(IOPositionalDevice&&) noexcept = default;
        IOPositionalDevice& operator=(IOPositionalDevice&&) noexcept = default;
        IOPositionalDevice(const IOPositionalDevice&) noexcept = default;
        IOPositionalDevice& operator=(const IOPositionalDevice&) noexcept = default;

        xtd::containers::Pair<WriteResult, size_t> write(xtd::containers::Span<const uint8_t> buf, size_t offset) noexcept {
            size_t writtenBytes = 0;
            WriteResult res = WriteResult::Ok;
            size_t w = 0;
            while(!buf.empty() && res == WriteResult::Ok) {
                res = xtd::platform::writeAt(_handle, offset, buf.data(), buf.size(), w);
                offset += w;
                writtenBytes += w;
                buf = buf.right(w);
            }
            return {res, writtenBytes};
        }

        xtd::containers::Pair<ReadResult, size_t> read(xtd::containers::Span<uint8_t> buf, size_t offset) noexcept {
            size_t readBytes = 0;
            ReadResult res = xtd::platform::readAt(_handle, offset, buf.data(), buf.size(), readBytes);
            return {res, readBytes};
        }

        xtd::containers::Pair<ReadResult, size_t> readExact(xtd::containers::Span<uint8_t> buf, size_t offset) noexcept {
            size_t readBytes = 0, r = 0;
            ReadResult res = ReadResult::Ok;
            while(!buf.empty() && res == ReadResult::Ok) {
                xtd::containers::tie(res, r) = read(buf, offset);
                offset += r;
                readBytes += r;
                buf = buf.right(r);
            }
            return {res, readBytes};
        }

        HandleType handle() const { return _handle; }
	};

	// A wrapper around the platform seeking methods, very cheap to construct
    // Caches the handle, so if the handle can be overridden - reconstruct
    // stores an explicit offset
	class IOSeekableDevice {
    public:
        using WriteResult = xtd::platform::WriteResult;
        using ReadResult = xtd::platform::ReadResult;
        using HandleType = xtd::platform::HandleType;

	private:
		IOPositionalDevice _device;
        size_t _offset;

	public:
		explicit IOSeekableDevice(HandleType handle, size_t offset = 0) noexcept : _device(handle), _offset(offset) {}
		
        IOSeekableDevice(IOSeekableDevice&&) noexcept = default;
        IOSeekableDevice& operator=(IOSeekableDevice&&) noexcept = default;
        IOSeekableDevice(const IOSeekableDevice&) noexcept = default;
        IOSeekableDevice& operator=(const IOSeekableDevice&) noexcept = default;

        xtd::containers::Pair<WriteResult, size_t> write(xtd::containers::Span<const uint8_t> buf) noexcept {
            auto [res, bytes] = writeAt(buf, offset());
            setOffset(offset() + bytes);
            return {res, bytes};
        }

        xtd::containers::Pair<ReadResult, size_t> read(xtd::containers::Span<uint8_t> buf) noexcept {
            auto [res, bytes] = readAt(buf, offset());
            setOffset(offset() + bytes);
            return {res, bytes};
        }

        xtd::containers::Pair<ReadResult, size_t> readExact(xtd::containers::Span<uint8_t> buf) noexcept {
            auto [res, bytes] = readExactAt(buf, offset());
            setOffset(offset() + bytes);
            return {res, bytes};
        }

        xtd::containers::Pair<WriteResult, size_t> writeAt(xtd::containers::Span<const uint8_t> buf, size_t offset) noexcept { return _device.write(buf, offset); }
        xtd::containers::Pair<ReadResult, size_t> readAt(xtd::containers::Span<uint8_t> buf, size_t offset) noexcept { return _device.read(buf, offset); }
        xtd::containers::Pair<ReadResult, size_t> readExactAt(xtd::containers::Span<uint8_t> buf, size_t offset) noexcept { return _device.readExact(buf, offset); }

        HandleType handle() const { return _device.handle(); }
        size_t offset() const { return _offset; }
        IOSeekableDevice& setOffset(size_t offset) { _offset = offset; return *this; }

        size_t size() const { 
            size_t size;
            xtd::platform::handleSize(handle(), size);
            return size;
        }
	};
}