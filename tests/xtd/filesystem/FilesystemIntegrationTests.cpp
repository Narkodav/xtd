#include "FilesystemTestUtils.h"

#include <map>
#include <numeric>
#include <set>

#include "xtd/io/FileDevice.h"

// Integration tests: Operations (createDirectory / removeDirectory), DirectoryIterator, PathView (join, normalize)
// and the FileDevice classes working together on a real directory tree.
//
// All the assumptions about the container / io API are isolated in the helpers at the top of this file:
//   - xtd::containers::Span<T>(T* ptr, size_t size) exists
//   - FileDevice::write / read / readExact return a pair that supports structured bindings
//   - the result enums have an `Ok` enumerator

namespace {
    using namespace xtd::filesystem;
    using namespace xtd::filesystem::testing;

    using Iter = xtd::filesystem::DirectoryIterator;

    // ----------------------------------------------------------------------------------------------------
    // Helpers
    // ----------------------------------------------------------------------------------------------------

    xtd::containers::Span<const uint8_t> asBytes(const std::string& s) {
        return xtd::containers::Span<const uint8_t>(reinterpret_cast<const uint8_t*>(s.data()), s.size());
    }

    // Writes `content` into `path` through OFileDevice
    bool writeFile(const stdfs::path& path, const std::string& content) {
        xtd::io::OFileDevice dev(view(path));
        if(!dev.isOpen()) return false;
        auto [res, written] = dev.write(asBytes(content));
        return res == xtd::io::OFileDevice::WriteResult::Ok && written == content.size();
    }

    // Reads the whole file through IFileDevice, std::nullopt-like semantics via the bool
    bool readFile(const stdfs::path& path, std::string& out) {
        xtd::io::IFileDevice dev(view(path));
        if(!dev.isOpen()) return false;
        const size_t n = dev.size();
        out.assign(n, '\0');
        if(n == 0) return true;
        auto [res, got] = dev.readExact(xtd::containers::Span<uint8_t>(reinterpret_cast<uint8_t*>(out.data()), n));
        return res == xtd::io::IFileDevice::ReadResult::Ok && got == n;
    }

    // xtd::filesystem::join into an owning string
    NativeString joinNative(const NativeString& l, const NativeString& r) {
        NativeString out(l.size() + r.size() + 1, CharType(0));
        const size_t n = xtd::filesystem::join(
            xtd::containers::Span<CharType>(out.data(), out.size()),
            xtd::filesystem::PathView(l.c_str()), xtd::filesystem::PathView(r.c_str()));
        out.resize(n);
        return out;
    }

    // PathView::normalize into an owning string
    NativeString normalizeNative(const NativeString& p) {
        NativeString out(p.size() + 1, CharType(0));
        const size_t n = xtd::filesystem::PathView(p.c_str()).normalize(
            xtd::containers::Span<CharType>(out.data(), out.size()));
        out.resize(n);
        return out;
    }

    std::string pattern(size_t size, unsigned seed) {
        std::string s(size, '\0');
        unsigned x = seed * 2654435761u + 1;
        for(auto& c : s) { x = x * 1664525u + 1013904223u; c = char(x >> 24); }
        return s;
    }

    void walk(const stdfs::path& dir, std::set<stdfs::path>& files, std::set<stdfs::path>& dirs) {
        for(const auto& name : listNames(dir)) {
            const stdfs::path p = dir / name;
            if(stdfs::is_directory(p)) { dirs.insert(p); walk(p, files, dirs); }
            else files.insert(p);
        }
    }

    class IntegrationTest : public TempDirTest {};

    // ----------------------------------------------------------------------------------------------------
    // Create directory -> write files -> enumerate -> read back
    // ----------------------------------------------------------------------------------------------------

    TEST_F(IntegrationTest, CreateDirectoryWriteFilesAndEnumerate) {
        const auto dir = root / "data";
        ASSERT_EQ(createDirectory(view(dir)), CreateDirectoryResult::Ok);

        std::set<NativeString> expected;
        for(int i = 0; i < 8; ++i) {
            const std::string name = "file_" + std::to_string(i) + ".bin";
            ASSERT_TRUE(writeFile(dir / name, "content " + std::to_string(i))) << name;
            expected.insert((dir / name).filename().native());
        }

        const auto names = listNames(dir);
        EXPECT_EQ(std::set<NativeString>(names.begin(), names.end()), expected);
        EXPECT_EQ(names.size(), expected.size());
    }

