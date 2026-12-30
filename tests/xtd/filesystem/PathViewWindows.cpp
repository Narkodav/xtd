// gtest suite for xtd::filesystem::PathViewBase<PathFlavour::Windows>
//
// Expectations follow the *documented intent* in the header comments, not the
// current behaviour of the code, so a red test == a deviation from the design.
// Where the design is a judgement call it is marked "POLICY" in a comment.
//
// The type is a NON-OWNING view: every test below must keep the backing string
// alive for as long as the view (and every sub-view it returns) is used.
// The P() helpers enforce this: P(const wchar_t*) is meant for literals / named
// buffers, P(const std::wstring&) takes lvalues only, P(std::wstring&&) is deleted,
// so `P(W(x.normalize()))`-style dangling views fail to compile.

#include <gtest/gtest.h>

#include <string>
#include <type_traits>
#include <vector>

#include "xtd/filesystem/PathView.h"
#include "xtd/containers/StringView.h"
#include "xtd/containers/Span.h"

namespace {

using xtd::filesystem::PathFlavour;
using PathView = xtd::filesystem::PathViewBase<PathFlavour::Windows>;
using PType    = PathView::Type;

// --- construction helpers (lifetime-safe) ----------------------------------

// For string literals and named buffers (must outlive the returned view)
PathView P(const wchar_t* s) { return PathView(xtd::containers::StringViewW(s)); }
// For named std::wstring lvalues
PathView P(const std::wstring& s) { return P(s.c_str()); }
// Temporaries would dangle immediately
PathView P(std::wstring&&) = delete;

template<class T>
std::wstring W(const T& s) { return std::wstring(s.data(), s.size()); }

// TODO: adjust if Span has a different constructor
xtd::containers::Span<wchar_t> Sp(std::wstring& s) { return xtd::containers::Span<wchar_t>(s.data(), s.size()); }

// --- Span-based API wrappers ------------------------------------------------

// normalize() needs size() + 1 capacity
std::wstring Norm(const PathView& p) {
    std::wstring buf(p.size() + 1, L'\0');
    const auto n = p.normalize(Sp(buf));
    EXPECT_LE(n, buf.size());
    buf.resize(n);
    return buf;
}

std::wstring ToNative(const PathView& p) {
    std::wstring buf(p.size(), L'\0');
    const auto n = p.toNative(Sp(buf));
    EXPECT_EQ(n, p.size());
    buf.resize(n);
    return buf;
}

std::wstring ToGeneric(const PathView& p) {
    std::wstring buf(p.size(), L'\0');
    const auto n = p.toGeneric(Sp(buf));
    EXPECT_EQ(n, p.size());
    buf.resize(n);
    return buf;
}

const char* TypeName(PType t) {
    switch (t) {
        case PType::Relative: return "Relative";
        case PType::Absolute: return "Absolute";
        case PType::UNC:      return "UNC";
        case PType::Verbatim: return "Verbatim";
        case PType::DeviceNS: return "DeviceNS";
        case PType::NT:       return "NT";
        default:              return "<unknown>";
    }
}

// ---------------------------------------------------------------------------
// View semantics (non-owning, non-caching)
// ---------------------------------------------------------------------------

TEST(PathViewWinView, IsCheapToCopy) {
    EXPECT_TRUE(std::is_trivially_copyable_v<PathView>);
    EXPECT_TRUE(std::is_trivially_destructible_v<PathView>);
}

TEST(PathViewWinView, ViewsAliasTheSource) {
    std::wstring s = LR"(C:\foo\bar.txt)";
    PathView p = P(s);
    EXPECT_EQ(p.data(), s.data());
    EXPECT_EQ(p.size(), s.size());

    // every returned sub-view points into the original buffer, nothing is copied
    EXPECT_EQ(p.rootName().data(),     s.data());
    EXPECT_EQ(p.rootPath().data(),     s.data());
    EXPECT_EQ(p.parentPath().data(),   s.data());
    EXPECT_EQ(p.relativePath().data(), s.data() + 3);   // after "C:\"
    EXPECT_EQ(p.name().data(),         s.data() + 7);   // after "C:\foo\"
    EXPECT_EQ(p.stem().data(),         s.data() + 7);
    EXPECT_EQ(p.extension().data(),    s.data() + 10);  // ".txt"
}

TEST(PathViewWinView, CopyShareTheSameBuffer) {
    std::wstring s = LR"(C:\foo)";
    PathView a = P(s);
    PathView b = a;
    EXPECT_EQ(a.data(), b.data());
    EXPECT_EQ(a.size(), b.size());
    EXPECT_EQ(a.type(), b.type());
}

TEST(PathViewWinView, SeesMutationsOfTheBackingBuffer) {
    // non-caching: the type/root are recomputed from the current content on every query
    std::wstring s = L"foo";
    PathView p = P(s);
    EXPECT_STREQ(TypeName(p.type()), "Relative");
    EXPECT_FALSE(p.hasRootPath());

    s = LR"(C:\foo)";   // note: may reallocate -> rebuild the view, a view never follows the string
    p = P(s);
    EXPECT_STREQ(TypeName(p.type()), "Absolute");
    EXPECT_TRUE(p.hasRootPath());

    // in-place mutation (same buffer, no reallocation) is observed without re-creating the view
    s[0] = L'D';
    EXPECT_EQ(W(p.rootName()), std::wstring(L"D:"));
}

// ---------------------------------------------------------------------------
// Default construction
// ---------------------------------------------------------------------------

TEST(PathViewWinDefault, IsEmptyRelativeWithNoRoot) {
    // getType()/getRootInfo() read _path[0] / front() without an emptiness check
    // in a few places -> run under ASan/UBSan.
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

TEST(PathViewWinBasic, SizeAndAccess) {
    PathView p = P(LR"(C:\foo)");
    EXPECT_EQ(p.size(), 6u);
    EXPECT_FALSE(p.empty());
    EXPECT_EQ(p[0], L'C');
    EXPECT_EQ(p[2], L'\\');
    EXPECT_EQ(static_cast<size_t>(p.end() - p.begin()), p.size());
}

// ---------------------------------------------------------------------------
// Type detection + root decomposition (table driven)
// ---------------------------------------------------------------------------

struct RootCase {
    const char*    name;
    const wchar_t* in;
    PType          type;
    // nullptr == "don't check" (used for verbatim-ish prefixes where the header
    // comment and the code disagree about where rootName ends, see notes)
    const wchar_t* rootName;
    const wchar_t* rootDir;
    const wchar_t* rootPath;
    const wchar_t* relative;
};

const std::vector<RootCase> kRootCases = {
    // name               input                               type               rootName         rootDir   rootPath          relative
    {"Empty",             L"",                                PType::Relative,   L"",             L"",      L"",              L""},
    {"PlainRelative",     LR"(foo\bar)",                      PType::Relative,   L"",             L"",      L"",              LR"(foo\bar)"},
    {"RootedNoDrive",     LR"(\foo)",                         PType::Relative,   L"",             LR"(\)",  LR"(\)",          L"foo"},
    {"RootedNoDriveFwd",  L"/foo",                            PType::Relative,   L"",             L"/",     L"/",             L"foo"},
    {"DriveOnly",         L"C:",                              PType::Relative,   L"C:",           L"",      L"C:",            L""},
    {"DriveRelative",     L"C:foo",                           PType::Relative,   L"C:",           L"",      L"C:",            L"foo"},
    {"DriveRoot",         LR"(C:\)",                          PType::Absolute,   L"C:",           LR"(\)",  LR"(C:\)",        L""},
    {"DriveAbs",          LR"(C:\foo\bar)",                   PType::Absolute,   L"C:",           LR"(\)",  LR"(C:\)",        LR"(foo\bar)"},
    {"DriveAbsFwd",       L"C:/foo/bar",                      PType::Absolute,   L"C:",           L"/",     L"C:/",           L"foo/bar"},
    {"DriveLowercase",    LR"(c:\foo)",                       PType::Absolute,   L"c:",           LR"(\)",  LR"(c:\)",        L"foo"},
    {"UNC",               LR"(\\server\share\dir\file)",      PType::UNC,        LR"(\\server\share)", LR"(\)", LR"(\\server\share\)", LR"(dir\file)"},
    {"UNCFwd",            L"//server/share/dir",              PType::UNC,        L"//server/share", L"/",   L"//server/share/", L"dir"},
    {"UNCNoTrailing",     LR"(\\server\share)",               PType::UNC,        LR"(\\server\share)", L"",  LR"(\\server\share)", L""},
    {"Verbatim",          LR"(\\?\C:\a\..\b)",                PType::Verbatim,   nullptr,         nullptr,  LR"(\\?\)",       LR"(C:\a\..\b)"},
    {"DeviceNS",          LR"(\\.\COM10)",                    PType::DeviceNS,   nullptr,         nullptr,  LR"(\\.\)",       L"COM10"},
    {"NT",                LR"(\??\C:\a)",                     PType::NT,         nullptr,         nullptr,  LR"(\??\)",       LR"(C:\a)"},
};

class RootTable : public ::testing::TestWithParam<RootCase> {};

TEST_P(RootTable, Type) {
    const auto& c = GetParam();
    PathView p = P(c.in);
    EXPECT_STREQ(TypeName(p.type()), TypeName(c.type)) << "input: " << ::testing::PrintToString(std::wstring(c.in));
}

TEST_P(RootTable, RootParts) {
    const auto& c = GetParam();
    PathView p = P(c.in);
    SCOPED_TRACE(::testing::PrintToString(std::wstring(c.in)));
    if (c.rootName) { EXPECT_EQ(W(p.rootName()),      std::wstring(c.rootName)); }
    if (c.rootDir)  { EXPECT_EQ(W(p.rootDirectory()), std::wstring(c.rootDir)); }
    EXPECT_EQ(W(p.rootPath()),     std::wstring(c.rootPath));
    EXPECT_EQ(W(p.relativePath()), std::wstring(c.relative));
}

TEST_P(RootTable, RootPathAndRelativePathPartitionTheInput) {
    // rootPath + relativePath must always reconstruct the original, contiguously
    const auto& c = GetParam();
    PathView p = P(c.in);
    SCOPED_TRACE(::testing::PrintToString(std::wstring(c.in)));
    EXPECT_EQ(W(p.rootPath()) + W(p.relativePath()), std::wstring(c.in));
}

INSTANTIATE_TEST_SUITE_P(Windows, RootTable, ::testing::ValuesIn(kRootCases),
    [](const ::testing::TestParamInfo<RootCase>& i) { return std::string(i.param.name); });

// ---------------------------------------------------------------------------
// normalize(Span<wchar_t> dst) -> written count
// ---------------------------------------------------------------------------

struct NormCase {
    const char*    name;
    const wchar_t* in;
    const wchar_t* out;
    bool           verbatim = false;   // returned untouched, skip generic property tests
};

const std::vector<NormCase> kNormCases = {
    // ---- separators ------------------------------------------------------
    {"Sep_Empty",                 L"",                       L""},
    {"Sep_PlainName",             L"foo",                    L"foo"},
    {"Sep_FwdToBack",             L"foo/bar",                LR"(foo\bar)"},
    {"Sep_BackKept",              LR"(foo\bar)",             LR"(foo\bar)"},
    {"Sep_CollapseFwd",           L"foo//bar",               LR"(foo\bar)"},
    {"Sep_CollapseBackTriple",    LR"(foo\\\bar)",           LR"(foo\bar)"},
    {"Sep_CollapseMixed",         LR"(foo\/\bar)",           LR"(foo\bar)"},
    {"Sep_TrailingBack",          LR"(foo\)",                LR"(foo\)"},
    {"Sep_TrailingFwd",           L"a/b/c/",                 LR"(a\b\c\)"},
    {"Sep_TrailingMany",          L"foo///",                 LR"(foo\)"},
    {"Sep_MultiComponent",        L"a/b/c",                  LR"(a\b\c)"},

    // ---- "." -------------------------------------------------------------
    {"Dot_Alone",                 L".",                      LR"(.\)"},
    {"Dot_AloneSlash",            L"./",                     LR"(.\)"},
    {"Dot_Twice",                 L"./.",                    LR"(.\)"},
    {"Dot_Leading",               L"./foo",                  L"foo"},
    {"Dot_LeadingMany",           L"././foo",                L"foo"},
    {"Dot_Inner",                 L"foo/./bar",              LR"(foo\bar)"},
    {"Dot_InnerMultiSep",         L"foo//.//bar",            LR"(foo\bar)"},
    {"Dot_Trailing",              L"foo/.",                  LR"(foo\)"},
    {"Dot_TrailingSlash",         L"foo/./",                 LR"(foo\)"},
    {"Dot_NamesAreNotDots",       L"foo/.hidden/...",        LR"(foo\.hidden\...)"},
    {"Dot_DotDotX",               L"foo/..bar",              LR"(foo\..bar)"},

    // ---- ".." in relative paths -----------------------------------------
    {"DotDot_Alone",              L"..",                     LR"(..\)"},       // documented: ".." -> "..\"
    {"DotDot_AloneSlash",         L"../",                    LR"(..\)"},
    {"DotDot_Leading",            L"../foo",                 LR"(..\foo)"},
    {"DotDot_LeadingTwice",       L"../../foo",              LR"(..\..\foo)"},
    {"DotDot_OnlyTwice",          L"../..",                  LR"(..\..\)"},
    {"DotDot_Inner",              L"a/../b",                 L"b"},
    {"DotDot_InnerDeep",          L"a/b/../c",               LR"(a\c)"},
    {"DotDot_InnerTwo",           L"a/b/../../c",            L"c"},
    {"DotDot_TrailingPops",       L"foo/..",                 LR"(.\)"},        // everything popped -> ".\"
    {"DotDot_TrailingPopsSlash",  L"foo/../",                LR"(.\)"},
    {"DotDot_TrailingPopsDeep",   L"a/b/../..",              LR"(.\)"},
    {"DotDot_TrailingKeepsParent",L"foo/bar/..",             LR"(foo\)"},
    {"DotDot_TrailingKeepsSlash", L"foo/bar/../",            LR"(foo\)"},
    {"DotDot_EscapesAfterPop",    L"a/../..",                LR"(..\)"},
    {"DotDot_EscapesInMiddle",    L"a/../../b",              LR"(..\b)"},
    {"DotDot_MultiSep",           L"foo//..//bar",           L"bar"},
    {"DotDot_WithDotBetween",     L"a/./../b",               L"b"},
    {"DotDot_DotAfterwards",      L"a/b/./..",               LR"(a\)"},
    {"DotDot_PopThenPop",         L"a/../b/..",              LR"(.\)"},
    {"DotDot_AfterLeadingDotDot", L"../a/..",                LR"(..\)"},
    {"DotDot_AfterLeadingDotDot2",L"../a/../b",              LR"(..\b)"},
    {"DotDot_DontPopDotDot",      L"../../a/..",             LR"(..\..\)"},

    // ---- rooted / absolute ----------------------------------------------
    {"Root_DriveOnlyRoot",        LR"(C:\)",                 LR"(C:\)"},
    {"Root_DriveOnlyRootFwd",     L"C:/",                    LR"(C:\)"},
    {"Root_Simple",               LR"(C:\foo)",              LR"(C:\foo)"},
    {"Root_FwdAndCollapse",       L"C:/foo//bar",            LR"(C:\foo\bar)"},
    {"Root_Dot",                  LR"(C:\.)",                LR"(C:\)"},
    {"Root_DotInner",             LR"(C:\.\foo)",            LR"(C:\foo)"},
    {"Root_DotDotPops",           LR"(C:\foo\..)",           LR"(C:\)"},
    {"Root_DotDotPopsThenAppend", LR"(C:\foo\..\bar)",       LR"(C:\bar)"},
    {"Root_DotDotMiddle",         LR"(C:\a\..\b)",           LR"(C:\b)"},
    {"Root_DotDotDeep",           LR"(C:\a\b\..\..\c)",      LR"(C:\c)"},
    {"Root_DotDotCantClimb",      LR"(C:\..)",               LR"(C:\)"},
    {"Root_DotDotCantClimbTwice", LR"(C:\..\..)",            LR"(C:\)"},
    {"Root_DotDotCantClimbThenName", LR"(C:\..\foo)",        LR"(C:\foo)"},
    {"Root_DotDotOvershoot",      LR"(C:\a\b\..\..\..)",     LR"(C:\)"},
    {"Root_DotDotOvershootName",  LR"(C:\a\..\..\b)",        LR"(C:\b)"},
    {"Root_TrailingSlashKept",    LR"(C:\foo\bar\)",         LR"(C:\foo\bar\)"},
    {"Root_TrailingDotDotKeepsDir", LR"(C:\foo\bar\..)",     LR"(C:\foo\)"},

    // ---- rooted but no drive --------------------------------------------
    {"NoDrive_Simple",            L"/foo/./bar",             LR"(\foo\bar)"},
    {"NoDrive_DotDotPops",        LR"(\foo\..)",             LR"(\)"},
    {"NoDrive_DotDotCantClimb",   LR"(\..\foo)",             LR"(\foo)"},
    {"NoDrive_DotDotMiddle",      LR"(\a\..\b)",             LR"(\b)"},

    // ---- drive-relative (C:foo) -----------------------------------------
    {"DriveRel_Plain",            L"C:foo",                  L"C:foo"},
    {"DriveRel_Only",             L"C:",                     L"C:"},
    {"DriveRel_DotDotInner",      L"C:foo/../bar",           L"C:bar"},
    {"DriveRel_LeadingDotDot",    L"C:../foo",               LR"(C:..\foo)"},
    {"DriveRel_LeadingDotDotOnly",L"C:..",                   LR"(C:..\)"},
    // POLICY: ".\" is only produced when a non-empty path collapses to nothing AND there is no root name.
    // A root name ("C:") is already explicit, so a drive-relative path that pops back to it stays "C:".
    // (current code does `dst[0]='.'; dst[1]='\\'; return 2;` and overwrites the drive letter, the fallback
    //  needs an extra `rootEnd == 0` condition)
    {"DriveRel_AllPopped",        L"C:foo/..",               L"C:"},
    {"DriveRel_Dot",              L"C:.",                    L"C:"},

    // ---- UNC -------------------------------------------------------------
    {"UNC_Simple",                LR"(\\server\share)",      LR"(\\server\share)"},
    {"UNC_Fwd",                   L"//server/share",         LR"(\\server\share)"},
    {"UNC_TrailingSlash",         L"//server/share/",        LR"(\\server\share\)"},
    {"UNC_WithPath",              L"//server/share/a//b/",   LR"(\\server\share\a\b\)"},
    {"UNC_DotInner",              L"//server/share/./a",     LR"(\\server\share\a)"},
    {"UNC_DotDotInner",           L"//server/share/a/../b",  LR"(\\server\share\b)"},
    {"UNC_DotDotCantClimb",       L"//server/share/..",      LR"(\\server\share\)"},
    {"UNC_DotDotCantClimbName",   L"//server/share/../a",    LR"(\\server\share\a)"},

    // ---- verbatim / device / NT: must be returned byte-for-byte ----------
    {"Verbatim_DotDotLiteral",    LR"(\\?\C:\a\..\b)",       LR"(\\?\C:\a\..\b)", true},
    {"Verbatim_FwdLiteral",       LR"(\\?\C:/a//b/./)",      LR"(\\?\C:/a//b/./)", true},
    {"DeviceNS_Literal",          LR"(\\.\COM10)",           LR"(\\.\COM10)", true},
    {"DeviceNS_DotDotLiteral",    LR"(\\.\C:\a\..\b)",       LR"(\\.\C:\a\..\b)", true},
    {"NT_DotDotLiteral",          LR"(\??\C:\a\..\b)",       LR"(\??\C:\a\..\b)", true},
};

class NormalizeTable : public ::testing::TestWithParam<NormCase> {};

TEST_P(NormalizeTable, ProducesExpected) {
    const auto& c = GetParam();
    PathView p = P(c.in);
    std::wstring got = Norm(p);
    EXPECT_EQ(got, std::wstring(c.out))
        << "input:    " << ::testing::PrintToString(std::wstring(c.in)) << "\n"
        << "type:     " << TypeName(p.type());
}

TEST_P(NormalizeTable, IsIdempotent) {
    const auto& c = GetParam();
    std::wstring once  = Norm(P(c.in));
    std::wstring twice = Norm(P(once));
    EXPECT_EQ(once, twice) << "input: " << ::testing::PrintToString(std::wstring(c.in));
}

TEST_P(NormalizeTable, NeverWritesPastSizePlusOne) {
    // normalize() only guarantees size()+1 capacity. Put a canary right behind the span.
    const auto& c = GetParam();
    PathView p = P(c.in);
    constexpr size_t kGuard = 8;
    constexpr wchar_t kCanary = 0xBEEF;
    std::wstring buf(p.size() + 1 + kGuard, kCanary);
    const auto n = p.normalize(xtd::containers::Span<wchar_t>(buf.data(), p.size() + 1));
    EXPECT_LE(n, p.size() + 1) << ::testing::PrintToString(std::wstring(c.in));
    for (size_t i = p.size() + 1; i < buf.size(); ++i)
        ASSERT_EQ(buf[i], kCanary) << "overrun at +" << (i - (p.size() + 1)) << " for " << ::testing::PrintToString(std::wstring(c.in));
}

TEST_P(NormalizeTable, DoesNotTouchTheSource) {
    const auto& c = GetParam();
    std::wstring src = c.in;
    (void)Norm(P(src));
    EXPECT_EQ(src, std::wstring(c.in));
}

TEST_P(NormalizeTable, NoForwardSlashesInOutput) {
    const auto& c = GetParam();
    if (c.verbatim) GTEST_SKIP() << "verbatim-style paths are literal";
    std::wstring got = Norm(P(c.in));
    EXPECT_EQ(got.find(L'/'), std::wstring::npos) << ::testing::PrintToString(got);
}

TEST_P(NormalizeTable, NoDoubleSeparatorsAfterRootInOutput) {
    const auto& c = GetParam();
    if (c.verbatim) GTEST_SKIP() << "verbatim-style paths are literal";
    PathView p = P(c.in);
    std::wstring got = Norm(p);
    // skip the leading UNC "\\" prefix
    size_t from = (p.type() == PType::UNC) ? 2 : 0;
    EXPECT_EQ(got.find(LR"(\\)", from), std::wstring::npos) << ::testing::PrintToString(got);
}

TEST_P(NormalizeTable, NoDotComponentsLeftInOutput) {
    // After normalisation "." never survives; ".." only survives as a *leading* run
    // of a path that has no root directory.
    const auto& c = GetParam();
    if (c.verbatim) GTEST_SKIP() << "verbatim-style paths are literal";
    std::wstring normalized = Norm(P(c.in));
    PathView n = P(normalized);          // view into `normalized`, which stays alive here
    std::wstring rel = W(n.relativePath());
    if (!n.hasRootDirectory() && rel == LR"(.\)") GTEST_SKIP() << "canonical empty result";
    // scan components
    size_t i = 0; bool sawNormal = false;
    while (i < rel.size()) {
        size_t j = rel.find(L'\\', i);
        if (j == std::wstring::npos) j = rel.size();
        std::wstring comp = rel.substr(i, j - i);
        EXPECT_NE(comp, L".")  << "'.' survived in " << ::testing::PrintToString(rel);
        if (comp == L"..") {
            EXPECT_FALSE(sawNormal) << "'..' after a normal component in " << ::testing::PrintToString(rel);
            EXPECT_FALSE(n.hasRootDirectory()) << "'..' survived under a root directory in " << ::testing::PrintToString(rel);
        } else if (!comp.empty()) {
            sawNormal = true;
        }
        i = j + 1;
    }
}

INSTANTIATE_TEST_SUITE_P(Windows, NormalizeTable, ::testing::ValuesIn(kNormCases),
    [](const ::testing::TestParamInfo<NormCase>& i) { return std::string(i.param.name); });

// ---- non-table normalize tests ---------------------------------------------

TEST(NormalizeMisc, DestinationMayBeExactlySizePlusOne) {
    // worst case growth: "." -> ".\" and ".." -> "..\"
    std::wstring dstBuf(2, L'?');   // size() + 1 for "."
    PathView p = P(L".");
    auto n = p.normalize(Sp(dstBuf));
    EXPECT_EQ(n, 2u);
    EXPECT_EQ(dstBuf, std::wstring(LR"(.\)"));
}

TEST(NormalizeMisc, ReturnValueIsTheWrittenLength) {
    std::wstring dstBuf(32, L'?');
    PathView p = P(L"a//b/./c");
    auto n = p.normalize(Sp(dstBuf));
    EXPECT_EQ(std::wstring(dstBuf.data(), n), std::wstring(LR"(a\b\c)"));
    EXPECT_LT(n, dstBuf.size());
}

TEST(NormalizeMisc, DeepStackOfDotDot) {
    std::wstring in;
    for (int i = 0; i < 100; ++i) in += L"d" + std::to_wstring(i) + L"/";
    for (int i = 0; i < 100; ++i) in += L"../";
    EXPECT_EQ(Norm(P(in)), std::wstring(LR"(.\)"));
}

TEST(NormalizeMisc, DeepStackThenOneMoreDotDot) {
    std::wstring in = L"x/";
    for (int i = 0; i < 1; ++i) in += L"d/";
    for (int i = 0; i < 2; ++i) in += L"../";
    in += L"../y";
    EXPECT_EQ(Norm(P(in)), std::wstring(LR"(..\y)"));
}

TEST(NormalizeMisc, DeepRootedStackThenOvershoot) {
    std::wstring in = LR"(C:\)";
    for (int i = 0; i < 30; ++i) in += L"d/";
    for (int i = 0; i < 40; ++i) in += L"../";
    in += L"z";
    EXPECT_EQ(Norm(P(in)), std::wstring(LR"(C:\z)"));
}

// Growth guard: only "." -> ".\" and ".." -> "..\" may grow the string (by exactly 1).
// Run under ASan.
TEST(NormalizeMisc, GrowthIsAtMostOne) {
    for (const wchar_t* in : {L".", L"..", L"./", L"../", L"./.", L"../..", L"C:.", L"C:..", LR"(\.)", LR"(\..)"}) {
        std::wstring out = Norm(P(in));
        EXPECT_LE(out.size(), std::wstring(in).size() + 1) << ::testing::PrintToString(std::wstring(in));
    }
}

// ---------------------------------------------------------------------------
// toNative / toGeneric (write into a caller supplied Span, size() elements)
// ---------------------------------------------------------------------------

TEST(PathViewWinConvert, ToNativeSwapsForwardSlashes) {
    EXPECT_EQ(ToNative(P(LR"(a/b\c//d)")), std::wstring(LR"(a\b\c\\d)"));  // no collapsing
}

TEST(PathViewWinConvert, ToNativeEmpty) {
    EXPECT_TRUE(ToNative(P(L"")).empty());
}

TEST(PathViewWinConvert, ToNativeKeepsDrive) {
    EXPECT_EQ(ToNative(P(L"C:/a/b")), std::wstring(LR"(C:\a\b)"));
}

TEST(PathViewWinConvert, ToNativeUNC) {
    EXPECT_EQ(ToNative(P(L"//server/share/a")), std::wstring(LR"(\\server\share\a)"));
}

TEST(PathViewWinConvert, ToGenericSwapsBackslashes) {
    EXPECT_EQ(ToGeneric(P(LR"(C:\a\b/c)")), std::wstring(L"C:/a/b/c"));
}

TEST(PathViewWinConvert, ToGenericUNC) {
    EXPECT_EQ(ToGeneric(P(LR"(\\server\share\a)")), std::wstring(L"//server/share/a"));
}

TEST(PathViewWinConvert, ConvertDoesNotTouchTheSource) {
    std::wstring src = LR"(a/b\c)";
    (void)ToNative(P(src));
    (void)ToGeneric(P(src));
    EXPECT_EQ(src, std::wstring(LR"(a/b\c)"));
}

// // Verbatim/device/NT paths are literal -> XTD_DEBUG_VERIFY fires. Enable if the
// // verify macro is death-testable in your debug build.
// TEST(PathViewWinConvert, DISABLED_VerbatimIsNotConvertible) {
//     std::wstring buf(32, L'\0');
//     EXPECT_DEATH((void)P(LR"(\\?\C:\a)").toNative(Sp(buf)), "");
//     EXPECT_DEATH((void)P(LR"(\\?\C:\a)").toGeneric(Sp(buf)), "");
// }

// ---------------------------------------------------------------------------
// isDir
// ---------------------------------------------------------------------------

TEST(PathViewWinIsDir, Cases) {
    EXPECT_TRUE (P(LR"(C:\foo\)").isDir());
    EXPECT_TRUE (P(L"foo/").isDir());
    EXPECT_TRUE (P(LR"(C:\)").isDir());
    EXPECT_FALSE(P(LR"(C:\foo)").isDir());
    EXPECT_TRUE(P(L"").isDir());
}

// ---------------------------------------------------------------------------
// parentPath / name / stem / extension
// ---------------------------------------------------------------------------

struct NameCase {
    const char*    name;
    const wchar_t* in;
    const wchar_t* parent;
    const wchar_t* fileName;
    const wchar_t* stem;
    const wchar_t* ext;       // last extension
    const wchar_t* allExt;    // from first '.' of the name
    const wchar_t* stemAll;   // up to first '.'
};

const std::vector<NameCase> kNameCases = {
    // name          input                      parent               name         stem        ext      allExt        stemAll
    {"Simple",       LR"(C:\foo\bar.txt)",      LR"(C:\foo)",        L"bar.txt",  L"bar",     L".txt", L".txt",      L"bar"},
    {"MultiExt",     LR"(C:\d\a.tar.gz)",       LR"(C:\d)",          L"a.tar.gz", L"a.tar",   L".gz",  L".tar.gz",   L"a"},
    {"NoExt",        LR"(C:\d\file)",           LR"(C:\d)",          L"file",     L"file",    L"",     L"",          L"file"},
    {"RelativeName", L"file.txt",               L"",                 L"file.txt", L"file",    L".txt", L".txt",      L"file"},
    {"RelativeDir",  LR"(dir\file.txt)",        L"dir",              L"file.txt", L"file",    L".txt", L".txt",      L"file"},
    {"DotInDirOnly", LR"(C:\foo.d\file)",       LR"(C:\foo.d)",      L"file",     L"file",    L"",     L"",          L"file"},
    {"DirectoryTrailingSep", LR"(C:\foo\bar\)", LR"(C:\foo\bar)",    L"",         L"",        L"",     L"",          L""},
    {"DirUnderRoot", LR"(C:\foo)",              LR"(C:\)",           L"foo",      L"foo",     L"",     L"",          L"foo"},
    {"RootOnly",     LR"(C:\)",                 LR"(C:\)",           L"",         L"",        L"",     L"",          L""},
    {"FwdSeps",      L"C:/foo/bar.txt",         L"C:/foo",           L"bar.txt",  L"bar",     L".txt", L".txt",      L"bar"},
    // POLICY (pathlib / std::filesystem style): a leading dot is part of the stem, not an extension
    {"Dotfile",      LR"(C:\d\.bashrc)",        LR"(C:\d)",          L".bashrc",  L".bashrc", L"",     L"",          L".bashrc"},

    // ---- parentPath edge cases discussed in the design: root is never trimmed, it is a fixed point
    {"DriveRelName", L"C:a",                    L"C:",               L"a",        L"a",       L"",     L"",          L"a"},
    {"DriveRelDeep", LR"(C:a\b)",               L"C:a",              L"b",        L"b",       L"",     L"",          L"b"},
    {"DriveOnly",    L"C:",                     L"C:",               L"",         L"",        L"",     L"",          L""},
    {"RootedNoDrive",L"/a",                     L"/",                L"a",        L"a",       L"",     L"",          L"a"},
    {"SlashOnly",    L"/",                      L"/",                L"",         L"",        L"",     L"",          L""},
    {"CollapseSeps", LR"(a\\b)",                L"a",                L"b",        L"b",       L"",     L"",          L"b"},
    // POLICY: parent_path of a UNC root is itself (server\share is the "volume"), like "C:\"
    {"UNCRoot",      LR"(\\server\share\)",     LR"(\\server\share\)", L"",       L"",        L"",     L"",          L""},
    {"UNCUnderRoot", LR"(\\server\share\a)",    LR"(\\server\share\)", L"a",      L"a",       L"",     L"",          L"a"},
    {"UNCNoTrailing",LR"(\\server\share)",      LR"(\\server\share)", L"",        L"",        L"",     L"",          L""},
};

class NameTable : public ::testing::TestWithParam<NameCase> {};

TEST_P(NameTable, ParentPath) { EXPECT_EQ(W(P(GetParam().in).parentPath()), std::wstring(GetParam().parent)); }
TEST_P(NameTable, Name)           { EXPECT_EQ(W(P(GetParam().in).name()),       std::wstring(GetParam().fileName)); }
TEST_P(NameTable, Stem)           { EXPECT_EQ(W(P(GetParam().in).stem()),       std::wstring(GetParam().stem)); }
TEST_P(NameTable, Extension)      { EXPECT_EQ(W(P(GetParam().in).extension()),  std::wstring(GetParam().ext)); }
TEST_P(NameTable, AllExtensions)  { EXPECT_EQ(W(P(GetParam().in).allExtensions()),  std::wstring(GetParam().allExt)); }
TEST_P(NameTable, StemBeforeAll)  { EXPECT_EQ(W(P(GetParam().in).stemBeforeAll()),  std::wstring(GetParam().stemAll)); }

TEST_P(NameTable, ParentOfRootIsAFixedPoint) {
    // if the relative part is empty the parent is the path itself (root is never trimmed)
    PathView p = P(GetParam().in);
    if (p.hasRelativePath()) GTEST_SKIP() << "only for root-only paths";
    EXPECT_EQ(W(p.parentPath()), W(p));
}

TEST_P(NameTable, HasPredicatesAreConsistent) {
    PathView p = P(GetParam().in);
    EXPECT_EQ(p.hasName(),      !std::wstring(GetParam().fileName).empty());
    EXPECT_EQ(p.hasStem(),      !std::wstring(GetParam().stem).empty());
    EXPECT_EQ(p.hasExtension(), !std::wstring(GetParam().ext).empty());
    EXPECT_EQ(p.hasParentPath(),!std::wstring(GetParam().parent).empty());
}

INSTANTIATE_TEST_SUITE_P(Windows, NameTable, ::testing::ValuesIn(kNameCases),
    [](const ::testing::TestParamInfo<NameCase>& i) { return std::string(i.param.name); });

TEST(PathViewWinParent, WalkingUpTerminatesAtTheRoot) {
    // repeated parentPath() converges on a fixed point: "" for relative, the root path otherwise
    const struct { const wchar_t* in; const wchar_t* fixed; } cases[] = {
        { LR"(a\b\c)",          L""           },
        { LR"(C:\a\b\c)",       LR"(C:\)"     },
        { L"C:a\\b",            L"C:"         },
        { L"/a/b",              L"/"          },
        { LR"(\\s\sh\a\b)",     LR"(\\s\sh\)" },
    };
    for (const auto& c : cases) {
        SCOPED_TRACE(::testing::PrintToString(std::wstring(c.in)));
        PathView p = P(c.in);
        // views are cheap: just re-view the result, it points into the same buffer
        for (int guard = 0; guard < 16; ++guard) {
            PathView next = PathView(p.parentPath());
            if (next.size() == p.size()) break;
            p = next;
        }
        EXPECT_EQ(W(p), std::wstring(c.fixed));
    }
}

TEST(PathViewWinHas, RootPredicates) {
    PathView abs = P(LR"(C:\foo)");
    EXPECT_TRUE(abs.hasRootName());
    EXPECT_TRUE(abs.hasRootDirectory());
    EXPECT_TRUE(abs.hasRootPath());
    EXPECT_TRUE(abs.hasRelativePath());

    PathView drv = P(L"C:foo");
    EXPECT_TRUE (drv.hasRootName());
    EXPECT_FALSE(drv.hasRootDirectory());
    EXPECT_TRUE (drv.hasRootPath());

    PathView rel = P(L"foo");
    EXPECT_FALSE(rel.hasRootName());
    EXPECT_FALSE(rel.hasRootDirectory());
    EXPECT_FALSE(rel.hasRootPath());
    EXPECT_TRUE (rel.hasRelativePath());

    PathView root = P(LR"(C:\)");
    EXPECT_FALSE(root.hasRelativePath());
}

// ---------------------------------------------------------------------------
// Edge cases around type detection that came out of the design discussion
// ---------------------------------------------------------------------------

struct TypeCase {
    const char*    name;
    const wchar_t* in;
    PType          type;
};

const std::vector<TypeCase> kTypeCases = {
    {"UNC_Minimal",              LR"(\\a\b)",                 PType::UNC},            // 5 chars, the shortest legal UNC root
    {"UNC_MixedSeparators",      LR"(/\server\share/dir)",    PType::UNC},            // any mix of '/' and '\' is a UNC prefix
    {"UNC_MixedSeparators2",     LR"(\/server/share)",        PType::UNC},
    {"UNC_ServerOnly",           LR"(\\server)",              PType::Relative},       // not openable, not a UNC path
    {"UNC_ServerOnlyTrailing",   LR"(\\server\)",             PType::Relative},       // empty share name
    {"UNC_ServerOnlyFwd",        L"//server/",                PType::Relative},
    {"UNC_ThreeLeadingSeps",     LR"(\\\server\share)",       PType::Relative},       // POLICY: 3+ leading separators are not UNC
    {"UNC_IPv4Host",             LR"(\\192.168.1.10\docs)",   PType::UNC},
    {"UNC_AdminShare",           LR"(\\fs01\C$\dir)",         PType::UNC},

    // Verbatim/device/NT look like UNC (two leading separators) but must win
    {"Verbatim_NotUNC",          LR"(\\?\C:\foo)",            PType::Verbatim},
    {"Verbatim_UNC",             LR"(\\?\UNC\server\share)",  PType::Verbatim},
    {"Device_NotUNC",            LR"(\\.\COM1\x)",            PType::DeviceNS},
    {"NT_NotRelative",           LR"(\??\C:\foo)",            PType::NT},
    // prefixes are matched with backslashes only
    {"Verbatim_FwdIsNotVerbatim",L"//?/C:/foo",               PType::UNC},            // goes through normal parsing: host "?" share "C:"

    {"Drive_NoSeparator",        L"C:",                       PType::Relative},
    {"Drive_Rooted",             LR"(C:\)",                   PType::Absolute},
    {"Drive_RootedFwd",          L"C:/foo",                   PType::Absolute},
    {"Drive_Relative",           L"C:foo",                    PType::Relative},
    {"NotADrive_Digit",          LR"(1:\foo)",                PType::Relative},
    {"NotADrive_TwoLetters",     LR"(CD:\foo)",               PType::Relative},
    {"RootedNoDrive_IsRelative", LR"(\foo)",                  PType::Relative},       // depends on the current drive
};

class TypeTable : public ::testing::TestWithParam<TypeCase> {};

TEST_P(TypeTable, Type) {
    const auto& c = GetParam();
    EXPECT_STREQ(TypeName(P(c.in).type()), TypeName(c.type)) << ::testing::PrintToString(std::wstring(c.in));
}

INSTANTIATE_TEST_SUITE_P(Windows, TypeTable, ::testing::ValuesIn(kTypeCases),
    [](const ::testing::TestParamInfo<TypeCase>& i) { return std::string(i.param.name); });

TEST(PathViewWinType, ShortInputsDoNotReadOutOfBounds) {
    // 0, 1 and 2 character paths hit the front()/rightstr() code paths: run under ASan
    for (const wchar_t* in : {L"", L"a", L"C", L":", L"C:", L"\\", L"/", L"\\\\", L"//", L"\\\\a"}) {
        PathView p = P(in);
        (void)p.type();
        (void)p.rootName();
        (void)p.rootDirectory();
        (void)p.rootPath();
        (void)p.relativePath();
        (void)p.parentPath();
        (void)p.name();
        SUCCEED() << ::testing::PrintToString(std::wstring(in));
    }
}

// ---------------------------------------------------------------------------
// startsWith / endsWith : component-wise, not character-wise
// ---------------------------------------------------------------------------

struct PrefixCase {
    const char*    name;
    const wchar_t* path;
    const wchar_t* other;
    bool           startsWith;
    bool           endsWith;
};

const std::vector<PrefixCase> kPrefixCases = {
    // name                 path                          other                    starts  ends
    {"Self",                LR"(C:\foo\bar)",             LR"(C:\foo\bar)",        true,   true},
    {"ParentDir",           LR"(C:\foo\bar)",             LR"(C:\foo)",            true,   false},
    {"ParentDirTrailingSep",LR"(C:\foo\bar)",             LR"(C:\foo\)",           true,   false},
    {"RootOnly",            LR"(C:\foo\bar)",             LR"(C:\)",               true,   false},
    {"PartialComponent",    LR"(C:\foo\bar)",             LR"(C:\fo)",             false,  false},
    {"PartialComponent2",   LR"(C:\foo\bar)",             LR"(C:\foo\ba)",         false,  false},
    {"LongerThanPath",      LR"(C:\foo)",                 LR"(C:\foo\bar)",        false,  false},
    {"DifferentRoot",       LR"(C:\foo\bar)",             LR"(D:\foo)",            false,  false},
    {"MixedSeparators",     L"C:/foo/bar",                LR"(C:\foo)",            true,   false},
    {"Relative",            LR"(foo\bar\baz)",            L"foo",                  true,   false},
    {"RelativeTwo",         LR"(foo\bar\baz)",            LR"(foo\bar)",           true,   false},
    {"RelativePartial",     LR"(foo\bar\baz)",            L"fo",                   false,  false},
    {"EndsLastComponent",   LR"(C:\foo\bar.txt)",         L"bar.txt",              false,  true},
    {"EndsTwoComponents",   LR"(C:\foo\bar.txt)",         LR"(foo\bar.txt)",       false,  true},
    {"EndsPartialComponent",LR"(C:\foo\bar.txt)",         L"r.txt",                false,  false},
    {"EndsMixedSeparators", L"C:/foo/bar.txt",            LR"(foo\bar.txt)",       false,  true},
    {"EndsEverythingButRoot",LR"(C:\foo\bar.txt)",        LR"(foo\bar.txt)",       false,  true},
    {"EndsNoMatch",         LR"(C:\foo\bar.txt)",         L"baz.txt",              false,  false},
    {"EmptyOtherAlways",    LR"(C:\foo)",                 L"",                     true,   true},
    {"EmptyPathNonEmptyOther", L"",                       L"foo",                  false,  false},
};

class PrefixTable : public ::testing::TestWithParam<PrefixCase> {};

TEST_P(PrefixTable, StartsWith) {
    const auto& c = GetParam();
    EXPECT_EQ(P(c.path).startsWith(P(c.other)), c.startsWith)
        << ::testing::PrintToString(std::wstring(c.path)) << " startsWith " << ::testing::PrintToString(std::wstring(c.other));
}

TEST_P(PrefixTable, EndsWith) {
    const auto& c = GetParam();
    EXPECT_EQ(P(c.path).endsWith(P(c.other)), c.endsWith)
        << ::testing::PrintToString(std::wstring(c.path)) << " endsWith " << ::testing::PrintToString(std::wstring(c.other));
}

INSTANTIATE_TEST_SUITE_P(Windows, PrefixTable, ::testing::ValuesIn(kPrefixCases),
    [](const ::testing::TestParamInfo<PrefixCase>& i) { return std::string(i.param.name); });

} // namespace