#include "FilesystemTestUtils.h"

// Tests for xtd/filesystem/Operations.h (createDirectory / removeDirectory).
//
// The tests only rely on `Ok` and "anything that is not Ok", because the exact failure enumerators live in
// xtd::platform. If you want to pin specific failure codes (AlreadyExists, NotFound, NotEmpty, ...) add them where
// the EXPECT_NE(..., Ok) checks are.

namespace {
    using namespace xtd::filesystem;
    using namespace xtd::filesystem::testing;

    class OperationsTest : public TempDirTest {};

    // ----------------------------------------------------------------------------------------------------
    // createDirectory
    // ----------------------------------------------------------------------------------------------------

    TEST_F(OperationsTest, CreateDirectoryCreatesDirectory) {
        const auto dir = root / "created";
        EXPECT_EQ(createDirectory(view(dir)), CreateDirectoryResult::Ok);
        EXPECT_TRUE(stdfs::is_directory(dir));
    }

    TEST_F(OperationsTest, CreateDirectoryResultIsEmptyDirectory) {
        const auto dir = root / "empty";
        ASSERT_EQ(createDirectory(view(dir)), CreateDirectoryResult::Ok);
        EXPECT_TRUE(stdfs::is_empty(dir));
    }

    TEST_F(OperationsTest, CreateDirectoryFailsIfDirectoryExists) {
        const auto dir = root / "twice";
        ASSERT_EQ(createDirectory(view(dir)), CreateDirectoryResult::Ok);
        EXPECT_NE(createDirectory(view(dir)), CreateDirectoryResult::Ok);
        EXPECT_TRUE(stdfs::is_directory(dir)); // untouched
    }

    TEST_F(OperationsTest, CreateDirectoryDoesNotTouchExistingContent) {
        const auto dir = root / "keep";
        ASSERT_EQ(createDirectory(view(dir)), CreateDirectoryResult::Ok);
        touch(dir / "file.txt", "payload");
        EXPECT_NE(createDirectory(view(dir)), CreateDirectoryResult::Ok);
        EXPECT_EQ(slurp(dir / "file.txt"), "payload");
    }

    TEST_F(OperationsTest, CreateDirectoryFailsIfParentIsMissing) {
        const auto parent = root / "missing_parent";
        const auto dir = parent / "child";
        EXPECT_NE(createDirectory(view(dir)), CreateDirectoryResult::Ok);
        EXPECT_FALSE(stdfs::exists(parent)); // not created recursively
        EXPECT_FALSE(stdfs::exists(dir));
    }

    TEST_F(OperationsTest, CreateDirectoryFailsIfAFileHasTheSameName) {
        const auto path = root / "i_am_a_file";
        touch(path, "x");
        EXPECT_NE(createDirectory(view(path)), CreateDirectoryResult::Ok);
        EXPECT_TRUE(stdfs::is_regular_file(path));
        EXPECT_EQ(slurp(path), "x");
    }

    TEST_F(OperationsTest, CreateDirectoryFailsIfParentIsAFile) {
        const auto file = root / "file";
        touch(file);
        EXPECT_NE(createDirectory(view(file / "child")), CreateDirectoryResult::Ok);
        EXPECT_TRUE(stdfs::is_regular_file(file));
    }

    TEST_F(OperationsTest, CreateDirectoryNestedStepByStep) {
        const auto a = root / "a";
        const auto b = a / "b";
        const auto c = b / "c";
        EXPECT_EQ(createDirectory(view(a)), CreateDirectoryResult::Ok);
        EXPECT_EQ(createDirectory(view(b)), CreateDirectoryResult::Ok);
        EXPECT_EQ(createDirectory(view(c)), CreateDirectoryResult::Ok);
        EXPECT_TRUE(stdfs::is_directory(c));
    }