    TEST_F(IntegrationTest, EnumeratedFilesCanBeReadBackWithTheirContent) {
        const auto dir = root / "roundtrip";
        ASSERT_EQ(createDirectory(view(dir)), CreateDirectoryResult::Ok);

        std::map<NativeString, std::string> written;
        for(int i = 0; i < 20; ++i) {
            const stdfs::path p = dir / ("f" + std::to_string(i));
            const std::string content = pattern(size_t(i) * 37 + 1, unsigned(i));
            ASSERT_TRUE(writeFile(p, content));
            written[p.filename().native()] = content;
        }

        Iter it(view(dir));
        ASSERT_FALSE(it.isEnd());
        size_t verified = 0;
        while(!it.isEnd()) {
            const NativeString name(it.dereference());
            if(name != XTD_TEST_STR(".") && name != XTD_TEST_STR("..")) {
                const auto found = written.find(name);
                ASSERT_NE(found, written.end());
                std::string got;
                ASSERT_TRUE(readFile(dir / name, got));
                EXPECT_EQ(got, found->second);
                ++verified;
            }
            if(it.increment() != Iter::IncrementResult::Ok) break;
        }
        EXPECT_EQ(verified, written.size());
    }

    TEST_F(IntegrationTest, FilesWrittenByDeviceAreVisibleToStdFilesystem) {
        const auto dir = root / "visible";
        ASSERT_EQ(createDirectory(view(dir)), CreateDirectoryResult::Ok);
        const std::string content = "hello from xtd";
        ASSERT_TRUE(writeFile(dir / "hello.txt", content));
        EXPECT_TRUE(stdfs::is_regular_file(dir / "hello.txt"));
        EXPECT_EQ(stdfs::file_size(dir / "hello.txt"), content.size());
        EXPECT_EQ(slurp(dir / "hello.txt"), content);
    }

    TEST_F(IntegrationTest, FilesCreatedByStdFilesystemAreReadableByDevice) {
        touch(root / "external.txt", "made by fstream");
        std::string got;
        ASSERT_TRUE(readFile(root / "external.txt", got));
        EXPECT_EQ(got, "made by fstream");
    }

    TEST_F(IntegrationTest, EmptyFileIsListedAndHasZeroSize) {
        ASSERT_TRUE(writeFile(root / "empty.bin", ""));
        const auto names = listNames(root);
        ASSERT_EQ(names.size(), 1u);
        xtd::io::IFileDevice dev(view(root / "empty.bin"));
        ASSERT_TRUE(dev.isOpen());
        EXPECT_EQ(dev.size(), 0u);
    }

    TEST_F(IntegrationTest, LargeFileRoundTrip) {
        const auto dir = root / "large";
        ASSERT_EQ(createDirectory(view(dir)), CreateDirectoryResult::Ok);
        const std::string content = pattern(1 << 20, 7); // 1 MiB
        ASSERT_TRUE(writeFile(dir / "big.bin", content));
        std::string got;
        ASSERT_TRUE(readFile(dir / "big.bin", got));
        EXPECT_EQ(got.size(), content.size());
        EXPECT_TRUE(got == content);
    }

    TEST_F(IntegrationTest, RandomAccessWriteAndReadInsideADirectoryCreatedByXtd) {
        const auto dir = root / "random_access";
        ASSERT_EQ(createDirectory(view(dir)), CreateDirectoryResult::Ok);

        xtd::io::IOFileDevice dev(view(dir / "ra.bin"));
        ASSERT_TRUE(dev.isOpen());
        const std::string a = "AAAA", b = "BBBB", c = "CCCC";
        {
            auto [r, n] = dev.writeAt(asBytes(a), 0);
            ASSERT_EQ(r, xtd::io::IOFileDevice::WriteResult::Ok);
            ASSERT_EQ(n, a.size());
        }
        {
            auto [r, n] = dev.writeAt(asBytes(c), 8);
            ASSERT_EQ(r, xtd::io::IOFileDevice::WriteResult::Ok);
            ASSERT_EQ(n, c.size());
        }
        {
            auto [r, n] = dev.writeAt(asBytes(b), 4);
            ASSERT_EQ(r, xtd::io::IOFileDevice::WriteResult::Ok);
            ASSERT_EQ(n, b.size());
        }
        std::string got(12, '\0');
        auto [r, n] = dev.readExactAt(xtd::containers::Span<uint8_t>(reinterpret_cast<uint8_t*>(got.data()), got.size()), 0);
        ASSERT_EQ(r, xtd::io::IOFileDevice::ReadResult::Ok);
        ASSERT_EQ(n, got.size());
        EXPECT_EQ(got, "AAAABBBBCCCC");
        dev.close();
        EXPECT_EQ(slurp(dir / "ra.bin"), "AAAABBBBCCCC");
    }

