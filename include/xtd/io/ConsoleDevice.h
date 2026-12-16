#pragma once
#include "xtd/StdHeaders.h"

#include "xtd/containers/Span.h"
#include "xtd/containers/PackedRecordBuffer.h"
#include "xtd/debug/Checks.h"
#include "xtd/platform/Utilities.h"
#include "xtd/utility/Functions.h"
#include "xtd/threading/Mutex.h"
#include "xtd/io/ODeviceBuffered.h"
#include "xtd/io/IODevice.h"

namespace xtd::io {

	// Buffered thread safe wrapper for Console
	class ConsoleDevice {
    public:
        using WriteResult = xtd::platform::WriteResult;
        using ReadResult = xtd::platform::ReadResult;

	private:
		xtd::io::ODeviceBuffered<StandardOutDevice> _out;
		xtd::io::StandardErrorDevice _err;
		xtd::io::StandardInDevice _in;
		xtd::threading::Mutex mutex;

	public:
		ConsoleDevice() noexcept = default;
		~ConsoleDevice() noexcept {
			auto lock = mutex.getLock();
			_out.flush();
		}
        ConsoleDevice(ConsoleDevice&&) noexcept = delete;
        ConsoleDevice& operator=(ConsoleDevice&&) noexcept = delete;
        ConsoleDevice(const ConsoleDevice&) noexcept = delete;
        ConsoleDevice& operator=(const ConsoleDevice&) noexcept = delete;

		xtd::containers::Pair<WriteResult, size_t> write(xtd::containers::Span<const uint8_t> data) noexcept {
			auto lock = mutex.getLock();
			return _out.write(data);
		}

		xtd::containers::Pair<WriteResult, size_t> error(xtd::containers::Span<const uint8_t> data) noexcept {
			auto lock = mutex.getLock();
			auto [res, bytes] = _out.flush();
			//if(res != WriteResult::Ok) return {res, bytes};
			auto [resErr, bytesErr] = _err.write(data);
			return {resErr, bytes + bytesErr };
		}

		xtd::containers::Pair<WriteResult, size_t> flush() noexcept {
			auto lock = mutex.getLock();
			return _out.flush();
		}

		xtd::containers::Pair<ReadResult, size_t> read(xtd::containers::Span<uint8_t> buff) noexcept {
			auto lock = mutex.getLock();
			return _in.read(buff);
		}
		xtd::containers::Pair<ReadResult, size_t> readExact(xtd::containers::Span<uint8_t> buff) noexcept {
			auto lock = mutex.getLock();
			return _in.readExact(buff);
		}
	};
}

