#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <random>
#include <vector>
#include <utility>

#include "xtd/io/FileDevice.h"   // the header under test

namespace fs = std::filesystem;
using namespace xtd::io;
using xtd::containers::Span;

namespace {

using NativeView = xtd::containers::StringViewBase<xtd::platform::NativeCharType>;

// fs::path::value_type is wchar_t on Windows and char on POSIX, matching NativeCharType.
NativeView nv(const fs::path& p) {
    const auto& s = p.native();
    return NativeView(s.c_str(), s.size());   // null-terminated: openHandle uses .data()
}

// Deterministic content so a wrong offset shows up as wrong data, not just wrong length.
std::vector<uint8_t> pattern(size_t n, uint8_t seed = 0) {
    std::vector<uint8_t> v(n);
    for (size_t i = 0; i < n; ++i) v[i] = static_cast<uint8_t>((i * 31 + seed) & 0xFF);
    return v;
}

Span<const uint8_t> cspan(const std::vector<uint8_t>& v) { return Span<const uint8_t>(v.data(), v.size()); }
Span<uint8_t>       mspan(std::vector<uint8_t>& v)       { return Span<uint8_t>(v.data(), v.size()); }

// Verification goes through std::filesystem/iostreams, not through the code under test.
std::vector<uint8_t> slurp(const fs::path& p) {
    std::ifstream f(p, std::ios::binary);
    return {std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>()};
}

void spit(const fs::path& p, const std::vector<uint8_t>& v) {
    std::ofstream f(p, std::ios::binary | std::ios::trunc);
    f.write(reinterpret_cast<const char*>(v.data()), static_cast<std::streamsize>(v.size()));
}

} // namespace

class FileDeviceTest : public ::testing::Test {
protected:
    fs::path dir;

    void SetUp() override {
        std::random_device rd;
        dir = fs::temp_directory_path() /
              ("xtd_fd_" + std::to_string(rd()) + "_" + std::to_string(rd()));
        fs::create_directory(dir);
    }

    void TearDown() override {
        std::error_code ec;                 // never throw from TearDown
        fs::remove_all(dir, ec);
    }

    fs::path path(const char* name) const { return dir / name; }
};

// ---------------------------------------------------------------- compile-time

static_assert(requires(IFileDevice d, Span<uint8_t> b) { d.read(b); }, "read-only device must expose read");
static_assert(requires(OFileDevice d, Span<const uint8_t> b) { d.write(b); }, "write-only device must expose write");
static_assert(requires(IOFileDevice d, Span<uint8_t> r, Span<const uint8_t> w) {
    d.read(r); d.write(w);
});

// ---------------------------------------------------------------- open modes

TEST_F(FileDeviceTest, OpenOrCreateCreatesMissingFile) {
    auto p = path("a.bin");
    {
        IOFileDevice f(nv(p), IOFileDevice::OpenMode::OpenOrCreate);
        ASSERT_TRUE(f.isOpen());
    }
    EXPECT_TRUE(fs::exists(p));
    EXPECT_EQ(fs::file_size(p), 0u);
}

TEST_F(FileDeviceTest, OpenOrCreateKeepsExistingContent) {
    auto p = path("a.bin");
    auto data = pattern(100);
    spit(p, data);
    { IOFileDevice f(nv(p), IOFileDevice::OpenMode::OpenOrCreate); ASSERT_TRUE(f.isOpen()); }
    EXPECT_EQ(slurp(p), data);
}

TEST_F(FileDeviceTest, OpenExistingOnMissingFileFails) {
    IOFileDevice f(nv(path("missing.bin")), IOFileDevice::OpenMode::OpenExisting);
    EXPECT_FALSE(f.isOpen());
    EXPECT_FALSE(fs::exists(path("missing.bin")));
}

TEST_F(FileDeviceTest, CreateNewOnExistingFileFailsAndKeepsContent) {
    auto p = path("a.bin");
    auto data = pattern(64);
    spit(p, data);
    IOFileDevice f(nv(p), IOFileDevice::OpenMode::CreateNew);
    EXPECT_FALSE(f.isOpen());
    EXPECT_EQ(slurp(p), data);
}

