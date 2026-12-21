// gtest suite for xtd::filesystem::PathViewBase<PathFlavour::Posix>
//
// Ported from the Windows suite. Expectations follow the *documented intent* in the header comments,
// so a red test == a deviation from the design. Judgement calls are marked "POLICY".
//
// POSIX differences vs. the Windows suite:
//   * char instead of wchar_t, only '/' is a separator, '\' is an ordinary filename character
//   * no root name (rootName() is always empty), no drive letters, no UNC, no verbatim/device/NT
//   * only two types: Relative and Absolute (absolute == starts with '/')
//   * the root directory is the WHOLE leading run of separators ("///a" -> root "///"), exactly two
//     leading slashes are not special
//   * normalize() collapses the leading run into a single '/', empty result of a relative path -> "./"
//   * toNative/toGeneric are plain copies
//
// The type is a NON-OWNING view: every test must keep the backing string alive for as long as the view
// (and every sub-view it returns) is used. The P() helpers enforce this:
// P(std::string&&) is deleted, so `P(S(x.normalize()))`-style dangling views fail to compile.
//
// Tips:
//   * Run under ASan/UBSan (empty views, normalize() writes straight into a caller-provided Span).
//   * Bisect with --gtest_filter, e.g.  --gtest_filter=PosixNormalize*:-*Empty*

#include <gtest/gtest.h>

#include <string>
#include <type_traits>
#include <vector>

// TODO: adjust to the real header names
#include "xtd/filesystem/PathView.h"
#include "xtd/containers/StringView.h"
#include "xtd/containers/Span.h"