    // ----------------------------------------------------------------------------------------------------
    // Directory trees
    // ----------------------------------------------------------------------------------------------------

    TEST_F(IntegrationTest, BuildTreeThenWalkItWithDirectoryIterator) {
        const auto a = root / "a";
        const auto b = a / "b";
        const auto c = root / "c";
        ASSERT_EQ(createDirectory(view(a)), CreateDirectoryResult::Ok);
        ASSERT_EQ(createDirectory(view(b)), CreateDirectoryResult::Ok);
        ASSERT_EQ(createDirectory(view(c)), CreateDirectoryResult::Ok);
        ASSERT_TRUE(writeFile(root / "top.txt", "top"));
        ASSERT_TRUE(writeFile(a / "in_a.txt", "a"));
        ASSERT_TRUE(writeFile(b / "in_b.txt", "b"));
        ASSERT_TRUE(writeFile(b / "in_b2.txt", "b2"));

        std::set<stdfs::path> files, dirs;
        walk(root, files, dirs);

        std::set<stdfs::path> expectedFiles, expectedDirs;
        for(const auto& e : stdfs::recursive_directory_iterator(root)) {
            (e.is_directory() ? expectedDirs : expectedFiles).insert(e.path());
        }
        EXPECT_EQ(files, expectedFiles);
        EXPECT_EQ(dirs, expectedDirs);
        EXPECT_EQ(files.size(), 4u);
        EXPECT_EQ(dirs.size(), 3u);
    }

    TEST_F(IntegrationTest, RemoveDirectoryOnlyWorksAfterContentIsGone) {
        const auto dir = root / "cleanup";
        ASSERT_EQ(createDirectory(view(dir)), CreateDirectoryResult::Ok);
        for(int i = 0; i < 5; ++i) ASSERT_TRUE(writeFile(dir / ("f" + std::to_string(i)), "x"));

        EXPECT_NE(removeDirectory(view(dir)), RemoveDirectoryResult::Ok);
        EXPECT_EQ(listNames(dir).size(), 5u); // nothing was lost

        // Delete the files that the iterator reports, collected first so the directory is not modified while it is
        // being iterated.
        for(const auto& name : listNames(dir)) ASSERT_TRUE(stdfs::remove(dir / name));
        EXPECT_TRUE(listNames(dir).empty());

        EXPECT_EQ(removeDirectory(view(dir)), RemoveDirectoryResult::Ok);
        EXPECT_FALSE(stdfs::exists(dir));
    }

    TEST_F(IntegrationTest, TearDownATreeBottomUpUsingTheIterator) {
        const auto a = root / "a";
        const auto b = a / "b";
        ASSERT_EQ(createDirectory(view(a)), CreateDirectoryResult::Ok);
        ASSERT_EQ(createDirectory(view(b)), CreateDirectoryResult::Ok);
        ASSERT_TRUE(writeFile(a / "f1", "1"));
        ASSERT_TRUE(writeFile(b / "f2", "2"));

        // Files first, then directories deepest first.
        std::set<stdfs::path> files, dirs;
        walk(a, files, dirs);
        for(const auto& f : files) ASSERT_TRUE(stdfs::remove(f));
        EXPECT_EQ(removeDirectory(view(b)), RemoveDirectoryResult::Ok);
        EXPECT_EQ(removeDirectory(view(a)), RemoveDirectoryResult::Ok);
        EXPECT_TRUE(stdfs::is_empty(root));
    }