TEST_F(FileDeviceTest, CreateNewOnMissingFileSucceeds) {
    IOFileDevice f(nv(path("n.bin")), IOFileDevice::OpenMode::CreateNew);
    EXPECT_TRUE(f.isOpen());
    EXPECT_TRUE(fs::exists(path("n.bin")));
}

TEST_F(FileDeviceTest, CreateOrTruncateEmptiesExistingFile) {
    auto p = path("a.bin");
    spit(p, pattern(500));
    { IOFileDevice f(nv(p), IOFileDevice::OpenMode::CreateOrTruncate); ASSERT_TRUE(f.isOpen()); }
    EXPECT_EQ(fs::file_size(p), 0u);
}

TEST_F(FileDeviceTest, TruncateExistingOnMissingFileFails) {
    IOFileDevice f(nv(path("missing.bin")), IOFileDevice::OpenMode::TruncateExisting);
    EXPECT_FALSE(f.isOpen());
}

TEST_F(FileDeviceTest, TruncatingModesRejectedWithoutWriteAccess) {
    auto p = path("a.bin");
    auto data = pattern(32);
    spit(p, data);

    IFileDevice a(nv(p), IFileDevice::OpenMode::CreateOrTruncate);
    EXPECT_FALSE(a.isOpen());
    IFileDevice b(nv(p), IFileDevice::OpenMode::TruncateExisting);
    EXPECT_FALSE(b.isOpen());

    EXPECT_EQ(slurp(p), data) << "rejected open must not have touched the file";
}

TEST_F(FileDeviceTest, MissingParentDirectoryFails) {
    IOFileDevice f(nv(dir / "no_such_dir" / "a.bin"), IOFileDevice::OpenMode::OpenOrCreate);
    EXPECT_FALSE(f.isOpen());
}

// ---------------------------------------------------------------- close / reopen / move

TEST_F(FileDeviceTest, CloseIsIdempotent) {
    IOFileDevice f(nv(path("a.bin")), IOFileDevice::OpenMode::OpenOrCreate);
    ASSERT_TRUE(f.isOpen());
    EXPECT_EQ(f.close(), IOFileDevice::CloseHandleResult::Ok);
    EXPECT_FALSE(f.isOpen());
    EXPECT_EQ(f.close(), IOFileDevice::CloseHandleResult::Ok);
}

TEST_F(FileDeviceTest, DestructorReleasesFile) {
    auto p = path("a.bin");
    { IOFileDevice f(nv(p), IOFileDevice::OpenMode::OpenOrCreate); ASSERT_TRUE(f.isOpen()); }
    // On Windows an unreleased handle makes deletion fail (and TearDown too).
    std::error_code ec;
    EXPECT_TRUE(fs::remove(p, ec));
    EXPECT_FALSE(ec);
}

TEST_F(FileDeviceTest, OpenClosesPreviousFileAndResetsOffset) {
    auto p1 = path("1.bin"), p2 = path("2.bin");
    spit(p2, pattern(10, 7));

    IOFileDevice f(nv(p1), IOFileDevice::OpenMode::OpenOrCreate);
    ASSERT_TRUE(f.isOpen());
    auto d = pattern(20);
    f.write(cspan(d));
    ASSERT_EQ(f.offset(), 20u);

    EXPECT_EQ(f.open(nv(p2), IOFileDevice::OpenMode::OpenExisting), IOFileDevice::OpenHandleResult::Ok);
    EXPECT_TRUE(f.isOpen());
    EXPECT_EQ(f.offset(), 0u);

    std::vector<uint8_t> buf(10);
    auto [res, n] = f.read(mspan(buf));
    EXPECT_EQ(res, IOFileDevice::ReadResult::Ok);
    EXPECT_EQ(n, 10u);
    EXPECT_EQ(buf, pattern(10, 7));
}

