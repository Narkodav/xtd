#include "FilesystemTestUtils.h"

#include <set>

// Tests for xtd/filesystem/DirectoryIterator.h
//
// Usage pattern the tests assume (it follows from the implementation):
//     it.open(path) positions the iterator on the first entry (or at end if opening failed)
//     it.dereference() / *it is the name of the current entry (not the full path)
//     it.increment() != Ok means the end was reached (or an error), and the iterator is closed by it
//     "." and ".." may or may not be reported depending on the platform, so they are filtered by the helpers.

namespace {
    using namespace xtd::filesystem;
    using namespace xtd::filesystem::testing;

    using Iter = xtd::filesystem::DirectoryIterator;

    class DirectoryIteratorTest : public TempDirTest {
    protected:
        void makeFiles(const stdfs::path& dir, int count, const std::string& prefix = "file_") {
            for(int i = 0; i < count; ++i) touch(dir / (prefix + std::to_string(i) + ".txt"), std::to_string(i));
        }
    };

    // ----------------------------------------------------------------------------------------------------
    // Construction, state
    // ----------------------------------------------------------------------------------------------------

    TEST_F(DirectoryIteratorTest, DefaultConstructedIsEnd) {
        Iter it;
        EXPECT_TRUE(it.isEnd());
    }

    TEST_F(DirectoryIteratorTest, CloseOnDefaultConstructedIsOk) {
        Iter it;
        EXPECT_EQ(it.close(), Iter::CloseResult::Ok);
        EXPECT_TRUE(it.isEnd());
    }

    TEST_F(DirectoryIteratorTest, CloseTwiceIsOk) {
        makeFiles(root, 2);
        Iter it;
        ASSERT_EQ(it.open(view(root)), Iter::CreateResult::Ok);
        EXPECT_FALSE(it.isEnd());
        EXPECT_EQ(it.close(), Iter::CloseResult::Ok);
        EXPECT_TRUE(it.isEnd());
        EXPECT_EQ(it.close(), Iter::CloseResult::Ok);
        EXPECT_TRUE(it.isEnd());
    }

    TEST_F(DirectoryIteratorTest, ConstructorOpensDirectory) {
        makeFiles(root, 3);
        Iter it(view(root));
        EXPECT_FALSE(it.isEnd());
    }

    TEST_F(DirectoryIteratorTest, ConstructorWithAllocatorOpensDirectory) {
        makeFiles(root, 3);
        Iter it(view(root), xtd::allocators::AllocatorDefault());
        EXPECT_FALSE(it.isEnd());
    }

    TEST_F(DirectoryIteratorTest, DestructorOfOpenIteratorDoesNotCrash) {
        makeFiles(root, 3);
        {
            Iter it(view(root));
            EXPECT_FALSE(it.isEnd());
        }
        SUCCEED();
    }

    // ----------------------------------------------------------------------------------------------------
    // Open failures
    // ----------------------------------------------------------------------------------------------------

    TEST_F(DirectoryIteratorTest, OpenMissingDirectoryFails) {
        Iter it;
        EXPECT_NE(it.open(view(root / "does_not_exist")), Iter::CreateResult::Ok);
        EXPECT_TRUE(it.isEnd());
    }

    TEST_F(DirectoryIteratorTest, OpenRegularFileFails) {
        touch(root / "a_file", "x");
        Iter it;
        EXPECT_NE(it.open(view(root / "a_file")), Iter::CreateResult::Ok);
        EXPECT_TRUE(it.isEnd());
    }

    TEST_F(DirectoryIteratorTest, FailedOpenClosesThePreviouslyOpenDirectory) {
        makeFiles(root, 2);
        Iter it;
        ASSERT_EQ(it.open(view(root)), Iter::CreateResult::Ok);
        ASSERT_FALSE(it.isEnd());
        EXPECT_NE(it.open(view(root / "nope")), Iter::CreateResult::Ok);
        EXPECT_TRUE(it.isEnd());
    }

    TEST_F(DirectoryIteratorTest, ConstructorWithMissingDirectoryIsEnd) {
        Iter it(view(root / "nope"));
        EXPECT_TRUE(it.isEnd());
    }

    // ----------------------------------------------------------------------------------------------------
    // Enumeration
    // ----------------------------------------------------------------------------------------------------