    TEST_F(IntegrationTest, RecreatedDirectoryIsEmpty) {
        const auto dir = root / "again";
        ASSERT_EQ(createDirectory(view(dir)), CreateDirectoryResult::Ok);
        ASSERT_TRUE(writeFile(dir / "old.txt", "old"));
        ASSERT_TRUE(stdfs::remove(dir / "old.txt"));
        ASSERT_EQ(removeDirectory(view(dir)), RemoveDirectoryResult::Ok);
        ASSERT_EQ(createDirectory(view(dir)), CreateDirectoryResult::Ok);
        EXPECT_TRUE(listNames(dir).empty());
    }

    TEST_F(IntegrationTest, ManyFilesAcrossManyDirectories) {
        constexpr int Dirs = 10, FilesPerDir = 25;
        for(int d = 0; d < Dirs; ++d) {
            const auto dir = root / ("dir" + std::to_string(d));
            ASSERT_EQ(createDirectory(view(dir)), CreateDirectoryResult::Ok) << d;
            for(int f = 0; f < FilesPerDir; ++f) {
                ASSERT_TRUE(writeFile(dir / ("f" + std::to_string(f)), std::to_string(d * 1000 + f))) << d << "/" << f;
            }
        }
        size_t total = 0;
        for(const auto& dirName : listNames(root)) {
            const auto dir = root / dirName;
            const auto names = listNames(dir);
            EXPECT_EQ(names.size(), size_t(FilesPerDir)) << dir.string();
            total += names.size();
        }
        EXPECT_EQ(total, size_t(Dirs * FilesPerDir));
    }

    // ----------------------------------------------------------------------------------------------------
    // Path algorithms feeding the filesystem calls
    // ----------------------------------------------------------------------------------------------------

    TEST_F(IntegrationTest, JoinedPathCanBeUsedToCreateAndFill) {
        const NativeString base = root.native();
        const NativeString dirPath = joinNative(base, XTD_TEST_STR("joined_dir"));
        ASSERT_EQ(createDirectory(xtd::filesystem::PathView(dirPath.c_str())), CreateDirectoryResult::Ok);
        EXPECT_TRUE(stdfs::is_directory(root / "joined_dir"));

        const NativeString filePath = joinNative(dirPath, XTD_TEST_STR("file.txt"));
        ASSERT_TRUE(writeFile(stdfs::path(filePath), "via join"));
        EXPECT_EQ(slurp(root / "joined_dir" / "file.txt"), "via join");
    }

    TEST_F(IntegrationTest, NormalizedPathWithDotAndDotDotReachesTheRightFile) {
        ASSERT_EQ(createDirectory(view(root / "b")), CreateDirectoryResult::Ok);

        const NativeString messy = joinNative(root.native(), XTD_TEST_STR("a/../b/./file.txt"));
        const NativeString clean = normalizeNative(messy);
        EXPECT_EQ(stdfs::path(clean), root / "b" / "file.txt");

        ASSERT_TRUE(writeFile(stdfs::path(clean), "normalized"));
        EXPECT_EQ(slurp(root / "b" / "file.txt"), "normalized");
    }

    TEST_F(IntegrationTest, DirectoryIteratorOnNormalizedPath) {
        ASSERT_EQ(createDirectory(view(root / "x")), CreateDirectoryResult::Ok);
        ASSERT_TRUE(writeFile(root / "x" / "one", "1"));
        ASSERT_TRUE(writeFile(root / "x" / "two", "2"));

        const NativeString messy = joinNative(root.native(), XTD_TEST_STR("x/sub/../."));
        const NativeString clean = normalizeNative(messy);
        EXPECT_EQ(listNames(stdfs::path(clean)).size(), 2u);
    }

    TEST_F(IntegrationTest, PathViewPiecesMatchWhatTheIteratorReports) {
        ASSERT_EQ(createDirectory(view(root / "names")), CreateDirectoryResult::Ok);
        ASSERT_TRUE(writeFile(root / "names" / "archive.tar.gz", "z"));

        const NativeString full = joinNative((root / "names").native(), XTD_TEST_STR("archive.tar.gz"));
        const xtd::filesystem::PathView pv(full.c_str());
        EXPECT_EQ(NativeString(pv.name().data(), pv.name().size()), NativeString(XTD_TEST_STR("archive.tar.gz")));

        // the name the iterator reports is exactly the last component of the path we wrote to
        const auto names = listNames(root / "names");
        ASSERT_EQ(names.size(), 1u);
        EXPECT_EQ(names[0], NativeString(pv.name().data(), pv.name().size()));
    }

