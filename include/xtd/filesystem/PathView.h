#pragma once
#include "xtd/filesystem/PathCommon.h"
#include "xtd/filesystem/PathViewPosix.h"
#include "xtd/filesystem/PathViewWindows.h"

namespace xtd::filesystem {
    #if defined(XTD_PLATFORM_WINDOWS)
        template<>
        class PathViewBase<PathFlavour::Native> : public PathViewBase<PathFlavour::Windows> {};
    #else
        template<>
        class PathViewBase<PathFlavour::Native> : public PathViewBase<PathFlavour::Posix> {};
    #endif

    using PathView = PathViewBase<PathFlavour::Native>;
    using PathViewWindows = PathViewBase<PathFlavour::Windows>;
    using PathViewPosix = PathViewBase<PathFlavour::Posix>;
}