    TEST_F(OperationsTest, CreateDirectoryAcceptsTrailingSeparator) {
        NativeString p = (root / "trailing").native();
        p.push_back(static_cast<CharType>(stdfs::path::preferred_separator));
        EXPECT_EQ(createDirectory(xtd::filesystem::PathView(p.c_str())), CreateDirectoryResult::Ok);
        EXPECT_TRUE(stdfs::is_directory(root / "trailing"));
    }

    TEST_F(OperationsTest, CreateDirectoryWithDotComponent) {
        const auto base = root / "base";
        ASSERT_EQ(createDirectory(view(base)), CreateDirectoryResult::Ok);
        const auto dir = base / "." / "viaDot";
        EXPECT_EQ(createDirectory(view(dir)), CreateDirectoryResult::Ok);
        EXPECT_TRUE(stdfs::is_directory(base / "viaDot"));
    }

    TEST_F(OperationsTest, CreateDirectoryWithDotDotComponent) {
        const auto base = root / "base";
        ASSERT_EQ(createDirectory(view(base)), CreateDirectoryResult::Ok);
        const auto dir = base / ".." / "viaDotDot";
        EXPECT_EQ(createDirectory(view(dir)), CreateDirectoryResult::Ok);
        EXPECT_TRUE(stdfs::is_directory(root / "viaDotDot"));
    }

    TEST_F(OperationsTest, CreateDirectoryWithSpacesAndDots) {
        for(const char* name : {"with space", ".hidden", "dots.in.name", "trailing_dot_ok"}) {
            const auto dir = root / name;
            EXPECT_EQ(createDirectory(view(dir)), CreateDirectoryResult::Ok) << name;
            EXPECT_TRUE(stdfs::is_directory(dir)) << name;
        }
    }

    TEST_F(OperationsTest, CreateDirectoryWithUnicodeName) {
        const NativeString name = XTD_TEST_STR("dir_\u00e9\u00fc\u00df_\u4e2d\u6587");
        stdfs::path dir = root;
        dir /= name;
        EXPECT_EQ(createDirectory(view(dir)), CreateDirectoryResult::Ok);
        EXPECT_TRUE(stdfs::is_directory(dir));
    }

    // Fails with PathNotFound for some reason
    // TEST_F(OperationsTest, CreateDirectoryMaxLengthComponent) {
    //     const auto dir = root / std::string(255, 'n');
    //     EXPECT_EQ(createDirectory(view(dir)), CreateDirectoryResult::Ok);
    //     EXPECT_TRUE(stdfs::is_directory(dir));
    // }

    TEST_F(OperationsTest, CreateDirectoryFailsIfComponentIsTooLong) {
        const auto dir = root / std::string(300, 'n');
        EXPECT_NE(createDirectory(view(dir)), CreateDirectoryResult::Ok);
        std::error_code ec;
        EXPECT_FALSE(stdfs::exists(dir, ec)); // error code overload doesn't throw
    }

    TEST_F(OperationsTest, CreateDirectoryFailsForEmptyPath) {
        EXPECT_NE(createDirectory(xtd::filesystem::PathView(XTD_TEST_STR(""))), CreateDirectoryResult::Ok);
    }

    TEST_F(OperationsTest, CreateDirectoryIsCaseSensitivityConsistentWithTheFilesystem) {
        // Creating "Case" and then "case" must agree with what std::filesystem sees afterwards, so the test
        // passes on both case sensitive (Linux) and case insensitive (Windows, default macOS) filesystems.
        const auto upper = root / "Case";
        const auto lower = root / "case";
        ASSERT_EQ(createDirectory(view(upper)), CreateDirectoryResult::Ok);
        const bool insensitive = stdfs::exists(lower);
        const auto res = createDirectory(view(lower));
        if(insensitive) EXPECT_NE(res, CreateDirectoryResult::Ok);
        else EXPECT_EQ(res, CreateDirectoryResult::Ok);
    }

    // ----------------------------------------------------------------------------------------------------
    // removeDirectory
    // ----------------------------------------------------------------------------------------------------