    TEST_F(IntegrationTest, JoinIteratorNameWithDirectoryGivesAnOpenablePath) {
        ASSERT_EQ(createDirectory(view(root / "d")), CreateDirectoryResult::Ok);
        ASSERT_TRUE(writeFile(root / "d" / "payload.bin", "payload"));

        Iter it(view(root / "d"));
        ASSERT_FALSE(it.isEnd());
        bool found = false;
        while(!it.isEnd()) {
            const NativeString name(it.dereference());
            if(name != XTD_TEST_STR(".") && name != XTD_TEST_STR("..")) {
                const NativeString full = joinNative((root / "d").native(), name);
                std::string got;
                ASSERT_TRUE(readFile(stdfs::path(full), got));
                EXPECT_EQ(got, "payload");
                found = true;
            }
            if(it.increment() != Iter::IncrementResult::Ok) break;
        }
        EXPECT_TRUE(found);
    }

    // ----------------------------------------------------------------------------------------------------
    // Unicode and unusual names across all three components
    // ----------------------------------------------------------------------------------------------------

    TEST_F(IntegrationTest, UnicodeDirectoryAndFileNamesRoundTrip) {
        stdfs::path dir = root;
        dir /= NativeString(XTD_TEST_STR("d\u00e9p\u00f4t_\u4e2d\u6587"));
        ASSERT_EQ(createDirectory(view(dir)), CreateDirectoryResult::Ok);

        stdfs::path file = dir;
        file /= NativeString(XTD_TEST_STR("\u00fcber_\u0434\u0430\u043d\u043d\u044b\u0435.txt"));
        ASSERT_TRUE(writeFile(file, "unicode"));

        const auto names = listNames(dir);
        ASSERT_EQ(names.size(), 1u);
        EXPECT_EQ(names[0], file.filename().native());

        std::string got;
        ASSERT_TRUE(readFile(dir / names[0], got));
        EXPECT_EQ(got, "unicode");

        ASSERT_TRUE(stdfs::remove(file));
        EXPECT_EQ(removeDirectory(view(dir)), RemoveDirectoryResult::Ok);
    }

    TEST_F(IntegrationTest, NamesWithSpacesAndLeadingDots) {
        const auto dir = root / "odd names";
        ASSERT_EQ(createDirectory(view(dir)), CreateDirectoryResult::Ok);
        ASSERT_TRUE(writeFile(dir / ".hidden file", "h"));
        ASSERT_TRUE(writeFile(dir / "two  spaces.txt", "s"));
        EXPECT_EQ(listNames(dir), expectedNames(dir));
        std::string got;
        ASSERT_TRUE(readFile(dir / ".hidden file", got));
        EXPECT_EQ(got, "h");
    }

    // ----------------------------------------------------------------------------------------------------
    // Resource handling
    // ----------------------------------------------------------------------------------------------------

    TEST_F(IntegrationTest, WritingTheSameFileTwiceThroughDifferentDevicesKeepsOneEntry) {
        const auto dir = root / "single";
        ASSERT_EQ(createDirectory(view(dir)), CreateDirectoryResult::Ok);
        ASSERT_TRUE(writeFile(dir / "f", "first"));
        ASSERT_TRUE(writeFile(dir / "f", "second"));
        EXPECT_EQ(listNames(dir).size(), 1u);
        std::string got;
        ASSERT_TRUE(readFile(dir / "f", got));
        EXPECT_EQ(got.compare(0, 6, "second"), 0); // OpenOrCreate does not necessarily truncate, so only the prefix is checked
    }

    TEST_F(IntegrationTest, DevicesAndIteratorCanBeOpenAtTheSameTime) {
        const auto dir = root / "concurrent";
        ASSERT_EQ(createDirectory(view(dir)), CreateDirectoryResult::Ok);
        ASSERT_TRUE(writeFile(dir / "a", "A"));
        ASSERT_TRUE(writeFile(dir / "b", "B"));

        Iter it(view(dir));
        xtd::io::IFileDevice a(view(dir / "a"));
        xtd::io::IFileDevice b(view(dir / "b"));
        ASSERT_FALSE(it.isEnd());
        ASSERT_TRUE(a.isOpen());
        ASSERT_TRUE(b.isOpen());
        EXPECT_EQ(a.size(), 1u);
        EXPECT_EQ(b.size(), 1u);
        EXPECT_EQ(listNames(dir).size(), 2u); // a second iterator on the same directory
    }

