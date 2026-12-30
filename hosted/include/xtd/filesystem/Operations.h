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
    using CreateDirectoryResult = xtd::platform::CreateDirectoryResult;
    using RemoveDirectoryResult = xtd::platform::RemoveDirectoryResult;

    inline CreateDirectoryResult createDirectory(xtd::filesystem::PathView path) { return xtd::platform::createDirectory(path.data()); }
    inline RemoveDirectoryResult removeDirectory(xtd::filesystem::PathView path) { return xtd::platform::removeDirectory(path.data()); }
}
