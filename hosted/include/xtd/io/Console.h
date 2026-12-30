#pragma once
#include "xtd/StdHeaders.h"

#include "xtd/io/ConsoleDevice.h"
#include "xtd/utility/UTFUtils.h"
#include "xtd/utility/Format.h"

namespace xtd::io {

    // The complete console implementation
	class Console {
    public:
        using WriteResult = xtd::platform::WriteResult;
        using ReadResult = xtd::platform::ReadResult;

	private:
		xtd::io::ConsoleDevice _console;

        Console() noexcept = default;

	public:
		~Console() noexcept = default;
        Console(Console&&) noexcept = delete;
        Console& operator=(Console&&) noexcept = delete;
        Console(const Console&) noexcept = delete;
        Console& operator=(const Console&) noexcept = delete;

        static Console& getInstance() {
            static Console console;
            return console;
        }

        xtd::containers::Pair<ReadResult, size_t> read(xtd::containers::Span<uint8_t> buff) noexcept { return _console.read(buff); }
        xtd::containers::Pair<ReadResult, size_t> readExact(xtd::containers::Span<uint8_t> buff) noexcept { return _console.readExact(buff); }
		xtd::containers::Pair<WriteResult, size_t> write(xtd::containers::Span<const uint8_t> data) noexcept { return _console.write(data); }
		xtd::containers::Pair<WriteResult, size_t> error(xtd::containers::Span<const uint8_t> data) noexcept { return _console.error(data); }
		xtd::containers::Pair<WriteResult, size_t> flush() noexcept { return _console.flush(); }

        // template<xtd::utility::CharDeductibleStringLike Str, typename... Args>
        // requires(xtd::utility::UTF8Char<xtd::utility::CharTypeOfT<Str>>)
        // xtd::containers::Pair<WriteResult, size_t> write(const Str& str) noexcept { 
        //     return _console.write(xtd::containers::Span<uint8_t>(str)); 
        // }
	};

    inline Console& console = Console::getInstance();
}