TEST_F(FileDeviceTest, FailedOpenLeavesDeviceClosed) {
    IOFileDevice f(nv(path("1.bin")), IOFileDevice::OpenMode::OpenOrCreate);
    ASSERT_TRUE(f.isOpen());
    EXPECT_EQ(f.open(nv(path("missing.bin")), IOFileDevice::OpenMode::OpenExisting),
              IOFileDevice::OpenHandleResult::FileNotFound);
    EXPECT_FALSE(f.isOpen());
}

TEST_F(FileDeviceTest, MoveTransfersOwnership) {
    // Fails until move ctor/assignment invalidate the source (see review point 1).
    IOFileDevice a(nv(path("a.bin")), IOFileDevice::OpenMode::OpenOrCreate);
    ASSERT_TRUE(a.isOpen());
    IOFileDevice b(std::move(a));
    EXPECT_TRUE(b.isOpen());
    EXPECT_FALSE(a.isOpen());   // NOLINT(bugprone-use-after-move): moved-from must be closed
}

// ---------------------------------------------------------------- write / read

TEST_F(FileDeviceTest, WriteAdvancesOffsetAndPersists) {
    auto p = path("a.bin");
    auto data = pattern(1000);
    {
        IOFileDevice f(nv(p), IOFileDevice::OpenMode::OpenOrCreate);
        ASSERT_TRUE(f.isOpen());
        auto [res, n] = f.write(cspan(data));
        EXPECT_EQ(res, IOFileDevice::WriteResult::Ok);
        EXPECT_EQ(n, data.size());
        EXPECT_EQ(f.offset(), data.size());
        EXPECT_EQ(f.size(), data.size());
    }
    EXPECT_EQ(slurp(p), data);
}

TEST_F(FileDeviceTest, SequentialWritesAppendInOrder) {
    auto p = path("a.bin");
    auto a = pattern(300, 1), b = pattern(500, 2);
    {
        IOFileDevice f(nv(p), IOFileDevice::OpenMode::OpenOrCreate);
        f.write(cspan(a));
        f.write(cspan(b));
        EXPECT_EQ(f.offset(), 800u);
    }
    auto expected = a;
    expected.insert(expected.end(), b.begin(), b.end());
    EXPECT_EQ(slurp(p), expected);
}

TEST_F(FileDeviceTest, ReadAdvancesOffset) {
    auto p = path("a.bin");
    auto data = pattern(256);
    spit(p, data);

    IFileDevice f(nv(p), IFileDevice::OpenMode::OpenExisting);
    ASSERT_TRUE(f.isOpen());

    std::vector<uint8_t> buf(100);
    auto [res, n] = f.read(mspan(buf));
    EXPECT_EQ(res, IFileDevice::ReadResult::Ok);
    EXPECT_EQ(n, 100u);
    EXPECT_EQ(f.offset(), 100u);
    EXPECT_EQ(buf, std::vector<uint8_t>(data.begin(), data.begin() + 100));

    auto [res2, n2] = f.read(mspan(buf));
    EXPECT_EQ(res2, IFileDevice::ReadResult::Ok);
    EXPECT_EQ(n2, 100u);
    EXPECT_EQ(buf, std::vector<uint8_t>(data.begin() + 100, data.begin() + 200));
}

TEST_F(FileDeviceTest, ZeroLengthOperationsAreHarmless) {
    IOFileDevice f(nv(path("a.bin")), IOFileDevice::OpenMode::OpenOrCreate);
    std::vector<uint8_t> empty;
    auto [wres, wn] = f.write(cspan(empty));
    EXPECT_EQ(wres, IOFileDevice::WriteResult::Ok);
    EXPECT_EQ(wn, 0u);
    EXPECT_EQ(f.offset(), 0u);
    EXPECT_EQ(f.size(), 0u);
}