    TEST_F(DirectoryIteratorTest, EmptyDirectoryHasNoRealEntries) {
        EXPECT_TRUE(listNames(root).empty());
    }

    TEST_F(DirectoryIteratorTest, EmptyDirectoryOnlyYieldsDotEntries) {
        const auto all = listNames(root, /*includeDots=*/true);
        for(const auto& n : all) {
            EXPECT_TRUE(n == XTD_TEST_STR(".") || n == XTD_TEST_STR("..")) << "unexpected entry in empty directory";
        }
    }

    TEST_F(DirectoryIteratorTest, ListsAllFiles) {
        makeFiles(root, 10);
        EXPECT_EQ(listNames(root), expectedNames(root));
        EXPECT_EQ(listNames(root).size(), 10u);
    }

    TEST_F(DirectoryIteratorTest, ListsFilesAndSubdirectories) {
        makeFiles(root, 3);
        stdfs::create_directory(root / "sub_a");
        stdfs::create_directory(root / "sub_b");
        EXPECT_EQ(listNames(root), expectedNames(root));
        EXPECT_EQ(listNames(root).size(), 5u);
    }

    TEST_F(DirectoryIteratorTest, DoesNotRecurse) {
        stdfs::create_directories(root / "outer" / "inner");
        touch(root / "outer" / "inner" / "deep.txt");
        touch(root / "top.txt");
        const auto names = listNames(root);
        EXPECT_EQ(names, expectedNames(root));
        EXPECT_EQ(names.size(), 2u); // "outer" and "top.txt", nothing from inside
    }

    TEST_F(DirectoryIteratorTest, EveryEntryIsReportedExactlyOnce) {
        makeFiles(root, 50);
        const auto names = listNames(root);
        std::set<NativeString> unique(names.begin(), names.end());
        EXPECT_EQ(unique.size(), names.size());
    }

    TEST_F(DirectoryIteratorTest, ManyEntries) {
        constexpr int N = 1000;
        makeFiles(root, N);
        const auto names = listNames(root);
        EXPECT_EQ(names.size(), size_t(N));
        EXPECT_EQ(names, expectedNames(root));
    }

    TEST_F(DirectoryIteratorTest, EntriesAreNamesNotPaths) {
        touch(root / "plain.txt");
        const auto names = listNames(root);
        ASSERT_EQ(names.size(), 1u);
        EXPECT_EQ(names[0], NativeString(XTD_TEST_STR("plain.txt")));
    }

    TEST_F(DirectoryIteratorTest, HiddenFilesAreListed) {
        touch(root / ".hidden");
        touch(root / "visible");
        EXPECT_EQ(listNames(root), expectedNames(root));
        EXPECT_EQ(listNames(root).size(), 2u);
    }

    TEST_F(DirectoryIteratorTest, NamesWithSpacesAndDots) {
        touch(root / "with space.txt");
        touch(root / "multi.dot.name.tar.gz");
        touch(root / "no_extension");
        EXPECT_EQ(listNames(root), expectedNames(root));
    }

    TEST_F(DirectoryIteratorTest, NamesWithGlobCharactersAreNotInterpretedAsPatterns) {
        // The implementation appends "*" to the path internally, a name that contains pattern characters must be
        // listed as is and must not influence which entries are returned.
        touch(root / "a[1].txt");
        touch(root / "b.txt");
        touch(root / "c.txt");
        EXPECT_EQ(listNames(root), expectedNames(root));
        EXPECT_EQ(listNames(root).size(), 3u);
    }

    TEST_F(DirectoryIteratorTest, UnicodeNames) {
        stdfs::path a = root, b = root;
        a /= NativeString(XTD_TEST_STR("\u00e9\u00fc\u00df.txt"));
        b /= NativeString(XTD_TEST_STR("\u4e2d\u6587.txt"));
        touch(a);
        touch(b);
        EXPECT_EQ(listNames(root), expectedNames(root));
        EXPECT_EQ(listNames(root).size(), 2u);
    }

    // TEST_F(DirectoryIteratorTest, MaxLengthName) {
    //     touch(root / std::string(255, 'x'));
    //     const auto names = listNames(root);
    //     ASSERT_EQ(names.size(), 1u);
    //     EXPECT_EQ(names[0].size(), 255u);
    // }