    TEST_F(IntegrationTest, ClosedDeviceReleasesTheFileForRemoval) {
        const auto dir = root / "release";
        ASSERT_EQ(createDirectory(view(dir)), CreateDirectoryResult::Ok);
        {
            xtd::io::OFileDevice dev(view(dir / "f"));
            ASSERT_TRUE(dev.isOpen());
            auto [r, n] = dev.write(asBytes("data"));
            ASSERT_EQ(r, xtd::io::OFileDevice::WriteResult::Ok);
            ASSERT_EQ(n, 4u);
            EXPECT_EQ(dev.close(), xtd::io::OFileDevice::CloseHandleResult::Ok);
            EXPECT_FALSE(dev.isOpen());
        }
        EXPECT_TRUE(stdfs::remove(dir / "f"));
        EXPECT_EQ(removeDirectory(view(dir)), RemoveDirectoryResult::Ok);
    }

    TEST_F(IntegrationTest, DirectoryCannotBeOpenedAsAFileAndFileCannotBeIterated) {
        const auto dir = root / "kind_mismatch_dir";
        const auto file = root / "kind_mismatch_file";
        ASSERT_EQ(createDirectory(view(dir)), CreateDirectoryResult::Ok);
        ASSERT_TRUE(writeFile(file, "f"));

        Iter it;
        const auto openRes = it.open(view(file));
        EXPECT_NE(openRes, Iter::CreateResult::Ok);
        EXPECT_NE(openRes, Iter::CreateResult::EndOfDirectory); // a file is an error, not an empty directory
        EXPECT_NE(removeDirectory(view(file)), RemoveDirectoryResult::Ok);
        EXPECT_NE(createDirectory(view(file)), CreateDirectoryResult::Ok);

        // Opening a directory for writing as a file is refused by the OS (POSIX: EISDIR, Windows: access denied).
        xtd::io::OFileDevice dev(view(dir));
        EXPECT_FALSE(dev.isOpen());
    }

    TEST_F(IntegrationTest, FullLifecycleScenario) {
        // create project layout -> populate -> enumerate -> verify -> destroy
        const auto project = root / "project";
        const auto src = project / "src";
        const auto build = project / "build";
        ASSERT_EQ(createDirectory(view(project)), CreateDirectoryResult::Ok);
        ASSERT_EQ(createDirectory(view(src)), CreateDirectoryResult::Ok);
        ASSERT_EQ(createDirectory(view(build)), CreateDirectoryResult::Ok);

        const std::map<std::string, std::string> sources = {
            {"main.cpp", "int main() { return 0; }"},
            {"util.h", "#pragma once"},
            {"util.cpp", "#include \"util.h\""},
        };
        for(const auto& [name, text] : sources) ASSERT_TRUE(writeFile(src / name, text));

        const auto srcNames = listNames(src);
        ASSERT_EQ(srcNames.size(), sources.size());
        for(const auto& n : srcNames) {
            std::string got;
            ASSERT_TRUE(readFile(src / n, got));
            EXPECT_EQ(got, sources.at(stdfs::path(n).string()));
        }

        // "Build": produce one output per source
        for(const auto& n : srcNames) {
            std::string in;
            ASSERT_TRUE(readFile(src / n, in));
            ASSERT_TRUE(writeFile(build / (stdfs::path(n).stem().string() + std::to_string(in.size()) + ".o"), in));
        }
        EXPECT_EQ(listNames(build).size(), sources.size());

        // Tear down
        std::set<stdfs::path> files, dirs;
        walk(project, files, dirs);
        EXPECT_EQ(files.size(), sources.size() * 2);
        for(const auto& f : files) ASSERT_TRUE(stdfs::remove(f));
        EXPECT_EQ(removeDirectory(view(src)), RemoveDirectoryResult::Ok);
        EXPECT_EQ(removeDirectory(view(build)), RemoveDirectoryResult::Ok);
        EXPECT_EQ(removeDirectory(view(project)), RemoveDirectoryResult::Ok);
        EXPECT_TRUE(stdfs::is_empty(root));
    }

} // namespace