TEST_F(FileDeviceTest, LargeRoundTrip) {
    // Larger than any plausible single-call limit of a pipe/cache page, and not a power of two.
    auto data = pattern((1u << 20) + 13);
    auto p = path("big.bin");
    IOFileDevice f(nv(p), IOFileDevice::OpenMode::OpenOrCreate);
    auto [wres, wn] = f.write(cspan(data));
    EXPECT_EQ(wres, IOFileDevice::WriteResult::Ok);
    EXPECT_EQ(wn, data.size());

    std::vector<uint8_t> back(data.size());
    auto [rres, rn] = f.readExactAt(mspan(back), 0);
    EXPECT_EQ(rres, IOFileDevice::ReadResult::Ok);
    EXPECT_EQ(rn, data.size());
    EXPECT_EQ(back, data);
}

// ---------------------------------------------------------------- positional I/O

TEST_F(FileDeviceTest, PositionalOpsDoNotTouchDeviceOffset) {
    IOFileDevice f(nv(path("a.bin")), IOFileDevice::OpenMode::OpenOrCreate);
    auto data = pattern(64);
    f.write(cspan(data));
    ASSERT_EQ(f.offset(), 64u);

    auto patch = pattern(8, 99);
    f.writeAt(cspan(patch), 4);
    EXPECT_EQ(f.offset(), 64u);

    std::vector<uint8_t> buf(8);
    f.readAt(mspan(buf), 4);
    EXPECT_EQ(f.offset(), 64u);
    EXPECT_EQ(buf, patch);
}

TEST_F(FileDeviceTest, WriteAtPastEndCreatesZeroFilledGap) {
    auto p = path("a.bin");
    auto tail = pattern(16, 5);
    {
        IOFileDevice f(nv(p), IOFileDevice::OpenMode::OpenOrCreate);
        auto [res, n] = f.writeAt(cspan(tail), 100);
        EXPECT_EQ(res, IOFileDevice::WriteResult::Ok);
        EXPECT_EQ(n, tail.size());
        EXPECT_EQ(f.size(), 116u);
    }
    auto content = slurp(p);
    ASSERT_EQ(content.size(), 116u);
    EXPECT_EQ(std::vector<uint8_t>(content.begin(), content.begin() + 100), std::vector<uint8_t>(100, 0));
    EXPECT_EQ(std::vector<uint8_t>(content.begin() + 100, content.end()), tail);
}

TEST_F(FileDeviceTest, ReadAtOrPastEofReportsEndOfStreamWithZeroBytes) {
    auto p = path("a.bin");
    spit(p, pattern(50));
    IFileDevice f(nv(p), IFileDevice::OpenMode::OpenExisting);

    std::vector<uint8_t> buf(10);
    for (size_t off : {size_t(50), size_t(51), size_t(10000)}) {
        auto [res, n] = f.readAt(mspan(buf), off);
        EXPECT_EQ(res, IFileDevice::ReadResult::EndOfStream) << "offset " << off;
        EXPECT_EQ(n, 0u) << "offset " << off;
    }
}

TEST_F(FileDeviceTest, ReadAtStraddlingEofReturnsShortCount) {
    auto p = path("a.bin");
    auto data = pattern(50);
    spit(p, data);
    IFileDevice f(nv(p), IFileDevice::OpenMode::OpenExisting);

    std::vector<uint8_t> buf(20);
    auto [res, n] = f.readAt(mspan(buf), 40);
    EXPECT_EQ(n, 10u);
    EXPECT_EQ(std::vector<uint8_t>(buf.begin(), buf.begin() + 10),
              std::vector<uint8_t>(data.begin() + 40, data.end()));
    // Ok or EndOfStream are both defensible for a short read; pin down whichever you chose:
    EXPECT_TRUE(res == IFileDevice::ReadResult::Ok || res == IFileDevice::ReadResult::EndOfStream);
}

TEST_F(FileDeviceTest, ReadExactAtReadsFromGivenOffsetNotFromStart) {
    // Guards against the offset-not-advancing bug in the retry loop.
    auto p = path("a.bin");
    auto data = pattern(4096);
    spit(p, data);
    IFileDevice f(nv(p), IFileDevice::OpenMode::OpenExisting);

    std::vector<uint8_t> buf(1000);
    auto [res, n] = f.readExactAt(mspan(buf), 1500);
    EXPECT_EQ(res, IFileDevice::ReadResult::Ok);
    EXPECT_EQ(n, 1000u);
    EXPECT_EQ(buf, std::vector<uint8_t>(data.begin() + 1500, data.begin() + 2500));
}