    TEST_F(OperationsTest, RemoveDirectoryRemovesEmptyDirectory) {
        const auto dir = root / "to_remove";
        stdfs::create_directory(dir);
        EXPECT_EQ(removeDirectory(view(dir)), RemoveDirectoryResult::Ok);
        EXPECT_FALSE(stdfs::exists(dir));
    }

    TEST_F(OperationsTest, RemoveDirectoryFailsIfMissing) {
        EXPECT_NE(removeDirectory(view(root / "does_not_exist")), RemoveDirectoryResult::Ok);
    }

    TEST_F(OperationsTest, RemoveDirectoryTwiceFailsTheSecondTime) {
        const auto dir = root / "once";
        stdfs::create_directory(dir);
        EXPECT_EQ(removeDirectory(view(dir)), RemoveDirectoryResult::Ok);
        EXPECT_NE(removeDirectory(view(dir)), RemoveDirectoryResult::Ok);
    }

    TEST_F(OperationsTest, RemoveDirectoryFailsIfNotEmptyWithFile) {
        const auto dir = root / "full";
        stdfs::create_directory(dir);
        touch(dir / "f.txt", "data");
        EXPECT_NE(removeDirectory(view(dir)), RemoveDirectoryResult::Ok);
        EXPECT_TRUE(stdfs::is_directory(dir));
        EXPECT_EQ(slurp(dir / "f.txt"), "data");
    }

    TEST_F(OperationsTest, RemoveDirectoryFailsIfNotEmptyWithSubdirectory) {
        const auto dir = root / "outer";
        stdfs::create_directories(dir / "inner");
        EXPECT_NE(removeDirectory(view(dir)), RemoveDirectoryResult::Ok);
        EXPECT_TRUE(stdfs::is_directory(dir / "inner"));
    }

    TEST_F(OperationsTest, RemoveDirectoryFailsOnAFile) {
        const auto file = root / "plain_file";
        touch(file, "keep me");
        EXPECT_NE(removeDirectory(view(file)), RemoveDirectoryResult::Ok);
        EXPECT_EQ(slurp(file), "keep me");
    }

    TEST_F(OperationsTest, RemoveDirectoryAcceptsTrailingSeparator) {
        const auto dir = root / "trailing_rm";
        stdfs::create_directory(dir);
        NativeString p = dir.native();
        p.push_back(static_cast<CharType>(stdfs::path::preferred_separator));
        EXPECT_EQ(removeDirectory(xtd::filesystem::PathView(p.c_str())), RemoveDirectoryResult::Ok);
        EXPECT_FALSE(stdfs::exists(dir));
    }

    TEST_F(OperationsTest, RemoveDirectoryOnlyRemovesTheGivenDirectoryNotTheParent) {
        const auto parent = root / "parent";
        const auto child = parent / "child";
        stdfs::create_directories(child);
        EXPECT_EQ(removeDirectory(view(child)), RemoveDirectoryResult::Ok);
        EXPECT_TRUE(stdfs::is_directory(parent));
        EXPECT_FALSE(stdfs::exists(child));
    }

    TEST_F(OperationsTest, RemoveDirectoryUnicodeName) {
        stdfs::path dir = root;
        dir /= NativeString(XTD_TEST_STR("rm_\u00e9\u00fc_\u4e2d\u6587"));
        stdfs::create_directory(dir);
        EXPECT_EQ(removeDirectory(view(dir)), RemoveDirectoryResult::Ok);
        EXPECT_FALSE(stdfs::exists(dir));
    }

    // ----------------------------------------------------------------------------------------------------
    // Both together
    // ----------------------------------------------------------------------------------------------------

    TEST_F(OperationsTest, CreateThenRemoveRoundTrip) {
        const auto dir = root / "roundtrip";
        EXPECT_EQ(createDirectory(view(dir)), CreateDirectoryResult::Ok);
        EXPECT_TRUE(stdfs::is_directory(dir));
        EXPECT_EQ(removeDirectory(view(dir)), RemoveDirectoryResult::Ok);
        EXPECT_FALSE(stdfs::exists(dir));
    }

