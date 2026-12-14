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
    };

    template<typename IOD>
    concept IODeviceT = ODeviceT<IOD> && IDeviceT<IOD>;


	// A wrapper around the platform read and write methods, very cheap to construct
    // Caches the handle, so if the handle can be overridden - reconstruct
	class IODevice {
    public:
        using WriteResult = xtd::platform::WriteResult;
        using ReadResult = xtd::platform::ReadResult;

	private:
		xtd::platform::HandleType _handle;

	public:
		explicit IODevice(xtd::platform::HandleType handle) noexcept : _handle(handle) {}
		
        IODevice(IODevice&&) noexcept = default;
        IODevice& operator=(IODevice&&) noexcept = default;
        IODevice(const IODevice&) noexcept = delete;
        IODevice& operator=(const IODevice&) noexcept = delete;

        xtd::containers::Pair<WriteResult, size_t> write(xtd::containers::Span<uint8_t> buf) noexcept {
            size_t writtenBytes = 0;
            WriteResult res;
            size_t w;
            do {
                res = xtd::platform::write(_handle, buf.data(), buf.size(), w);
                writtenBytes += w;
            } while(writtenBytes < buf.size() && res == WriteResult::Ok);
            return {res, writtenBytes};
        }

        xtd::containers::Pair<ReadResult, size_t> read(xtd::containers::Span<uint8_t> buf) noexcept {
            size_t readBytes = 0;
            ReadResult res;
            size_t r;
            do {
                res = xtd::platform::read(_handle, buf.data(), buf.size(), r);
                readBytes += r;
            } while(readBytes < buf.size() && res == ReadResult::Ok);
            return {res, readBytes};
        }
	};

    class IDevice {
    public:
        using ReadResult = IODevice::ReadResult;
	private:
		IODevice _device;
	public:
		explicit IDevice(xtd::platform::HandleType handle) noexcept : _device(handle) {}
		
        IDevice(IDevice&&) noexcept = default;
        IDevice& operator=(IDevice&&) noexcept = default;
        IDevice(const IDevice&) noexcept = delete;
        IDevice& operator=(const IDevice&) noexcept = delete;

        xtd::containers::Pair<ReadResult, size_t> read(xtd::containers::Span<uint8_t> buf) noexcept { return _device.read(buf); }

        static auto standardIn() noexcept { return IDevice(xtd::platform::getInputHandle()); }
	};

    class ODevice {
    public:
        using WriteResult = IODevice::WriteResult;
	private:
		IODevice _device;
	public:
		explicit ODevice(xtd::platform::HandleType handle) noexcept : _device(handle) {}
		
        ODevice(ODevice&&) noexcept = default;
        ODevice& operator=(ODevice&&) noexcept = default;
        ODevice(const ODevice&) noexcept = delete;
        ODevice& operator=(const ODevice&) noexcept = delete;

        xtd::containers::Pair<WriteResult, size_t> write(xtd::containers::Span<uint8_t> buf) noexcept { return _device.write(buf); }

        static auto standardOut() noexcept { return ODevice(xtd::platform::getOutputHandle()); }
        static auto standardErr() noexcept { return ODevice(xtd::platform::getErrorHandle()); }
	};

    class ConsoleOutDevice {
    public:
        using WriteResult = ODevice::WriteResult;
	private:
		ODevice _device;
	public:
		ConsoleOutDevice() noexcept : _device(ODevice::standardOut()) {}
		
        ConsoleOutDevice(ConsoleOutDevice&&) noexcept = default;
        ConsoleOutDevice& operator=(ConsoleOutDevice&&) noexcept = default;
        ConsoleOutDevice(const ConsoleOutDevice&) noexcept = delete;
        ConsoleOutDevice& operator=(const ConsoleOutDevice&) noexcept = delete;

        xtd::containers::Pair<WriteResult, size_t> write(xtd::containers::Span<uint8_t> buf) noexcept { return _device.write(buf); }
    };

    class ConsoleErrorDevice {
    public:
        using WriteResult = ODevice::WriteResult;
	private:
		ODevice _device;
	public:
		ConsoleErrorDevice() noexcept : _device(ODevice::standardErr()) {}
		
        ConsoleErrorDevice(ConsoleErrorDevice&&) noexcept = default;
        ConsoleErrorDevice& operator=(ConsoleErrorDevice&&) noexcept = default;
        ConsoleErrorDevice(const ConsoleErrorDevice&) noexcept = delete;
        ConsoleErrorDevice& operator=(const ConsoleErrorDevice&) noexcept = delete;

        xtd::containers::Pair<WriteResult, size_t> write(xtd::containers::Span<uint8_t> buf) noexcept { return _device.write(buf); }
    };

    class ConsoleInDevice {
    public:
        using ReadResult = IDevice::ReadResult;
	private:
		IDevice _device;
	public:
		ConsoleInDevice() noexcept : _device(IDevice::standardIn()) {}
		
        ConsoleInDevice(ConsoleInDevice&&) noexcept = default;
        ConsoleInDevice& operator=(ConsoleInDevice&&) noexcept = default;
        ConsoleInDevice(const ConsoleInDevice&) noexcept = delete;
        ConsoleInDevice& operator=(const ConsoleInDevice&) noexcept = delete;

        xtd::containers::Pair<ReadResult, size_t> read(xtd::containers::Span<uint8_t> buf) noexcept { return _device.read(buf); }
    };
}