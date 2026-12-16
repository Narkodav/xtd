#pragma once
#include "xtd/StdHeaders.h"

#include "xtd/containers/Span.h"
#include "xtd/containers/Array.h"
#include "xtd/platform/Utilities.h"
#include "xtd/utility/Functions.h"
#include "xtd/io/IODevice.h"

namespace xtd::io {

	// Buffered wrapper for out devices
	template<ODeviceT OD, size_t _bufferSize = 1024 * 2> // 2 KiB
	class ODeviceBuffered {
	public:
		using ODeviceType = OD;
		using WriteResult = typename ODeviceType::WriteResult;
		using HandleType = xtd::platform::HandleType;

	private:
		ODeviceType _out;
		xtd::containers::Array<uint8_t, _bufferSize> buffer;
		size_t commited = 0;

	public:
		ODeviceBuffered() noexcept = default;
		explicit ODeviceBuffered(ODeviceType&& device) noexcept : _out(device) {};
		~ODeviceBuffered() noexcept { flush(); };

        ODeviceBuffered(ODeviceBuffered&&) noexcept = default;
        ODeviceBuffered& operator=(ODeviceBuffered&&) noexcept = default;
        ODeviceBuffered(const ODeviceBuffered&) noexcept = default;
        ODeviceBuffered& operator=(const ODeviceBuffered&) noexcept = default;

		// returns WriteResult::Ok on success and size_t is 0 unless a flush occurred
		// if res != WriteResult::Ok returns successfully flushed bytes
		xtd::containers::Pair<WriteResult, size_t> write(xtd::containers::Span<const uint8_t> data) noexcept {
			auto remaining = buffer.size() - commited;
			size_t written = 0;
			while(data.size() > remaining) {
				xtd::utility::memcpy(data.begin(), data.begin() + remaining, buffer.begin() + commited);
				data = data.right(remaining);
				commited += remaining;
				remaining = 0;
				auto [res, bytes] = flush();
				written += bytes;
				remaining += bytes;
				commited -= bytes;
				if(res != WriteResult::Ok) return {res, written};
			}
			xtd::utility::memcpy(data.begin(), data.end(), buffer.begin() + commited);
			commited += data.size();
			return {WriteResult::Ok, written};
		}

		xtd::containers::Pair<WriteResult, size_t> flush() noexcept {
			auto res = _out.write(xtd::containers::Span<const uint8_t>(buffer.begin(), commited));
			commited = 0;
			return res;
		}

		HandleType handle() const { return _out.handle(); }
	};
}