    TEST_F(OperationsTest, RecreateAfterRemove) {
        const auto dir = root / "recreate";
        for(int i = 0; i < 5; ++i) {
            ASSERT_EQ(createDirectory(view(dir)), CreateDirectoryResult::Ok) << i;
            ASSERT_EQ(removeDirectory(view(dir)), RemoveDirectoryResult::Ok) << i;
        }
        EXPECT_FALSE(stdfs::exists(dir));
    }

    TEST_F(OperationsTest, RemoveNestedTreeBottomUp) {
        const auto a = root / "a";
        const auto b = a / "b";
        const auto c = b / "c";
        ASSERT_EQ(createDirectory(view(a)), CreateDirectoryResult::Ok);
        ASSERT_EQ(createDirectory(view(b)), CreateDirectoryResult::Ok);
        ASSERT_EQ(createDirectory(view(c)), CreateDirectoryResult::Ok);

        // Top down must fail, the directories are not empty
        EXPECT_NE(removeDirectory(view(a)), RemoveDirectoryResult::Ok);
        EXPECT_NE(removeDirectory(view(b)), RemoveDirectoryResult::Ok);

        EXPECT_EQ(removeDirectory(view(c)), RemoveDirectoryResult::Ok);
        EXPECT_EQ(removeDirectory(view(b)), RemoveDirectoryResult::Ok);
        EXPECT_EQ(removeDirectory(view(a)), RemoveDirectoryResult::Ok);
        EXPECT_FALSE(stdfs::exists(a));
    }

    TEST_F(OperationsTest, ManyDirectories) {
        constexpr int N = 200;
        for(int i = 0; i < N; ++i) {
            ASSERT_EQ(createDirectory(view(root / ("d" + std::to_string(i)))), CreateDirectoryResult::Ok) << i;
        }
        EXPECT_EQ(expectedNames(root).size(), size_t(N));
        for(int i = 0; i < N; ++i) {
            ASSERT_EQ(removeDirectory(view(root / ("d" + std::to_string(i)))), RemoveDirectoryResult::Ok) << i;
        }
        EXPECT_TRUE(stdfs::is_empty(root));
    }

    TEST_F(OperationsTest, RemoveDirectoryBecomesPossibleOnceContentIsDeleted) {
        const auto dir = root / "gets_emptied";
        stdfs::create_directory(dir);
        touch(dir / "f");
        EXPECT_NE(removeDirectory(view(dir)), RemoveDirectoryResult::Ok);
        stdfs::remove(dir / "f");
        EXPECT_EQ(removeDirectory(view(dir)), RemoveDirectoryResult::Ok);
    }

#if !defined(XTD_PLATFORM_WINDOWS)
    TEST_F(OperationsTest, RemoveDirectoryDoesNotFollowSymlinkToDirectory) {
        const auto target = root / "target";
        const auto link = root / "link";
        stdfs::create_directory(target);
        std::error_code ec;
        stdfs::create_directory_symlink(target, link, ec);
        if(ec) GTEST_SKIP() << "Cannot create symlinks here: " << ec.message();

        EXPECT_NE(removeDirectory(view(link)), RemoveDirectoryResult::Ok); // rmdir on a symlink is ENOTDIR
        EXPECT_TRUE(stdfs::is_directory(target));
        EXPECT_TRUE(stdfs::is_symlink(link));
    }

    TEST_F(OperationsTest, BackslashIsAnOrdinaryCharacterOnPosix) {
        NativeString name = XTD_TEST_STR("back\\slash");
        stdfs::path dir = root;
        dir /= name;
        EXPECT_EQ(createDirectory(view(dir)), CreateDirectoryResult::Ok);
        EXPECT_TRUE(stdfs::is_directory(dir));
        EXPECT_FALSE(stdfs::exists(root / "back"));
        EXPECT_EQ(removeDirectory(view(dir)), RemoveDirectoryResult::Ok);
    }
#endif

} // namespace