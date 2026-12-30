#pragma once
// Shared helpers for the filesystem tests (Operations, DirectoryIterator, integration).
//
// std::filesystem is used here as an independent oracle: it sets up and verifies on-disk state so that the xtd
// code under test is never used to verify itself.

#include <gtest/gtest.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <string>
#include <system_error>
#include <vector>

#include "xtd/filesystem/DirectoryIterator.h"
#include "xtd/filesystem/Operations.h"
#include "xtd/filesystem/PathView.h"

#if defined(XTD_PLATFORM_WINDOWS)
    #define XTD_TEST_STR(s) L##s
#else
    #define XTD_TEST_STR(s) s
#endif

namespace xtd::filesystem::testing {

    namespace stdfs = std::filesystem;

    using CharType = xtd::filesystem::PathView::CharType;
    using NativeString = std::basic_string<CharType>;

    // The std::filesystem::path must outlive the returned view (it points at the path's internal buffer, which is
    // null terminated, the platform functions rely on that).
    inline xtd::filesystem::PathView view(const stdfs::path& p) { return xtd::filesystem::PathView(p.c_str()); }

    // Names of all entries in `dir` according to std::filesystem (never contains "." and ".."), sorted
    inline std::vector<NativeString> expectedNames(const stdfs::path& dir) {
        std::vector<NativeString> out;
        for(const auto& e : stdfs::directory_iterator(dir)) out.push_back(e.path().filename().native());
        std::sort(out.begin(), out.end());
        return out;
    }

    // Names of all entries in `dir` according to xtd::filesystem::DirectoryIterator, sorted.
    // "." and ".." are filtered out unless includeDots is set.
    inline std::vector<NativeString> listNames(const stdfs::path& dir, bool includeDots = false) {
        std::vector<NativeString> out;
        xtd::filesystem::DirectoryIterator it;
        const auto res = it.open(view(dir));
        // EndOfDirectory is not an error: it is what open returns for a directory with nothing to enumerate
        // (empty, or containing only "." and ".."). The iterator is already at end in that case.
        if(res == xtd::filesystem::DirectoryIterator::CreateResult::EndOfDirectory) return out;
        if(res != xtd::filesystem::DirectoryIterator::CreateResult::Ok) {
            ADD_FAILURE() << "DirectoryIterator::open failed for " << dir.string();
            return out;
        }
        while(!it.isEnd()) {
            NativeString name(it.dereference());
            if(includeDots || (name != XTD_TEST_STR(".") && name != XTD_TEST_STR(".."))) out.push_back(std::move(name));
            if(it.increment() != xtd::filesystem::DirectoryIterator::IncrementResult::Ok) break;
        }
        std::sort(out.begin(), out.end());
        return out;
    }

    // Creates a unique directory under the system temp directory for every test and removes it afterwards
    class TempDirTest : public ::testing::Test {
    protected:
        stdfs::path root;

        void SetUp() override {
            static std::atomic<unsigned> counter{0};
            const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
            root = stdfs::temp_directory_path() /
                   ("xtd_fs_test_" + std::to_string(stamp) + "_" + std::to_string(counter.fetch_add(1)));
            std::error_code ec;
            stdfs::create_directories(root, ec);
            ASSERT_FALSE(ec) << "Could not create the temp directory " << root.string() << ": " << ec.message();
        }

        void TearDown() override {
            std::error_code ec;
            stdfs::remove_all(root, ec);
        }

        // Creates a file with the given content using std::fstream
        static void touch(const stdfs::path& p, const std::string& content = "") {
            std::ofstream f(p, std::ios::binary | std::ios::trunc);
            ASSERT_TRUE(f.is_open()) << p.string();
            f << content;
        }

        static std::string slurp(const stdfs::path& p) {
            std::ifstream f(p, std::ios::binary);
            return std::string(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
        }
    };

} // namespace xtd::filesystem::testing