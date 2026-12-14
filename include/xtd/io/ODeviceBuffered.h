#pragma once
#include "xtd/StdHeaders.h"

#include "xtd/containers/Span.h"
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
        ODeviceBuffered(const ODeviceBuffered&) noexcept = delete;
        ODeviceBuffered& operator=(const ODeviceBuffered&) noexcept = delete;

		// returns WriteResult::Ok on success and size_t is 0 unless a flush occurred
		// if res != WriteResult::Ok returns successfully written bytes, which match the bytes consumed from data exactly
		xtd::containers::Pair<WriteResult, size_t> write(xtd::containers::Span<uint8_t> data) noexcept {
			auto left = buffer.size() - commited;
			size_t written = 0;
			while(data.size() > left) {
				xtd::utility::memcpy(data.begin().data(), data.begin().data() + left, buffer.data() + commited);
				data = data.right(left);
				commited += buffer.size();
				left -= buffer.size();
				auto [res, bytes] = flush();
				written += bytes;
				commited -= bytes;
				left += bytes;
				if(res != WriteResult::Ok) return {res, written};
			}
			xtd::utility::memcpy(data.begin().data(), data.end().data(), buffer.data() + commited);
			commited += data.size();
			return {WriteResult::Ok, written};
		}

		xtd::containers::Pair<WriteResult, size_t> flush() noexcept {
			return _out.write(xtd::containers::Span<uint8_t>(buffer.data(), commited));
		}
	};
}