    // ----------------------------------------------------------------------------------------------------
    // Path forms
    // ----------------------------------------------------------------------------------------------------

    TEST_F(DirectoryIteratorTest, TrailingSeparatorGivesTheSameResult) {
        makeFiles(root, 4);
        NativeString p = root.native();
        p.push_back(static_cast<CharType>(stdfs::path::preferred_separator));

        Iter it;
        ASSERT_EQ(it.open(xtd::filesystem::PathView(p.c_str())), Iter::CreateResult::Ok);
        size_t count = 0;
        while(!it.isEnd()) {
            NativeString n(it.dereference());
            if(n != XTD_TEST_STR(".") && n != XTD_TEST_STR("..")) ++count;
            if(it.increment() != Iter::IncrementResult::Ok) break;
        }
        EXPECT_EQ(count, 4u);
    }

    TEST_F(DirectoryIteratorTest, RelativePath) {
        makeFiles(root, 3);
        const auto oldCwd = stdfs::current_path();
        stdfs::current_path(root.parent_path());
        const auto rel = stdfs::path(root.filename());
        const auto names = listNames(rel);
        stdfs::current_path(oldCwd); // restore before asserting
        EXPECT_EQ(names.size(), 3u);
    }

    TEST_F(DirectoryIteratorTest, DotComponentsInPath) {
        stdfs::create_directory(root / "sub");
        touch(root / "sub" / "f.txt");
        const auto weird = root / "sub" / ".." / "sub" / ".";
        const auto names = listNames(weird);
        ASSERT_EQ(names.size(), 1u);
        EXPECT_EQ(names[0], NativeString(XTD_TEST_STR("f.txt")));
    }

    // ----------------------------------------------------------------------------------------------------
    // Increment / end
    // ----------------------------------------------------------------------------------------------------

    TEST_F(DirectoryIteratorTest, IncrementPastTheEndIsNotOkAndIteratorBecomesEnd) {
        touch(root / "only.txt");
        Iter it(view(root));
        ASSERT_FALSE(it.isEnd());
        int guard = 0;
        Iter::IncrementResult last = Iter::IncrementResult::Ok;
        while(last == Iter::IncrementResult::Ok && guard++ < 10) last = it.increment();
        EXPECT_NE(last, Iter::IncrementResult::Ok);
        EXPECT_TRUE(it.isEnd());
        EXPECT_EQ(it.close(), Iter::CloseResult::Ok); // closing an exhausted iterator is fine
    }

    TEST_F(DirectoryIteratorTest, ExhaustedIteratorCanBeReopened) {
        makeFiles(root, 3);
        Iter it;
        for(int round = 0; round < 3; ++round) {
            ASSERT_EQ(it.open(view(root)), Iter::CreateResult::Ok) << round;
            size_t count = 0;
            while(!it.isEnd()) {
                NativeString n(it.dereference());
                if(n != XTD_TEST_STR(".") && n != XTD_TEST_STR("..")) ++count;
                if(it.increment() != Iter::IncrementResult::Ok) break;
            }
            EXPECT_EQ(count, 3u) << round;
            EXPECT_TRUE(it.isEnd());
        }
    }

    TEST_F(DirectoryIteratorTest, OperatorStarMatchesDereference) {
        touch(root / "x.txt");
        Iter it(view(root));
        ASSERT_FALSE(it.isEnd());
        const auto pv = *it;
        EXPECT_EQ(pv.data(), it.dereference());
        EXPECT_EQ(NativeString(pv.data()), NativeString(it.dereference()));
    }

    TEST_F(DirectoryIteratorTest, DereferenceChangesWhenIncrementing) {
        touch(root / "one");
        touch(root / "two");
        Iter it(view(root));
        ASSERT_FALSE(it.isEnd());
        std::vector<NativeString> seen;
        while(!it.isEnd()) {
            seen.emplace_back(it.dereference());
            if(it.increment() != Iter::IncrementResult::Ok) break;
        }
        // At least the two files (plus possibly "." and "..")
        EXPECT_GE(seen.size(), 2u);
        std::set<NativeString> unique(seen.begin(), seen.end());
        EXPECT_EQ(unique.size(), seen.size());
    }

