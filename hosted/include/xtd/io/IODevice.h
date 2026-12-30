#pragma once
#include "xtd/StdHeaders.h"
#include "xtd/containers/Span.h"
#include "xtd/platform/Utilities.h"

namespace xtd::io {
    template<typename OD>
    concept ODeviceT = requires(OD d, xtd::containers::Span<const uint8_t> buf) {
        typename OD::WriteResult;
        { d.write(buf) } -> std::same_as<xtd::containers::Pair<typename OD::WriteResult, size_t>>;
    };
    template<typename ID>
    concept IDeviceT = requires(ID d, xtd::containers::Span<uint8_t> buf) {
        typename ID::ReadResult;
        { d.read(buf) } -> std::same_as<xtd::containers::Pair<typename ID::ReadResult, size_t>>;
        { d.readExact(buf) } -> std::same_as<xtd::containers::Pair<typename ID::ReadResult, size_t>>;
    };

    template<typename IOD>
    concept IODeviceT = ODeviceT<IOD> && IDeviceT<IOD>;

	// A wrapper around the platform read and write methods, very cheap to construct
    // Caches the handle, so if the handle can be overridden - reconstruct
	class IODevice {
    public:
        using WriteResult = xtd::platform::WriteResult;
        using ReadResult = xtd::platform::ReadResult;
        using HandleType = xtd::platform::HandleType;

	private:
		xtd::platform::HandleType _handle;

	public:
		explicit IODevice(xtd::platform::HandleType handle) noexcept : _handle(handle) {}
		
        IODevice(IODevice&&) noexcept = default;
        IODevice& operator=(IODevice&&) noexcept = default;
        IODevice(const IODevice&) noexcept = default;
        IODevice& operator=(const IODevice&) noexcept = default;

        xtd::containers::Pair<WriteResult, size_t> write(xtd::containers::Span<const uint8_t> buf) noexcept {
            size_t writtenBytes = 0;
            WriteResult res = WriteResult::Ok;
            size_t w;
            while(!buf.empty() && res == WriteResult::Ok) {
                res = xtd::platform::write(_handle, buf.data(), buf.size(), w);
                writtenBytes += w;
                buf = buf.right(w);
            }
            return {res, writtenBytes};
        }

        xtd::containers::Pair<ReadResult, size_t> read(xtd::containers::Span<uint8_t> buf) noexcept {
            size_t readBytes = 0;
            ReadResult res = xtd::platform::read(_handle, buf.data(), buf.size(), readBytes);
            return {res, readBytes};
        }

        xtd::containers::Pair<ReadResult, size_t> readExact(xtd::containers::Span<uint8_t> buf) noexcept {
            size_t readBytes = 0, r = 0;
            ReadResult res = ReadResult::Ok;
            while(!buf.empty() && res == ReadResult::Ok) {
                xtd::containers::tie(res, r) = read(buf);
                readBytes += r;
                buf = buf.right(r);
            }
            return {res, readBytes};
        }

        HandleType handle() const { return _handle; }
	};

    class IDevice {
    public:
        using ReadResult = IODevice::ReadResult;
        using HandleType = xtd::platform::HandleType;

	private:
		IODevice _device;
	public:
		explicit IDevice(xtd::platform::HandleType handle) noexcept : _device(handle) {}
		
        IDevice(IDevice&&) noexcept = default;
        IDevice& operator=(IDevice&&) noexcept = default;
        IDevice(const IDevice&) noexcept = default;
        IDevice& operator=(const IDevice&) noexcept = default;

        xtd::containers::Pair<ReadResult, size_t> read(xtd::containers::Span<uint8_t> buf) noexcept { return _device.read(buf); }
        xtd::containers::Pair<ReadResult, size_t> readExact(xtd::containers::Span<uint8_t> buf) noexcept { return _device.readExact(buf); }

        static auto standardIn() noexcept { return IDevice(xtd::platform::getInputHandle()); }
        HandleType handle() const { return _device.handle(); }
	};

    class ODevice {
    public:
        using WriteResult = IODevice::WriteResult;
        using HandleType = xtd::platform::HandleType;

	private:
		IODevice _device;
	public:
		explicit ODevice(xtd::platform::HandleType handle) noexcept : _device(handle) {}
		
        ODevice(ODevice&&) noexcept = default;
        ODevice& operator=(ODevice&&) noexcept = default;
        ODevice(const ODevice&) noexcept = default;
        ODevice& operator=(const ODevice&) noexcept = default;

        xtd::containers::Pair<WriteResult, size_t> write(xtd::containers::Span<const uint8_t> buf) noexcept { return _device.write(buf); }

        static auto standardOut() noexcept { return ODevice(xtd::platform::getOutputHandle()); }
        static auto standardErr() noexcept { return ODevice(xtd::platform::getErrorHandle()); }
        HandleType handle() const { return _device.handle(); }
	};

    class StandardOutDevice {
    public:
        using WriteResult = ODevice::WriteResult;
        using HandleType = xtd::platform::HandleType;

	private:
		ODevice _device;
	public:
		StandardOutDevice() noexcept : _device(ODevice::standardOut()) {}
		
        StandardOutDevice(StandardOutDevice&&) noexcept = default;
        StandardOutDevice& operator=(StandardOutDevice&&) noexcept = default;
        StandardOutDevice(const StandardOutDevice&) noexcept = default;
        StandardOutDevice& operator=(const StandardOutDevice&) noexcept = default;

        xtd::containers::Pair<WriteResult, size_t> write(xtd::containers::Span<const uint8_t> buf) noexcept { return _device.write(buf); }
        HandleType handle() const { return _device.handle(); }
    };

    class StandardErrorDevice {
    public:
        using WriteResult = ODevice::WriteResult;
        using HandleType = xtd::platform::HandleType;

	private:
		ODevice _device;
	public:
		StandardErrorDevice() noexcept : _device(ODevice::standardErr()) {}
		
        StandardErrorDevice(StandardErrorDevice&&) noexcept = default;
        StandardErrorDevice& operator=(StandardErrorDevice&&) noexcept = default;
        StandardErrorDevice(const StandardErrorDevice&) noexcept = default;
        StandardErrorDevice& operator=(const StandardErrorDevice&) noexcept = default;

        xtd::containers::Pair<WriteResult, size_t> write(xtd::containers::Span<const uint8_t> buf) noexcept { return _device.write(buf); }
        HandleType handle() const { return _device.handle(); }
    };

    class StandardInDevice {
    public:
        using ReadResult = IDevice::ReadResult;
        using HandleType = xtd::platform::HandleType;

	private:
		IDevice _device;
	public:
		StandardInDevice() noexcept : _device(IDevice::standardIn()) {}
		
        StandardInDevice(StandardInDevice&&) noexcept = default;
        StandardInDevice& operator=(StandardInDevice&&) noexcept = default;
        StandardInDevice(const StandardInDevice&) noexcept = default;
        StandardInDevice& operator=(const StandardInDevice&) noexcept = default;

        xtd::containers::Pair<ReadResult, size_t> read(xtd::containers::Span<uint8_t> buf) noexcept { return _device.read(buf); }
        xtd::containers::Pair<ReadResult, size_t> readExact(xtd::containers::Span<uint8_t> buf) noexcept { return _device.readExact(buf); }
        HandleType handle() const { return _device.handle(); }
    };
}