namespace {

using xtd::filesystem::PathFlavour;
using PathView = xtd::filesystem::PathViewBase<PathFlavour::Posix>;
using PType    = PathView::Type;

// --- construction helpers (lifetime-safe) ----------------------------------

// For string literals and named buffers (must outlive the returned view)
PathView P(const char* s) { return PathView(xtd::containers::StringView(s)); }
// For named std::string lvalues
PathView P(const std::string& s) { return P(s.c_str()); }
// Temporaries would dangle immediately
PathView P(std::string&&) = delete;

template<class T>
std::string S(const T& s) { return std::string(s.data(), s.size()); }

// TODO: adjust if Span has a different constructor
xtd::containers::Span<char> Sp(std::string& s) { return xtd::containers::Span<char>(s.data(), s.size()); }

// --- Span-based API wrappers ------------------------------------------------

// normalize() needs size() + 1 capacity
std::string Norm(const PathView& p) {
    std::string buf(p.size() + 1, '\0');
    const auto n = p.normalize(Sp(buf));
    EXPECT_LE(n, buf.size());
    buf.resize(n);
    return buf;
}

std::string ToNative(const PathView& p) {
    std::string buf(p.size(), '\0');
    const auto n = p.toNative(Sp(buf));
    EXPECT_EQ(n, p.size());
    buf.resize(n);
    return buf;
}

std::string ToGeneric(const PathView& p) {
    std::string buf(p.size(), '\0');
    const auto n = p.toGeneric(Sp(buf));
    EXPECT_EQ(n, p.size());
    buf.resize(n);
    return buf;
}

const char* TypeName(PType t) {
    switch (t) {
        case PType::Relative: return "Relative";
        case PType::Absolute: return "Absolute";
        default:              return "<unknown>";
    }
}

// ---------------------------------------------------------------------------
// View semantics (non-owning, non-caching)
// ---------------------------------------------------------------------------

TEST(PathViewPosixView, IsCheapToCopy) {
    EXPECT_TRUE(std::is_trivially_copyable_v<PathView>);
    EXPECT_TRUE(std::is_trivially_destructible_v<PathView>);
}

TEST(PathViewPosixView, ViewsAliasTheSource) {
    std::string s = "/foo/bar.txt";
    PathView p = P(s);
    EXPECT_EQ(p.data(), s.data());
    EXPECT_EQ(p.size(), s.size());

    // every returned sub-view points into the original buffer, nothing is copied
    EXPECT_EQ(p.rootName().data(),     s.data());
    EXPECT_EQ(p.rootDirectory().data(),s.data());
    EXPECT_EQ(p.rootPath().data(),     s.data());
    EXPECT_EQ(p.parentPath().data(),   s.data());
    EXPECT_EQ(p.relativePath().data(), s.data() + 1);   // after "/"
    EXPECT_EQ(p.name().data(),         s.data() + 5);   // after "/foo/"
    EXPECT_EQ(p.stem().data(),         s.data() + 5);
    EXPECT_EQ(p.extension().data(),    s.data() + 8);   // ".txt"
}

TEST(PathViewPosixView, CopyShareTheSameBuffer) {
    std::string s = "/foo";
    PathView a = P(s);
    PathView b = a;
    EXPECT_EQ(a.data(), b.data());
    EXPECT_EQ(a.size(), b.size());
    EXPECT_EQ(a.type(), b.type());
}

TEST(PathViewPosixView, SeesMutationsOfTheBackingBuffer) {
    // non-caching: the type/root are recomputed from the current content on every query
    std::string s = "foo";
    PathView p = P(s);
    EXPECT_STREQ(TypeName(p.type()), "Relative");
    EXPECT_FALSE(p.hasRootPath());

    s = "/foo";   // may reallocate -> rebuild the view, a view never follows the string
    p = P(s);
    EXPECT_STREQ(TypeName(p.type()), "Absolute");
    EXPECT_TRUE(p.hasRootPath());

    // in-place mutation (same buffer, no reallocation) is observed without re-creating the view
    s[0] = 'f';   // "ffoo"
    EXPECT_STREQ(TypeName(p.type()), "Relative");
    EXPECT_TRUE(p.rootDirectory().empty());
}

// ---------------------------------------------------------------------------
// Default construction
// ---------------------------------------------------------------------------

TEST(PathViewPosixDefault, IsEmptyRelativeWithNoRoot) {
    PathView p;
    EXPECT_TRUE(p.empty());
    EXPECT_EQ(p.size(), 0u);
    EXPECT_STREQ(TypeName(p.type()), "Relative");
    EXPECT_TRUE(p.rootName().empty());
    EXPECT_TRUE(p.rootDirectory().empty());
    EXPECT_TRUE(p.rootPath().empty());
    EXPECT_TRUE(p.relativePath().empty());
    EXPECT_FALSE(p.hasRootPath());
    EXPECT_TRUE(p.isDir()); // empty path is treated as the current directory
}

TEST(PathViewPosixBasic, SizeAndAccess) {
    PathView p = P("/foo");
    EXPECT_EQ(p.size(), 4u);
    EXPECT_FALSE(p.empty());
    EXPECT_EQ(p[0], '/');
    EXPECT_EQ(p[1], 'f');
    EXPECT_EQ(static_cast<size_t>(p.end() - p.begin()), p.size());
}

// ---------------------------------------------------------------------------
// Type detection + root decomposition (table driven)
// ---------------------------------------------------------------------------

struct RootCase {
    const char* name;
    const char* in;
    PType       type;
    const char* rootDir;     // rootName() is always empty and has its own test
    const char* rootPath;    // == rootDir on POSIX
    const char* relative;
};

const std::vector<RootCase> kRootCases = {
    // name                 input             type             rootDir  rootPath  relative
    {"Empty",               "",               PType::Relative, "",      "",       ""},
    {"PlainRelative",       "foo/bar",        PType::Relative, "",      "",       "foo/bar"},
    {"RelativeTrailingSep", "foo/",           PType::Relative, "",      "",       "foo/"},
    {"RelativeDoubleSep",   "foo//bar",       PType::Relative, "",      "",       "foo//bar"},
    {"Rooted",              "/foo",           PType::Absolute, "/",     "/",      "foo"},
    {"RootedDeep",          "/foo/bar",       PType::Absolute, "/",     "/",      "foo/bar"},
    {"RootedTrailingSep",   "/foo/",          PType::Absolute, "/",     "/",      "foo/"},
    {"RootOnly",            "/",              PType::Absolute, "/",     "/",      ""},
    // the root directory is the whole leading run of separators
    {"TwoLeadingSeps",      "//foo",          PType::Absolute, "//",    "//",     "foo"},
    {"TwoLeadingSepsOnly",  "//",             PType::Absolute, "//",    "//",     ""},
    {"ThreeLeadingSeps",    "///foo/bar",     PType::Absolute, "///",   "///",    "foo/bar"},
    {"ManyLeadingSepsOnly", "/////",          PType::Absolute, "/////", "/////",  ""},
    {"InnerRunNotRoot",     "/foo//bar",      PType::Absolute, "/",     "/",      "foo//bar"},
    // '\' is an ordinary character
    {"BackslashRooted",     "\\foo",          PType::Relative, "",      "",       "\\foo"},
    {"BackslashUNCLike",    "\\\\server\\s",  PType::Relative, "",      "",       "\\\\server\\s"},
    {"BackslashAfterSlash", "/\\foo",         PType::Absolute, "/",     "/",      "\\foo"},
    // no drives / no UNC / no verbatim
    {"WindowsDriveIsName",  "C:/foo",         PType::Relative, "",      "",       "C:/foo"},
    {"WindowsDriveBack",    "C:\\foo",        PType::Relative, "",      "",       "C:\\foo"},
    {"WindowsDriveOnly",    "C:",             PType::Relative, "",      "",       "C:"},
    {"VerbatimLikeIsPlain", "//?/C:/a",       PType::Absolute, "//",    "//",     "?/C:/a"},
    {"NTLikeIsRelative",    "\\??\\C:\\a",    PType::Relative, "",      "",       "\\??\\C:\\a"},
};

class PosixRootTable : public ::testing::TestWithParam<RootCase> {};

TEST_P(PosixRootTable, Type) {
    const auto& c = GetParam();
    PathView p = P(c.in);
    EXPECT_STREQ(TypeName(p.type()), TypeName(c.type)) << "input: " << ::testing::PrintToString(std::string(c.in));
    EXPECT_EQ(p.isAbsolute(), c.type == PType::Absolute);
    EXPECT_EQ(p.isRelative(), c.type == PType::Relative);
}

TEST_P(PosixRootTable, RootParts) {
    const auto& c = GetParam();
    PathView p = P(c.in);
    SCOPED_TRACE(::testing::PrintToString(std::string(c.in)));
    EXPECT_TRUE(p.rootName().empty());
    EXPECT_FALSE(p.hasRootName());
    EXPECT_EQ(S(p.rootDirectory()), std::string(c.rootDir));
    EXPECT_EQ(S(p.rootPath()),      std::string(c.rootPath));
    EXPECT_EQ(S(p.relativePath()),  std::string(c.relative));
}

TEST_P(PosixRootTable, RootNameAndDirPair) {
    const auto& c = GetParam();
    PathView p = P(c.in);
    SCOPED_TRACE(::testing::PrintToString(std::string(c.in)));
    auto pr = p.rootNameAndDir();
    EXPECT_TRUE(pr.first.empty());
    EXPECT_EQ(S(pr.second), std::string(c.rootDir));
}

TEST_P(PosixRootTable, RootPathAndRelativePathPartitionTheInput) {
    // rootPath + relativePath must always reconstruct the original, contiguously
    const auto& c = GetParam();
    PathView p = P(c.in);
    SCOPED_TRACE(::testing::PrintToString(std::string(c.in)));
    EXPECT_EQ(S(p.rootPath()) + S(p.relativePath()), std::string(c.in));
}

TEST_P(PosixRootTable, HintOverloadsAgree) {
    const auto& c = GetParam();
    PathView p = P(c.in);
    const auto info = p.getRootInfo();
    SCOPED_TRACE(::testing::PrintToString(std::string(c.in)));
    EXPECT_EQ(S(p.rootNameHint(info)),      S(p.rootName()));
    EXPECT_EQ(S(p.rootDirectoryHint(info)), S(p.rootDirectory()));
    EXPECT_EQ(S(p.rootPathHint(info)),      S(p.rootPath()));
    EXPECT_EQ(S(p.relativePathHint(info)),  S(p.relativePath()));
    EXPECT_EQ(S(p.parentPathHint(info)),    S(p.parentPath()));
    EXPECT_EQ(S(p.nameHint(info)),          S(p.name()));
}

INSTANTIATE_TEST_SUITE_P(Posix, PosixRootTable, ::testing::ValuesIn(kRootCases),
    [](const ::testing::TestParamInfo<RootCase>& i) { return std::string(i.param.name); });

// ---------------------------------------------------------------------------
// normalize(Span<char> dst) -> written count
// ---------------------------------------------------------------------------

struct NormCase {
    const char* name;
    const char* in;
    const char* out;
};

const std::vector<NormCase> kNormCases = {
    // ---- separators ------------------------------------------------------
    {"Sep_Empty",                 "",                        ""},
    {"Sep_PlainName",             "foo",                     "foo"},
    {"Sep_Kept",                  "foo/bar",                 "foo/bar"},
    {"Sep_CollapseDouble",        "foo//bar",                "foo/bar"},
    {"Sep_CollapseTriple",        "foo///bar",               "foo/bar"},
    {"Sep_CollapseMany",          "a////////b",              "a/b"},
    {"Sep_TrailingOne",           "foo/",                    "foo/"},
    {"Sep_TrailingMany",          "foo///",                  "foo/"},
    {"Sep_TrailingMultiComp",     "a/b/c/",                  "a/b/c/"},
    {"Sep_MultiComponent",        "a/b/c",                   "a/b/c"},
    {"Sep_MultiComponentDouble",  "a//b///c//",              "a/b/c/"},

    // ---- backslash is an ordinary character -------------------------------
    {"Back_Kept",                 "foo\\bar",                "foo\\bar"},
    {"Back_NotASeparator",        "foo\\\\bar",              "foo\\\\bar"},
    {"Back_NotCollapsed",         "a\\\\\\b",                "a\\\\\\b"},
    {"Back_DotDotIsAName",        "a\\..\\b",                "a\\..\\b"},
    {"Back_DotIsAName",           ".\\foo",                  ".\\foo"},
    {"Back_Trailing",             "foo\\",                   "foo\\"},
    {"Back_AfterSlash",           "a/\\b",                   "a/\\b"},
    {"Back_Leading",              "\\foo",                   "\\foo"},
    {"Back_DoubleLeading",        "\\\\server\\share",       "\\\\server\\share"},
    {"Back_DotDotNameWithSlash",  "a\\../b",                 "a\\../b"},   // component "a\.." is a normal name
    {"Back_DotDotCompBetween",    "a\\/../b",                "b"},         // components "a\" , ".." , "b"

    // ---- "." -------------------------------------------------------------
    {"Dot_Alone",                 ".",                       "./"},
    {"Dot_AloneSlash",            "./",                      "./"},
    {"Dot_Twice",                 "./.",                     "./"},
    {"Dot_Leading",               "./foo",                   "foo"},
    {"Dot_LeadingMany",           "././foo",                 "foo"},
    {"Dot_Inner",                 "foo/./bar",               "foo/bar"},
    {"Dot_InnerMultiSep",         "foo//.//bar",             "foo/bar"},
    {"Dot_Trailing",              "foo/.",                   "foo/"},
    {"Dot_TrailingSlash",         "foo/./",                  "foo/"},
    {"Dot_NamesAreNotDots",       "foo/.hidden/...",         "foo/.hidden/..."},
    {"Dot_DotDotX",               "foo/..bar",               "foo/..bar"},

    // ---- ".." in relative paths -----------------------------------------
    {"DotDot_Alone",              "..",                      "../"},
    {"DotDot_AloneSlash",         "../",                     "../"},
    {"DotDot_Leading",            "../foo",                  "../foo"},
    {"DotDot_LeadingTwice",       "../../foo",               "../../foo"},
    {"DotDot_OnlyTwice",          "../..",                   "../../"},
    {"DotDot_Inner",              "a/../b",                  "b"},
    {"DotDot_InnerDeep",          "a/b/../c",                "a/c"},
    {"DotDot_InnerTwo",           "a/b/../../c",             "c"},
    {"DotDot_TrailingPops",       "foo/..",                  "./"},
    {"DotDot_TrailingPopsSlash",  "foo/../",                 "./"},
    {"DotDot_TrailingPopsDeep",   "a/b/../..",               "./"},
    {"DotDot_TrailingKeepsParent","foo/bar/..",              "foo/"},
    {"DotDot_TrailingKeepsSlash", "foo/bar/../",             "foo/"},
    {"DotDot_EscapesAfterPop",    "a/../..",                 "../"},
    {"DotDot_EscapesInMiddle",    "a/../../b",               "../b"},
    {"DotDot_MultiSep",           "foo//..//bar",            "bar"},
    {"DotDot_WithDotBetween",     "a/./../b",                "b"},
    {"DotDot_DotAfterwards",      "a/b/./..",                "a/"},
    {"DotDot_PopThenPop",         "a/../b/..",               "./"},
    {"DotDot_AfterLeadingDotDot", "../a/..",                 "../"},
    {"DotDot_AfterLeadingDotDot2","../a/../b",               "../b"},
    {"DotDot_DontPopDotDot",      "../../a/..",              "../../"},

    // ---- rooted / absolute ----------------------------------------------
    {"Root_Only",                 "/",                       "/"},
    {"Root_OnlyTwo",              "//",                      "/"},     // two leading slashes are not special
    {"Root_OnlyMany",             "/////",                   "/"},
    {"Root_Simple",               "/foo",                    "/foo"},
    {"Root_TwoLeading",           "//foo",                   "/foo"},
    {"Root_ManyLeadingAndInner",  "///foo//bar",             "/foo/bar"},
    {"Root_Dot",                  "/.",                      "/"},
    {"Root_DotSlash",             "/./",                     "/"},
    {"Root_DotInner",             "/./foo",                  "/foo"},
    {"Root_DotDotPops",           "/foo/..",                 "/"},
    {"Root_DotDotPopsThenAppend", "/foo/../bar",             "/bar"},
    {"Root_DotDotMiddle",         "/a/../b",                 "/b"},
    {"Root_DotDotDeep",           "/a/b/../../c",            "/c"},
    {"Root_DotDotCantClimb",      "/..",                     "/"},
    {"Root_DotDotCantClimbTwice", "/../..",                  "/"},
    {"Root_DotDotCantClimbName",  "/../foo",                 "/foo"},
    {"Root_DotDotCantClimbMany",  "//../../foo",             "/foo"},
    {"Root_DotDotOvershoot",      "/a/b/../../..",           "/"},
    {"Root_DotDotOvershootName",  "/a/../../b",              "/b"},
    {"Root_TrailingSlashKept",    "/foo/bar/",               "/foo/bar/"},
    {"Root_TrailingManySlashes",  "/foo/bar///",             "/foo/bar/"},
    {"Root_TrailingDotDotKeepsDir","/foo/bar/..",            "/foo/"},
    {"Root_TrailingDotKeepsDir",  "/foo/bar/.",              "/foo/bar/"},
    {"Root_NeverBecomesDotSlash", "/a/..",                   "/"},     // rooted: "./" is only for relative paths

    // ---- paths that look like Windows paths are just relative names ------
    {"Win_DriveIsAName",          "C:/foo",                  "C:/foo"},
    {"Win_DriveOnly",             "C:",                      "C:"},
    {"Win_DriveDotDotPopsIt",     "C:/..",                   "./"},    // "C:" is an ordinary component
    {"Win_DriveInnerDotDot",      "C:/foo/../bar",           "C:/bar"},
    {"Win_DriveDotDotNoSep",      "C:..",                    "C:.."},  // single component "C:.."
    {"Win_UNCLikeCollapses",      "//server/share",          "/server/share"},
    {"Win_UNCLikeDotDot",         "//server/share/..",       "/server/"},
    {"Win_VerbatimLikeNotLiteral","//?/C:/a/../b",           "/?/C:/b"},
};

class PosixNormalizeTable : public ::testing::TestWithParam<NormCase> {};

TEST_P(PosixNormalizeTable, ProducesExpected) {
    const auto& c = GetParam();
    PathView p = P(c.in);
    std::string got = Norm(p);
    EXPECT_EQ(got, std::string(c.out))
        << "input:    " << ::testing::PrintToString(std::string(c.in)) << "\n"
        << "type:     " << TypeName(p.type());
}

TEST_P(PosixNormalizeTable, IsIdempotent) {
    const auto& c = GetParam();
    std::string once  = Norm(P(c.in));
    std::string twice = Norm(P(once));
    EXPECT_EQ(once, twice) << "input: " << ::testing::PrintToString(std::string(c.in));
}

TEST_P(PosixNormalizeTable, NeverWritesPastSizePlusOne) {
    // normalize() only guarantees size()+1 capacity. Put a canary right behind the span.
    const auto& c = GetParam();
    PathView p = P(c.in);
    constexpr size_t kGuard = 8;
    constexpr char kCanary = '\x7E';
    std::string buf(p.size() + 1 + kGuard, kCanary);
    const auto n = p.normalize(xtd::containers::Span<char>(buf.data(), p.size() + 1));
    EXPECT_LE(n, p.size() + 1) << ::testing::PrintToString(std::string(c.in));
    for (size_t i = p.size() + 1; i < buf.size(); ++i)
        ASSERT_EQ(buf[i], kCanary) << "overrun at +" << (i - (p.size() + 1)) << " for " << ::testing::PrintToString(std::string(c.in));
}

TEST_P(PosixNormalizeTable, DoesNotTouchTheSource) {
    const auto& c = GetParam();
    std::string src = c.in;
    (void)Norm(P(src));
    EXPECT_EQ(src, std::string(c.in));
}

TEST_P(PosixNormalizeTable, TypeIsPreserved) {
    // rooted stays rooted, relative stays relative
    const auto& c = GetParam();
    PathView p = P(c.in);
    std::string normalized = Norm(p);
    EXPECT_STREQ(TypeName(P(normalized).type()), TypeName(p.type())) << ::testing::PrintToString(std::string(c.in));
}

TEST_P(PosixNormalizeTable, RootIsASingleSlashOrNothing) {
    const auto& c = GetParam();
    PathView p = P(c.in);
    std::string normalized = Norm(p);
    PathView n = P(normalized);
    if (p.isAbsolute()) EXPECT_EQ(S(n.rootDirectory()), std::string("/")) << ::testing::PrintToString(normalized);
    else                EXPECT_TRUE(n.rootDirectory().empty())            << ::testing::PrintToString(normalized);
}

TEST_P(PosixNormalizeTable, NoDoubleSeparatorsInOutput) {
    const auto& c = GetParam();
    std::string got = Norm(P(c.in));
    EXPECT_EQ(got.find("//"), std::string::npos) << ::testing::PrintToString(got);
}

TEST_P(PosixNormalizeTable, NoDotComponentsLeftInOutput) {
    // After normalisation "." never survives; ".." only survives as a *leading* run
    // of a path that has no root directory.
    const auto& c = GetParam();
    std::string normalized = Norm(P(c.in));
    PathView n = P(normalized);          // view into `normalized`, which stays alive here
    std::string rel = S(n.relativePath());
    if (!n.hasRootDirectory() && rel == "./") GTEST_SKIP() << "canonical empty result";
    size_t i = 0; bool sawNormal = false;
    while (i < rel.size()) {
        size_t j = rel.find('/', i);
        if (j == std::string::npos) j = rel.size();
        std::string comp = rel.substr(i, j - i);
        EXPECT_NE(comp, ".")  << "'.' survived in " << ::testing::PrintToString(rel);
        if (comp == "..") {
            EXPECT_FALSE(sawNormal) << "'..' after a normal component in " << ::testing::PrintToString(rel);
            EXPECT_FALSE(n.hasRootDirectory()) << "'..' survived under a root directory in " << ::testing::PrintToString(rel);
        } else if (!comp.empty()) {
            sawNormal = true;
        }
        i = j + 1;
    }
}

INSTANTIATE_TEST_SUITE_P(Posix, PosixNormalizeTable, ::testing::ValuesIn(kNormCases),
    [](const ::testing::TestParamInfo<NormCase>& i) { return std::string(i.param.name); });

// ---- non-table normalize tests ---------------------------------------------

TEST(PosixNormalizeMisc, EmptyWritesNothingAndNeedsNoCapacity) {
    PathView p = P("");
    std::string buf;   // zero capacity is fine for an empty path
    EXPECT_EQ(p.normalize(Sp(buf)), 0u);
}

TEST(PosixNormalizeMisc, DestinationMayBeExactlySizePlusOne) {
    // worst case growth: "." -> "./" and ".." -> "../"
    std::string dstBuf(2, '?');   // size() + 1 for "."
    PathView p = P(".");
    auto n = p.normalize(Sp(dstBuf));
    EXPECT_EQ(n, 2u);
    EXPECT_EQ(dstBuf, std::string("./"));

    std::string dstBuf2(3, '?');  // size() + 1 for ".."
    PathView p2 = P("..");
    auto n2 = p2.normalize(Sp(dstBuf2));
    EXPECT_EQ(n2, 3u);
    EXPECT_EQ(dstBuf2, std::string("../"));
}

TEST(PosixNormalizeMisc, ReturnValueIsTheWrittenLength) {
    std::string dstBuf(32, '?');
    PathView p = P("a//b/./c");
    auto n = p.normalize(Sp(dstBuf));
    EXPECT_EQ(std::string(dstBuf.data(), n), std::string("a/b/c"));
    EXPECT_LT(n, dstBuf.size());
}

TEST(PosixNormalizeMisc, DeepStackOfDotDot) {
    std::string in;
    for (int i = 0; i < 100; ++i) in += "d" + std::to_string(i) + "/";
    for (int i = 0; i < 100; ++i) in += "../";
    EXPECT_EQ(Norm(P(in)), std::string("./"));
}

TEST(PosixNormalizeMisc, DeepStackThenOneMoreDotDot) {
    std::string in = "x/";
    for (int i = 0; i < 1; ++i) in += "d/";
    for (int i = 0; i < 2; ++i) in += "../";
    in += "../y";
    EXPECT_EQ(Norm(P(in)), std::string("../y"));
}

TEST(PosixNormalizeMisc, DeepRootedStackThenOvershoot) {
    std::string in = "/";
    for (int i = 0; i < 30; ++i) in += "d/";
    for (int i = 0; i < 40; ++i) in += "../";
    in += "z";
    EXPECT_EQ(Norm(P(in)), std::string("/z"));
}

TEST(PosixNormalizeMisc, LongRunsOfSeparators) {
    std::string in = std::string(500, '/') + "a" + std::string(500, '/') + "b" + std::string(500, '/');
    EXPECT_EQ(Norm(P(in)), std::string("/a/b/"));
}

// Growth guard: only "." -> "./" and ".." -> "../" may grow the string (by exactly 1).
// Run under ASan.
TEST(PosixNormalizeMisc, GrowthIsAtMostOne) {
    for (const char* in : {".", "..", "./", "../", "./.", "../..", "/.", "/..", "C:.", "C:..", "a/..", "./a/.."}) {
        std::string out = Norm(P(in));
        EXPECT_LE(out.size(), std::string(in).size() + 1) << ::testing::PrintToString(std::string(in));
    }
}

TEST(PosixNormalizeMisc, NormalizeOfNormalizedIsSameBytes) {
    for (const char* in : {"/", "/a", "/a/b/", "a", "a/b", "./", "../", "../a", "../../a/"}) {
        EXPECT_EQ(Norm(P(in)), std::string(in)) << ::testing::PrintToString(std::string(in));
    }
}

// ---------------------------------------------------------------------------
// toNative / toGeneric: both are plain copies on POSIX (Span of size() elements)
// ---------------------------------------------------------------------------

TEST(PathViewPosixConvert, ToNativeIsACopy) {
    EXPECT_EQ(ToNative(P("a/b//c/")), std::string("a/b//c/"));  // no collapsing
}

TEST(PathViewPosixConvert, ToGenericIsACopy) {
    EXPECT_EQ(ToGeneric(P("a/b//c/")), std::string("a/b//c/"));
}

TEST(PathViewPosixConvert, BackslashesAreNeverTouched) {
    EXPECT_EQ(ToNative(P("a\\b/c\\\\d")),  std::string("a\\b/c\\\\d"));
    EXPECT_EQ(ToGeneric(P("a\\b/c\\\\d")), std::string("a\\b/c\\\\d"));
}

TEST(PathViewPosixConvert, EmptyPath) {
    EXPECT_TRUE(ToNative(P("")).empty());
    EXPECT_TRUE(ToGeneric(P("")).empty());
}

TEST(PathViewPosixConvert, RootRunIsKept) {
    EXPECT_EQ(ToNative(P("///a")),  std::string("///a"));
    EXPECT_EQ(ToGeneric(P("///a")), std::string("///a"));
}

TEST(PathViewPosixConvert, NativeAndGenericAreIdentical) {
    for (const char* in : {"", "/", "//", "a", "/a/b", "a\\b", "C:/x", "../a/./b//"}) {
        EXPECT_EQ(ToNative(P(in)), ToGeneric(P(in))) << ::testing::PrintToString(std::string(in));
        EXPECT_EQ(ToNative(P(in)), std::string(in))  << ::testing::PrintToString(std::string(in));
    }
}

TEST(PathViewPosixConvert, ConvertDoesNotTouchTheSource) {
    std::string src = "a/b\\c";
    (void)ToNative(P(src));
    (void)ToGeneric(P(src));
    EXPECT_EQ(src, std::string("a/b\\c"));
}

TEST(PathViewPosixConvert, DoesNotWritePastSize) {
    constexpr size_t kGuard = 8;
    constexpr char kCanary = '\x7E';
    PathView p = P("/foo/bar");
    for (int which = 0; which < 2; ++which) {
        std::string buf(p.size() + kGuard, kCanary);
        xtd::containers::Span<char> sp(buf.data(), p.size());
        const auto n = which == 0 ? p.toNative(sp) : p.toGeneric(sp);
        EXPECT_EQ(n, p.size());
        for (size_t i = p.size(); i < buf.size(); ++i) ASSERT_EQ(buf[i], kCanary);
    }
}

// ---------------------------------------------------------------------------
// isDir
// ---------------------------------------------------------------------------

TEST(PathViewPosixIsDir, Cases) {
    EXPECT_TRUE (P("/foo/").isDir());
    EXPECT_TRUE (P("foo/").isDir());
    EXPECT_TRUE (P("/").isDir());
    EXPECT_TRUE (P("//").isDir());       // root directory run
    EXPECT_TRUE (P("///").isDir());
    EXPECT_TRUE (P("foo//").isDir());
    EXPECT_FALSE(P("/foo").isDir());
    EXPECT_FALSE(P("foo").isDir());
    EXPECT_TRUE (P("").isDir());         // empty path is the current directory
    EXPECT_FALSE(P("foo\\").isDir());    // '\' is not a separator
    EXPECT_FALSE(P("C:").isDir());
}

// ---------------------------------------------------------------------------
// parentPath / name / stem / extension
// ---------------------------------------------------------------------------

struct NameCase {
    const char* name;
    const char* in;
    const char* parent;
    const char* fileName;
    const char* stem;
    const char* ext;       // last extension
    const char* allExt;    // from first '.' of the name
    const char* stemAll;   // up to first '.'
};

const std::vector<NameCase> kNameCases = {
    // name          input                parent        name         stem        ext      allExt        stemAll
    {"Simple",       "/foo/bar.txt",      "/foo",       "bar.txt",   "bar",      ".txt",  ".txt",       "bar"},
    {"MultiExt",     "/d/a.tar.gz",       "/d",         "a.tar.gz",  "a.tar",    ".gz",   ".tar.gz",    "a"},
    {"NoExt",        "/d/file",           "/d",         "file",      "file",     "",      "",           "file"},
    {"RelativeName", "file.txt",          "",           "file.txt",  "file",     ".txt",  ".txt",       "file"},
    {"RelativeDir",  "dir/file.txt",      "dir",        "file.txt",  "file",     ".txt",  ".txt",       "file"},
    {"RelativeDeep", "a/b/c.txt",         "a/b",        "c.txt",     "c",        ".txt",  ".txt",       "c"},
    {"DotInDirOnly", "/foo.d/file",       "/foo.d",     "file",      "file",     "",      "",           "file"},
    {"DirectoryTrailingSep", "/foo/bar/", "/foo/bar",   "",          "",         "",      "",           ""},
    {"RelDirTrailingSep", "foo/bar/",     "foo/bar",    "",          "",         "",      "",           ""},
    {"DirUnderRoot", "/foo",              "/",          "foo",       "foo",      "",      "",           "foo"},
    {"RootOnly",     "/",                 "/",          "",          "",         "",      "",           ""},
    // POLICY (pathlib / std::filesystem style): a leading dot is part of the stem, not an extension
    {"Dotfile",      "/d/.bashrc",        "/d",         ".bashrc",   ".bashrc",  "",      "",           ".bashrc"},

    // ---- parentPath edge cases: root is never trimmed, it is a fixed point
    {"SlashOnly",    "/",                 "/",          "",          "",         "",      "",           ""},
    {"CollapseSeps", "a//b",              "a",          "b",         "b",        "",      "",           "b"},
    {"RelOneName",   "a",                 "",           "a",         "a",        "",      "",           "a"},
    {"TwoLeading",   "//a",               "//",         "a",         "a",        "",      "",           "a"},
    {"TwoLeadingOnly","//",               "//",         "",          "",         "",      "",           ""},
    {"ThreeLeading", "///a",              "///",        "a",         "a",        "",      "",           "a"},
    {"ThreeLeadingOnly","///",            "///",        "",          "",         "",      "",           ""},
    {"ThreeLeadingDeep","///a/b",         "///a",       "b",         "b",        "",      "",           "b"},
    {"InnerRunDeep", "/a//b",             "/a",         "b",         "b",        "",      "",           "b"},

    // ---- '\' and drive-like text are ordinary name characters
    {"BackslashName","a\\b",              "",           "a\\b",      "a\\b",     "",      "",           "a\\b"},
    {"BackslashExt", "a\\b.txt",          "",           "a\\b.txt",  "a\\b",     ".txt",  ".txt",       "a\\b"},
    {"BackslashDir", "dir/a\\b.txt",      "dir",        "a\\b.txt",  "a\\b",     ".txt",  ".txt",       "a\\b"},
    {"BackslashTrailing","a\\",           "",           "a\\",       "a\\",      "",      "",           "a\\"},
    {"WinAbsIsRelName","C:\\foo\\bar.txt","",           "C:\\foo\\bar.txt","C:\\foo\\bar",".txt",".txt","C:\\foo\\bar"},
    {"DriveLikeName","C:",                "",            "C:",       "C:",       "",      "",           "C:"},
    {"DriveLikeDeep","C:/a",              "C:",         "a",         "a",        "",      "",           "a"},
};

class PosixNameTable : public ::testing::TestWithParam<NameCase> {};

TEST_P(PosixNameTable, ParentPath)     { EXPECT_EQ(S(P(GetParam().in).parentPath()),     std::string(GetParam().parent)); }
TEST_P(PosixNameTable, Name)           { EXPECT_EQ(S(P(GetParam().in).name()),           std::string(GetParam().fileName)); }
TEST_P(PosixNameTable, Stem)           { EXPECT_EQ(S(P(GetParam().in).stem()),           std::string(GetParam().stem)); }
TEST_P(PosixNameTable, Extension)      { EXPECT_EQ(S(P(GetParam().in).extension()),      std::string(GetParam().ext)); }
TEST_P(PosixNameTable, AllExtensions)  { EXPECT_EQ(S(P(GetParam().in).allExtensions()),  std::string(GetParam().allExt)); }
TEST_P(PosixNameTable, StemBeforeAll)  { EXPECT_EQ(S(P(GetParam().in).stemBeforeAll()),  std::string(GetParam().stemAll)); }

TEST_P(PosixNameTable, ParentOfRootIsAFixedPoint) {
    // if the relative part is empty the parent is the path itself (root is never trimmed)
    PathView p = P(GetParam().in);
    if (p.hasRelativePath()) GTEST_SKIP() << "only for root-only paths";
    EXPECT_EQ(S(p.parentPath()), S(p));
}

TEST_P(PosixNameTable, HasPredicatesAreConsistent) {
    PathView p = P(GetParam().in);
    EXPECT_EQ(p.hasName(),       !std::string(GetParam().fileName).empty());
    EXPECT_EQ(p.hasStem(),       !std::string(GetParam().stem).empty());
    EXPECT_EQ(p.hasExtension(),  !std::string(GetParam().ext).empty());
    EXPECT_EQ(p.hasParentPath(), !std::string(GetParam().parent).empty());
}

TEST_P(PosixNameTable, SubViewsAreContiguousSlicesOfTheSource) {
    const auto& c = GetParam();
    std::string s = c.in;
    PathView p = P(s);
    for (auto v : {p.parentPath(), p.name(), p.stem(), p.extension(), p.allExtensions(), p.stemBeforeAll(), p.rootPath(), p.relativePath()}) {
        if (v.empty()) continue;
        EXPECT_GE(v.data(), s.data())                   << ::testing::PrintToString(s);
        EXPECT_LE(v.data() + v.size(), s.data() + s.size()) << ::testing::PrintToString(s);
    }
}

INSTANTIATE_TEST_SUITE_P(Posix, PosixNameTable, ::testing::ValuesIn(kNameCases),
    [](const ::testing::TestParamInfo<NameCase>& i) { return std::string(i.param.name); });

TEST(PathViewPosixParent, WalkingUpTerminatesAtTheRoot) {
    // repeated parentPath() converges on a fixed point: "" for relative, the root path otherwise
    const struct { const char* in; const char* fixed; } cases[] = {
        { "a/b/c",       ""     },
        { "a//b//c",     ""     },
        { "/a/b/c",      "/"    },
        { "//a/b",       "//"   },
        { "///a/b",      "///"  },
        { "/a//b",       "/"    },
        { "a\\b/c",      ""     },
    };
    for (const auto& c : cases) {
        SCOPED_TRACE(::testing::PrintToString(std::string(c.in)));
        PathView p = P(c.in);
        // views are cheap: just re-view the result, it points into the same buffer
        for (int guard = 0; guard < 16; ++guard) {
            PathView next = PathView(p.parentPath());
            if (next.size() == p.size()) break;
            p = next;
        }
        EXPECT_EQ(S(p), std::string(c.fixed));
    }
}

TEST(PathViewPosixHas, RootPredicates) {
    PathView abs = P("/foo");
    EXPECT_FALSE(abs.hasRootName());           // never on POSIX
    EXPECT_TRUE (abs.hasRootDirectory());
    EXPECT_TRUE (abs.hasRootPath());
    EXPECT_TRUE (abs.hasRelativePath());

    PathView rel = P("foo");
    EXPECT_FALSE(rel.hasRootName());
    EXPECT_FALSE(rel.hasRootDirectory());
    EXPECT_FALSE(rel.hasRootPath());
    EXPECT_TRUE (rel.hasRelativePath());

    PathView root = P("/");
    EXPECT_FALSE(root.hasRootName());
    EXPECT_TRUE (root.hasRootDirectory());
    EXPECT_TRUE (root.hasRootPath());
    EXPECT_FALSE(root.hasRelativePath());

    PathView multi = P("///");
    EXPECT_TRUE (multi.hasRootPath());
    EXPECT_FALSE(multi.hasRelativePath());

    PathView drive = P("C:");   // just a name
    EXPECT_FALSE(drive.hasRootName());
    EXPECT_FALSE(drive.hasRootPath());
    EXPECT_TRUE (drive.hasRelativePath());

    PathView empty = P("");
    EXPECT_FALSE(empty.hasRootName());
    EXPECT_FALSE(empty.hasRootPath());
    EXPECT_FALSE(empty.hasRelativePath());
}

// ---------------------------------------------------------------------------
// Edge cases around type detection
// ---------------------------------------------------------------------------

struct TypeCase {
    const char* name;
    const char* in;
    PType       type;
};

const std::vector<TypeCase> kTypeCases = {
    {"Empty",                    "",               PType::Relative},
    {"Name",                     "foo",            PType::Relative},
    {"Dot",                      ".",              PType::Relative},
    {"DotSlash",                 "./",             PType::Relative},
    {"DotDotSlash",              "../",            PType::Relative},
    {"DotDotSlashName",          "../foo",         PType::Relative},
    {"Slash",                    "/",              PType::Absolute},
    {"SlashName",                "/foo",           PType::Absolute},
    {"TwoSlashes",               "//",             PType::Absolute},
    {"TwoSlashesName",           "//foo",          PType::Absolute},
    {"ThreeSlashes",             "///",            PType::Absolute},
    {"ThreeSlashesName",         "///foo",         PType::Absolute},
    {"SlashDot",                 "/.",             PType::Absolute},
    {"SlashDotDot",              "/..",            PType::Absolute},
    {"SeparatorAfterName",       "foo/",           PType::Relative},
    {"SeparatorInsideRelative",  "foo//bar",       PType::Relative},
    {"BackslashRooted",          "\\foo",          PType::Relative},   // '\' is not a separator
    {"BackslashDouble",          "\\\\server\\s",  PType::Relative},
    {"BackslashThenSlash",       "\\/foo",         PType::Relative},   // first char decides
    {"SlashThenBackslash",       "/\\foo",         PType::Absolute},
    {"WindowsDrive",             "C:/foo",         PType::Relative},
    {"WindowsDriveRoot",         "C:\\",           PType::Relative},
    {"WindowsUNCLike",           "//server/share", PType::Absolute},   // no UNC concept, ordinary root run
    {"WindowsVerbatimLike",      "//?/C:/foo",     PType::Absolute},
    {"WindowsDeviceLike",        "//./COM1",       PType::Absolute},
    {"WindowsNTLike",            "\\??\\C:\\foo",  PType::Relative},
    {"Utf8Name",                 "\xD0\xBF\xD1\x83\xD1\x82\xD1\x8C", PType::Relative},   // "путь"
    {"Utf8Rooted",               "/\xD0\xBF\xD1\x83\xD1\x82\xD1\x8C", PType::Absolute},
};

class PosixTypeTable : public ::testing::TestWithParam<TypeCase> {};

TEST_P(PosixTypeTable, Type) {
    const auto& c = GetParam();
    EXPECT_STREQ(TypeName(P(c.in).type()), TypeName(c.type)) << ::testing::PrintToString(std::string(c.in));
}

INSTANTIATE_TEST_SUITE_P(Posix, PosixTypeTable, ::testing::ValuesIn(kTypeCases),
    [](const ::testing::TestParamInfo<TypeCase>& i) { return std::string(i.param.name); });

TEST(PathViewPosixType, ShortInputsDoNotReadOutOfBounds) {
    // 0, 1 and 2 character paths hit the front()/operator[] code paths: run under ASan
    for (const char* in : {"", "a", "C", ":", "C:", "\\", "/", "\\\\", "//", "\\\\a", "///", "."}) {
        PathView p = P(in);
        (void)p.type();
        (void)p.rootName();
        (void)p.rootDirectory();
        (void)p.rootPath();
        (void)p.relativePath();
        (void)p.parentPath();
        (void)p.name();
        (void)p.stem();
        (void)p.extension();
        (void)p.isDir();
        SUCCEED() << ::testing::PrintToString(std::string(in));
    }
}

TEST(PathViewPosixType, IsUnaffectedByEmbeddedNul) {
    // the view has an explicit length, it is not a C string
    const char raw[] = "/a\0/b";
    PathView p = PathView(xtd::containers::StringView(raw, sizeof(raw) - 1));
    EXPECT_EQ(p.size(), 5u);
    EXPECT_STREQ(TypeName(p.type()), "Absolute");
    EXPECT_EQ(S(p.name()), std::string("b"));
}

// ---------------------------------------------------------------------------
// startsWith / endsWith : component-wise, not character-wise
// ---------------------------------------------------------------------------

struct PrefixCase {
    const char* name;
    const char* path;
    const char* other;
    bool        startsWith;
    bool        endsWith;
};

const std::vector<PrefixCase> kPrefixCases = {
    // name                  path                other              starts  ends
    {"Self",                 "/foo/bar",         "/foo/bar",        true,   true},
    {"ParentDir",            "/foo/bar",         "/foo",            true,   false},
    {"ParentDirTrailingSep", "/foo/bar",         "/foo/",           true,   false},
    {"RootOnly",             "/foo/bar",         "/",               true,   false},
    {"PartialComponent",     "/foo/bar",         "/fo",             false,  false},
    {"PartialComponent2",    "/foo/bar",         "/foo/ba",         false,  false},
    {"LongerThanPath",       "/foo",             "/foo/bar",        false,  false},
    {"AbsoluteVsRelative",   "/foo/bar",         "foo",             false,  false},
    {"RelativeVsAbsolute",   "foo/bar",          "/foo",            false,  false},
    {"RepeatedSeparators",   "/foo//bar",        "/foo/bar",        true,   true},
    {"RepeatedSeparatorsOther","/foo/bar",       "/foo//bar",       true,   true},
    {"RepeatedSeparatorsPrefix","/foo//bar",     "/foo",            true,   false},
    {"Relative",             "foo/bar/baz",      "foo",             true,   false},
    {"RelativeTwo",          "foo/bar/baz",      "foo/bar",         true,   false},
    {"RelativePartial",      "foo/bar/baz",      "fo",              false,  false},
    {"EndsLastComponent",    "/foo/bar.txt",     "bar.txt",         false,  true},
    {"EndsTwoComponents",    "/foo/bar.txt",     "foo/bar.txt",     false,  true},
    {"EndsPartialComponent", "/foo/bar.txt",     "r.txt",           false,  false},
    {"EndsRepeatedSeps",     "/foo//bar.txt",    "foo/bar.txt",     false,  true},
    {"EndsEverythingButRoot","/foo/bar.txt",     "foo/bar.txt",     false,  true},
    {"EndsNoMatch",          "/foo/bar.txt",     "baz.txt",         false,  false},
    {"EmptyOtherAlways",     "/foo",             "",                true,   true},
    {"EmptyPathNonEmptyOther","",                "foo",             false,  false},

    // '\' is an ordinary character, so these are single components
    {"BackslashIsNotASep",   "/foo\\bar",        "/foo",            false,  false},
    {"BackslashEnds",        "/foo\\bar",        "bar",             false,  false},
    {"BackslashWholeName",   "/foo\\bar",        "foo\\bar",        false,  true},
    {"BackslashSelf",        "a\\b",             "a\\b",            true,   true},

    // POLICY: the whole leading run of separators is "the root directory", so run length does not matter
    {"RootRunVsSingle",      "///foo",           "/",               true,   false},
    {"RootRunVsRun",         "//foo",            "///foo",          true,   true},
    {"RootRunVsRunPrefix",   "///foo/bar",       "//foo",           true,   false},
    // POLICY: an absolute `other` can only be matched as a suffix by an equal absolute path
    {"EndsAbsoluteOther",    "/foo/bar",         "/bar",            false,  false},
};

class PosixPrefixTable : public ::testing::TestWithParam<PrefixCase> {};

TEST_P(PosixPrefixTable, StartsWith) {
    const auto& c = GetParam();
    EXPECT_EQ(P(c.path).startsWith(P(c.other)), c.startsWith)
        << ::testing::PrintToString(std::string(c.path)) << " startsWith " << ::testing::PrintToString(std::string(c.other));
}

TEST_P(PosixPrefixTable, EndsWith) {
    const auto& c = GetParam();
    EXPECT_EQ(P(c.path).endsWith(P(c.other)), c.endsWith)
        << ::testing::PrintToString(std::string(c.path)) << " endsWith " << ::testing::PrintToString(std::string(c.other));
}

INSTANTIATE_TEST_SUITE_P(Posix, PosixPrefixTable, ::testing::ValuesIn(kPrefixCases),
    [](const ::testing::TestParamInfo<PrefixCase>& i) { return std::string(i.param.name); });

TEST(PathViewPosixPrefix, EveryPathStartsAndEndsWithItself) {
    for (const char* in : {"", "/", "//", "a", "/a", "a/b/", "/a//b", "..", "./a", "a\\b"}) {
        EXPECT_TRUE(P(in).startsWith(P(in))) << ::testing::PrintToString(std::string(in));
        EXPECT_TRUE(P(in).endsWith(P(in)))   << ::testing::PrintToString(std::string(in));
    }
}

// ---------------------------------------------------------------------------
// Free function join(dst, l, r) -- same rules as std::filesystem::operator/
// ---------------------------------------------------------------------------

std::string Join(const PathView& l, const PathView& r) {
    std::string buf(l.size() + r.size() + 1, '\0');
    const auto n = xtd::filesystem::join(Sp(buf), l, r);
    EXPECT_LE(n, buf.size());
    buf.resize(n);
    return buf;
}

struct JoinCase {
    const char* name;
    const char* l;
    const char* r;
    const char* out;
};

const std::vector<JoinCase> kJoinCases = {
    {"BothRelative",          "a",       "b",        "a/b"},
    {"LeftTrailingSep",       "a/",      "b",        "a/b"},
    {"LeftRoot",              "/",       "b",        "/b"},
    {"LeftAbsolute",          "/a",      "b",        "/a/b"},
    {"LeftAbsoluteTrailing",  "/a/",     "b/c",      "/a/b/c"},
    {"RightAbsoluteWins",     "a",       "/b",       "/b"},
    {"RightAbsoluteWinsBoth", "/a",      "/b",       "/b"},
    {"RightRootWins",         "a/b",     "/",        "/"},
    {"EmptyLeft",             "",        "b",        "b"},
    {"EmptyRight",            "a",       "",         "a/"},       // POLICY: same as std::filesystem ("a" / "" == "a/")
    {"BothEmpty",             "",        "",         ""},
    {"NoNormalization",       "a",       "..",       "a/.."},
    {"NoNormalizationDot",    "a",       ".",        "a/."},
    {"RepeatedSepsKept",      "a//",     "b",        "a//b"},     // POLICY: lexical, does not collapse
    {"BackslashIsNotASep",    "a\\",     "b",        "a\\/b"},
    {"DriveLikeRightIsRelative","a",     "C:/b",     "a/C:/b"},
};

class PosixJoinTable : public ::testing::TestWithParam<JoinCase> {};

TEST_P(PosixJoinTable, ProducesExpected) {
    const auto& c = GetParam();
    EXPECT_EQ(Join(P(c.l), P(c.r)), std::string(c.out))
        << ::testing::PrintToString(std::string(c.l)) << " / " << ::testing::PrintToString(std::string(c.r));
}

TEST_P(PosixJoinTable, NeverWritesPastLPlusRPlusOne) {
    const auto& c = GetParam();
    PathView l = P(c.l), r = P(c.r);
    constexpr size_t kGuard = 8;
    constexpr char kCanary = '\x7E';
    const size_t cap = l.size() + r.size() + 1;
    std::string buf(cap + kGuard, kCanary);
    const auto n = xtd::filesystem::join(xtd::containers::Span<char>(buf.data(), cap), l, r);
    EXPECT_LE(n, cap);
    for (size_t i = cap; i < buf.size(); ++i) ASSERT_EQ(buf[i], kCanary) << "overrun at +" << (i - cap);
}

INSTANTIATE_TEST_SUITE_P(Posix, PosixJoinTable, ::testing::ValuesIn(kJoinCases),
    [](const ::testing::TestParamInfo<JoinCase>& i) { return std::string(i.param.name); });

TEST(PosixJoinMisc, UntrustedInputEscapesUnlessCheckedAfterNormalize) {
    // documented: an absolute right-hand side escapes the base, join is lexical only
    EXPECT_EQ(Join(P("/srv/data"), P("/etc/passwd")), std::string("/etc/passwd"));

    // ".." is kept verbatim, so the check has to normalize first
    std::string joined = Join(P("/srv/data"), P("../../etc/passwd"));
    EXPECT_EQ(joined, std::string("/srv/data/../../etc/passwd"));
    std::string norm = Norm(P(joined));
    EXPECT_EQ(norm, std::string("/etc/passwd"));
    EXPECT_FALSE(P(norm).startsWith(P("/srv/data")));
}

// ---------------------------------------------------------------------------
// Span-based editing helpers: replaceExtension / removeExtension / popBack / pushBack / replaceObject
// The Windows suite has no coverage for these yet, they are the same detail:: code for both flavours.
// Capacity is generous here (the exact minimum capacity is a separate contract, see the header).
// ---------------------------------------------------------------------------

template<class F>
std::string Edit(const PathView& p, size_t extra, F&& f) {
    std::string buf(p.size() + extra + 8, '\0');
    const auto n = f(p, Sp(buf));
    EXPECT_LE(n, buf.size());
    buf.resize(n);
    return buf;
}

struct EditCase {
    const char* name;
    const char* in;
    const char* replaceExt;        // replaceExtension(".new")
    const char* replaceAllExt;     // replaceAllExtensions(".new")
    const char* removeExt;
    const char* removeAllExt;
};

const std::vector<EditCase> kEditCases = {
    // name        input              replaceExt          replaceAllExt       removeExt        removeAllExt
    {"Simple",     "/d/a.txt",        "/d/a.new",         "/d/a.new",         "/d/a",          "/d/a"},
    {"MultiExt",   "/d/a.tar.gz",     "/d/a.tar.new",     "/d/a.new",         "/d/a.tar",      "/d/a"},
    {"NoExt",      "/d/a",            "/d/a.new",         "/d/a.new",         "/d/a",          "/d/a"},
    {"Relative",   "a.txt",           "a.new",            "a.new",            "a",             "a"},
    {"Dotfile",    "/d/.bashrc",      "/d/.bashrc.new",   "/d/.bashrc.new",   "/d/.bashrc",    "/d/.bashrc"},
    {"DotInDir",   "/d.x/a",          "/d.x/a.new",       "/d.x/a.new",       "/d.x/a",        "/d.x/a"},
};

class PosixEditTable : public ::testing::TestWithParam<EditCase> {};

TEST_P(PosixEditTable, ReplaceExtension) {
    const auto& c = GetParam();
    EXPECT_EQ(Edit(P(c.in), 8, [](const PathView& p, xtd::containers::Span<char> d) { return p.replaceExtension(d, xtd::containers::StringView(".new")); }),
              std::string(c.replaceExt));
}
TEST_P(PosixEditTable, ReplaceAllExtensions) {
    const auto& c = GetParam();
    EXPECT_EQ(Edit(P(c.in), 8, [](const PathView& p, xtd::containers::Span<char> d) { return p.replaceAllExtensions(d, xtd::containers::StringView(".new")); }),
              std::string(c.replaceAllExt));
}
TEST_P(PosixEditTable, RemoveExtension) {
    const auto& c = GetParam();
    EXPECT_EQ(Edit(P(c.in), 0, [](const PathView& p, xtd::containers::Span<char> d) { return p.removeExtension(d); }),
              std::string(c.removeExt));
}
TEST_P(PosixEditTable, RemoveAllExtensions) {
    const auto& c = GetParam();
    EXPECT_EQ(Edit(P(c.in), 0, [](const PathView& p, xtd::containers::Span<char> d) { return p.removeAllExtensions(d); }),
              std::string(c.removeAllExt));
}

INSTANTIATE_TEST_SUITE_P(Posix, PosixEditTable, ::testing::ValuesIn(kEditCases),
    [](const ::testing::TestParamInfo<EditCase>& i) { return std::string(i.param.name); });

TEST(PathViewPosixEdit, PopBack) {
    auto pop = [](const char* in) {
        return Edit(P(in), 0, [](const PathView& p, xtd::containers::Span<char> d) { return p.popBack(d); });
    };
    EXPECT_EQ(pop("/a/b/c"), std::string("/a/b"));
    EXPECT_EQ(pop("/a"),     std::string("/"));
    EXPECT_EQ(pop("/"),      std::string("/"));      // root is never popped
    EXPECT_EQ(pop("///"),    std::string("///"));
    EXPECT_EQ(pop("a/b"),    std::string("a"));
    EXPECT_EQ(pop("a"),      std::string(""));
}

TEST(PathViewPosixEdit, PushBack) {
    auto push = [](const char* in, const char* obj) {
        return Edit(P(in), std::string(obj).size() + 1, [obj](const PathView& p, xtd::containers::Span<char> d) {
            return p.pushBack(d, xtd::containers::StringView(obj));
        });
    };
    EXPECT_EQ(push("/a",   "b"), std::string("/a/b"));
    EXPECT_EQ(push("/a/",  "b"), std::string("/a/b"));
    EXPECT_EQ(push("/",    "b"), std::string("/b"));
    EXPECT_EQ(push("a",    "b"), std::string("a/b"));
    EXPECT_EQ(push("",     "b"), std::string("b"));
    EXPECT_EQ(push("a",    ".."), std::string("a/.."));   // lexical append, no normalization
}

TEST(PathViewPosixEdit, ReplaceObject) {
    auto repl = [](const char* in, const char* obj) {
        return Edit(P(in), std::string(obj).size() + 1, [obj](const PathView& p, xtd::containers::Span<char> d) {
            return p.replaceObject(d, xtd::containers::StringView(obj));
        });
    };
    EXPECT_EQ(repl("/a/b",   "c"),   std::string("/a/c"));
    EXPECT_EQ(repl("/a/b.x", "c.y"), std::string("/a/c.y"));
    EXPECT_EQ(repl("a",      "c"),   std::string("c"));
    EXPECT_EQ(repl("/a",     "c"),   std::string("/c"));
}

} // namespace