    // ----------------------------------------------------------------------------------------------------
    // Reopen, move
    // ----------------------------------------------------------------------------------------------------

    TEST_F(DirectoryIteratorTest, OpenAnotherDirectoryWhileOpenSwitchesDirectory) {
        const auto a = root / "a";
        const auto b = root / "b";
        stdfs::create_directory(a);
        stdfs::create_directory(b);
        touch(a / "in_a.txt");
        touch(b / "in_b_1.txt");
        touch(b / "in_b_2.txt");

        Iter it;
        ASSERT_EQ(it.open(view(a)), Iter::CreateResult::Ok);
        ASSERT_EQ(it.open(view(b)), Iter::CreateResult::Ok);

        std::set<NativeString> seen;
        while(!it.isEnd()) {
            NativeString n(it.dereference());
            if(n != XTD_TEST_STR(".") && n != XTD_TEST_STR("..")) seen.insert(n);
            if(it.increment() != Iter::IncrementResult::Ok) break;
        }
        EXPECT_EQ(seen.size(), 2u);
        EXPECT_EQ(seen.count(NativeString(XTD_TEST_STR("in_a.txt"))), 0u);
    }

    TEST_F(DirectoryIteratorTest, MoveConstructorTransfersOwnership) {
        makeFiles(root, 3);
        Iter a(view(root));
        ASSERT_FALSE(a.isEnd());
        Iter b(std::move(a));
        EXPECT_TRUE(a.isEnd());
        EXPECT_FALSE(b.isEnd());

        size_t count = 0;
        while(!b.isEnd()) {
            NativeString n(b.dereference());
            if(n != XTD_TEST_STR(".") && n != XTD_TEST_STR("..")) ++count;
            if(b.increment() != Iter::IncrementResult::Ok) break;
        }
        EXPECT_EQ(count, 3u);
    }

    TEST_F(DirectoryIteratorTest, MoveAssignmentTransfersOwnership) {
        makeFiles(root, 3);
        Iter a(view(root));
        Iter b;
        ASSERT_FALSE(a.isEnd());
        b = std::move(a);
        EXPECT_TRUE(a.isEnd());
        EXPECT_FALSE(b.isEnd());
    }

    TEST_F(DirectoryIteratorTest, MoveAssignmentFromEndIteratorMakesTargetEnd) {
        makeFiles(root, 3);
        Iter a;
        Iter b(view(root));
        ASSERT_FALSE(b.isEnd());
        b = std::move(a);
        EXPECT_TRUE(b.isEnd());
    }

    TEST_F(DirectoryIteratorTest, SelfMoveAssignmentKeepsIteratorUsable) {
        makeFiles(root, 3);
        Iter a(view(root));
        ASSERT_FALSE(a.isEnd());
        Iter& ref = a;
        a = std::move(ref);
        EXPECT_FALSE(a.isEnd());
    }

    TEST_F(DirectoryIteratorTest, MovedFromIteratorCanBeReused) {
        makeFiles(root, 2);
        Iter a(view(root));
        Iter b(std::move(a));
        ASSERT_TRUE(a.isEnd());
        EXPECT_EQ(a.open(view(root)), Iter::CreateResult::Ok);
        EXPECT_FALSE(a.isEnd());
        EXPECT_FALSE(b.isEnd());
    }

    TEST_F(DirectoryIteratorTest, TwoIteratorsOnTheSameDirectoryAreIndependent) {
        makeFiles(root, 5);
        Iter a(view(root));
        Iter b(view(root));
        ASSERT_FALSE(a.isEnd());
        ASSERT_FALSE(b.isEnd());
        // Exhaust a, b must be unaffected
        while(!a.isEnd()) if(a.increment() != Iter::IncrementResult::Ok) break;
        EXPECT_TRUE(a.isEnd());
        EXPECT_FALSE(b.isEnd());
    }

    // ----------------------------------------------------------------------------------------------------
    // Long paths: the iterator uses a 1024 element stack buffer and switches to the allocator when
    // path.size() + 3 > 1024, so both branches are covered.
    // ----------------------------------------------------------------------------------------------------

    static stdfs::path makeLongDirectory(const stdfs::path& base, size_t minLength) {
        stdfs::path p = base;
        int i = 0;
        while(p.native().size() < minLength) p /= (std::string(200, char('a' + (i++ % 26))));
        return p;
    }