TEST_F(FileDeviceTest, ReadExactShortAtEofReportsEndOfStreamAndAdvancesOffset) {
    auto p = path("a.bin");
    auto data = pattern(30);
    spit(p, data);
    IFileDevice f(nv(p), IFileDevice::OpenMode::OpenExisting);
    f.setOffset(20);

    std::vector<uint8_t> buf(50);
    auto [res, n] = f.readExact(mspan(buf));
    EXPECT_EQ(res, IFileDevice::ReadResult::EndOfStream);
    EXPECT_EQ(n, 10u);
    EXPECT_EQ(f.offset(), 30u) << "offset advances by bytes transferred even on failure";
    EXPECT_EQ(std::vector<uint8_t>(buf.begin(), buf.begin() + 10),
              std::vector<uint8_t>(data.begin() + 20, data.end()));
}

TEST_F(FileDeviceTest, SetOffsetControlsNextSequentialOp) {
    auto p = path("a.bin");
    auto data = pattern(100);
    spit(p, data);
    IOFileDevice f(nv(p), IOFileDevice::OpenMode::OpenExisting);

    f.setOffset(90);
    std::vector<uint8_t> buf(5);
    f.read(mspan(buf));
    EXPECT_EQ(buf, std::vector<uint8_t>(data.begin() + 90, data.begin() + 95));

    f.setOffset(0);
    auto patch = pattern(4, 200);
    f.write(cspan(patch));
    EXPECT_EQ(f.offset(), 4u);
    f.setOffset(0);
    std::vector<uint8_t> back(4);
    f.read(mspan(back));
    EXPECT_EQ(back, patch);
}

// ---------------------------------------------------------------- sharing

TEST_F(FileDeviceTest, ReaderAndWriterCanBeOpenOnSameFileSimultaneously) {
    auto p = path("a.bin");
    OFileDevice w(nv(p), OFileDevice::OpenMode::OpenOrCreate);
    ASSERT_TRUE(w.isOpen());
    IFileDevice r(nv(p), IFileDevice::OpenMode::OpenExisting);
    ASSERT_TRUE(r.isOpen()) << "sharing must be permissive on both platforms";

    auto data = pattern(128);
    w.write(cspan(data));

    // Written data is visible to other readers immediately, no flush involved.
    std::vector<uint8_t> buf(128);
    auto [res, n] = r.readExactAt(mspan(buf), 0);
    EXPECT_EQ(res, IFileDevice::ReadResult::Ok);
    EXPECT_EQ(buf, data);
}

TEST_F(FileDeviceTest, FileCanBeDeletedWhileOpen) {
    // Only holds if FILE_SHARE_DELETE is set on Windows; remove if you decide otherwise.
    auto p = path("a.bin");
    IOFileDevice f(nv(p), IOFileDevice::OpenMode::OpenOrCreate);
    ASSERT_TRUE(f.isOpen());
    std::error_code ec;
    EXPECT_TRUE(fs::remove(p, ec));
    EXPECT_FALSE(ec);
}

// ---------------------------------------------------------------- permissions

TEST_F(FileDeviceTest, WriteAccessToReadOnlyFileFails) {
#if !defined(_WIN32)
    if (geteuid() == 0) GTEST_SKIP() << "root bypasses permission checks";
#endif
    auto p = path("ro.bin");
    spit(p, pattern(8));
    fs::permissions(p, fs::perms::owner_read | fs::perms::group_read | fs::perms::others_read,
                    fs::perm_options::replace);

    OFileDevice w(nv(p), OFileDevice::OpenMode::OpenExisting);
    EXPECT_FALSE(w.isOpen());

    IFileDevice r(nv(p), IFileDevice::OpenMode::OpenExisting);
    EXPECT_TRUE(r.isOpen());

    // Restore so TearDown can delete it on Windows.
    fs::permissions(p, fs::perms::owner_all, fs::perm_options::add);
}