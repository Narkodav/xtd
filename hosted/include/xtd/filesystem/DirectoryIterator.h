#pragma once
#include "xtd/StdHeaders.h"
#include "xtd/allocators/Traits.h"
#include "xtd/debug/Checks.h"
#include "xtd/utility/Functions.h"
#include "xtd/utility/Traits.h"
#include "xtd/allocators/DefaultAllocators.h"

#include "xtd/filesystem/PathView.h"
#include "xtd/platform/Utilities.h"

namespace xtd::filesystem {

    class DirectoryIterator {
    public:
        using CreateResult = xtd::platform::OpenDirectoryIteratorResult;
        using CloseResult = xtd::platform::CloseDirectoryIteratorResult;
        using IncrementResult = xtd::platform::IterateDirectoryResult;
        using CharType = typename xtd::filesystem::PathView::CharType;

    private:
        xtd::platform::DirectoryIterator it = xtd::platform::directoryEndIterator();
    public:
        DirectoryIterator() = default;
        ~DirectoryIterator() { close(); }

        DirectoryIterator(xtd::filesystem::PathView path) { open(path); }
        template<xtd::allocators::AllocatorT A>
        DirectoryIterator(xtd::filesystem::PathView path, A&& a) { open(path, std::forward<A>(a)); }

        DirectoryIterator(DirectoryIterator&& other) : it(std::exchange(other.it, xtd::platform::directoryEndIterator())) {}
        DirectoryIterator& operator=(DirectoryIterator&& other) {
            if(&other == this) return *this;
            close();
            it = std::exchange(other.it, xtd::platform::directoryEndIterator());
            return *this;
        }

        DirectoryIterator(const DirectoryIterator&) = delete;
        DirectoryIterator& operator=(const DirectoryIterator&) = delete;

        CreateResult open(xtd::filesystem::PathView path) noexcept {
            return open(path, xtd::allocators::AllocatorDefault());
        }

        template<xtd::allocators::AllocatorT A>
        CreateResult open(xtd::filesystem::PathView path, A&& a) noexcept {
            close();
            if(path.size() + 3 <= 1024) {
                xtd::containers::Array<CharType, 1024> buff;
                return openImpl(path, buff.data());
            } else {
                auto capacity = path.size() + 3;
                auto* buff = a.template allocate<CharType>(capacity, alignof(CharType));
                auto result = openImpl(path, buff);
                a.template deallocate<CharType>(buff, capacity, alignof(CharType));
                return result;
            }
        }

        CloseResult close() noexcept {
            if(isEnd()) return CloseResult::Ok;
            return xtd::platform::closeDirectoryIterator(it);
        }

        IncrementResult increment() noexcept {
            auto res = xtd::platform::iterateDirectory(it);
            if(res != IncrementResult::Ok) xtd::platform::closeDirectoryIterator(it);
            return res;
        }

        const CharType* dereference() const noexcept { return xtd::platform::iteratorEntryName(it); }
        bool isEnd() const noexcept { return xtd::platform::directoryIteratorIsEnd(it); }

        xtd::filesystem::PathView operator*() const noexcept { return xtd::filesystem::PathView(dereference()); }

    private:
        CreateResult openImpl(xtd::filesystem::PathView path, CharType* buff) noexcept {
            size_t size = 0;
            xtd::utility::memcpy(path.begin(), path.end(), buff);
            size += path.size();
#ifdef XTD_PLATFORM_WINDOWS
            if(!path.isDir()) buff[size++] = xtd::platform::getNativeDirSeparator();
            buff[size++] = '*';
#endif
            buff[size++] = 0;
            return xtd::platform::openDirectoryIterator(buff, it);
        }
    };
}