    TEST_F(DirectoryIteratorTest, PathJustBelowTheStackBufferLimit) {
        // path.size() + 3 <= 1024 stays on the stack. Build a directory whose path length is 1021 exactly.
        stdfs::path p = makeLongDirectory(root, 700);
        const size_t want = 1021;
        if(p.native().size() > want) GTEST_SKIP() << "temp directory path is too long for this test";
        const size_t pad = want - p.native().size() - 1; // minus the separator
        if(pad == 0 || pad > 255) GTEST_SKIP() << "cannot hit the exact length";
        p /= std::string(pad, 'z');
        ASSERT_EQ(p.native().size(), want);

        std::error_code ec;
        stdfs::create_directories(p, ec);
        if(ec) GTEST_SKIP() << "cannot create long paths here: " << ec.message();
        touch(p / "leaf.txt");

        const auto names = listNames(p);
        ASSERT_EQ(names.size(), 1u);
        EXPECT_EQ(names[0], NativeString(XTD_TEST_STR("leaf.txt")));
    }

    TEST_F(DirectoryIteratorTest, PathAboveTheStackBufferLimitUsesTheAllocator) {
        const stdfs::path p = makeLongDirectory(root, 1100);
        ASSERT_GT(p.native().size() + 3, size_t(1024));
        std::error_code ec;
        stdfs::create_directories(p, ec);
        if(ec) GTEST_SKIP() << "cannot create long paths here: " << ec.message();
        touch(p / "leaf_a.txt");
        touch(p / "leaf_b.txt");

        EXPECT_EQ(listNames(p), expectedNames(p));
        EXPECT_EQ(listNames(p).size(), 2u);
    }

    TEST_F(DirectoryIteratorTest, LongPathWithExplicitAllocator) {
        const stdfs::path p = makeLongDirectory(root, 1500);
        std::error_code ec;
        stdfs::create_directories(p, ec);
        if(ec) GTEST_SKIP() << "cannot create long paths here: " << ec.message();
        touch(p / "leaf.txt");

        Iter it;
        ASSERT_EQ(it.open(view(p), xtd::allocators::AllocatorDefault()), Iter::CreateResult::Ok);
        EXPECT_FALSE(it.isEnd());
    }

    TEST_F(DirectoryIteratorTest, LongPathThatDoesNotExistFails) {
        const stdfs::path p = makeLongDirectory(root, 1500); // never created
        Iter it;
        EXPECT_NE(it.open(view(p)), Iter::CreateResult::Ok);
        EXPECT_TRUE(it.isEnd());
    }

#if !defined(XTD_PLATFORM_WINDOWS)
    TEST_F(DirectoryIteratorTest, OpenThroughSymlinkToDirectory) {
        const auto target = root / "target";
        const auto link = root / "link";
        stdfs::create_directory(target);
        touch(target / "inside.txt");
        std::error_code ec;
        stdfs::create_directory_symlink(target, link, ec);
        if(ec) GTEST_SKIP() << "Cannot create symlinks here: " << ec.message();

        const auto names = listNames(link);
        ASSERT_EQ(names.size(), 1u);
        EXPECT_EQ(names[0], NativeString("inside.txt"));
    }

    TEST_F(DirectoryIteratorTest, BackslashInNameIsOrdinaryOnPosix) {
        touch(root / "back\\slash.txt");
        const auto names = listNames(root);
        ASSERT_EQ(names.size(), 1u);
        EXPECT_EQ(names[0], NativeString("back\\slash.txt"));
    }

    TEST_F(DirectoryIteratorTest, UnreadableDirectoryFailsToOpen) {
        if(::geteuid() == 0) GTEST_SKIP() << "root ignores permissions";
        const auto dir = root / "locked";
        stdfs::create_directory(dir);
        std::error_code ec;
        stdfs::permissions(dir, stdfs::perms::none, ec);
        ASSERT_FALSE(ec);
        Iter it;
        EXPECT_NE(it.open(view(dir)), Iter::CreateResult::Ok);
        EXPECT_TRUE(it.isEnd());
        stdfs::permissions(dir, stdfs::perms::owner_all, ec); // so TearDown can delete it
    }
#endif

} // namespace
