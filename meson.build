project('xtd', 'cpp', version : '0.1.0', default_options : ['cpp_std=c++26,c++latest', 'warning_level=3', 'gtest:cpp_std=c++26,gtest:cpp_std=c++latest'])

gtest_dep = dependency('gtest', main: true, 
    fallback: ['gtest', 'gtest_main_dep'],
    default_options: ['default_library=static', 'cpp_std=c++26,c++latest'])

pkg = import('pkgconfig')

lib_type = get_option('default_library')
build_type = get_option('debug') ? 'debug' : 'release'
lib_types  = lib_type == 'both' ? ['shared', 'static'] : [lib_type]

is_windows = host_machine.system() == 'windows'

deps = []
pc_libs = []
if is_windows
    # WaitOnAddress / WakeByAddress* live in Synchronization.lib
    deps += meson.get_compiler('cpp').find_library('synchronization')
    pc_libs += ['-lsynchronization']
endif

# =========================
# Library target
# =========================
sources = files(
    # threading
    'src/xtd/threading/NativeThread.cpp',

    # time
    'src/xtd/time/Detail.cpp',

    # platform
    'src/xtd/platform/Utilities.cpp',
)

test_sources = files(
    # #macros
    # 'tests/xtd/debug/Checks.cpp',

    # # containers
    # 'tests/xtd/containers/Traits.cpp',
    # 'tests/xtd/containers/Array.cpp',
    'tests/xtd/containers/Vector.cpp',
    'tests/xtd/containers/String.cpp',
    'tests/xtd/containers/BinaryHeap.cpp',
    # 'tests/xtd/containers/Span.cpp',
    # 'tests/xtd/containers/Iterators.cpp',
    'tests/xtd/containers/Deque.cpp',
    'tests/xtd/containers/SwissUnorderedSet.cpp',
    'tests/xtd/containers/SwissUnorderedMap.cpp',
    'tests/xtd/containers/RobinHoodUnorderedSet.cpp',
    'tests/xtd/containers/RobinHoodUnorderedMap.cpp',

    # memory
    # 'tests/xtd/memory/Traits.cpp',
    'tests/xtd/memory/UniquePtr.cpp',
    # 'tests/xtd/memory/SharedPtr.cpp',
    # 'tests/xtd/memory/WeakPtr.cpp',
    # 'tests/xtd/memory/StrongPtr.cpp',

    # # allocators
    # 'tests/xtd/allocators/NewAllocator.cpp',#
    # 'tests/xtd/allocators/Traits.cpp',

    # threading
    # 'tests/xtd/threading/NativeThread.cpp',
    'tests/xtd/threading/Thread.cpp',
    'tests/xtd/threading/Mutex.cpp',
    'tests/xtd/threading/TinyMutex.cpp',
    # 'tests/xtd/threading/Latch.cpp',

    # math
    'tests/xtd/math/Int.cpp',

    # utility
    'tests/xtd/utility/Format.cpp',

    # io
    'tests/xtd/io/FileDevice.cpp',

    # filesystem
    'tests/xtd/filesystem/PathViewWindows.cpp',
    'tests/xtd/filesystem/PathViewPosix.cpp',
)
inc = include_directories('include')

install_subdir(
    'include',
    install_dir: get_option('includedir'),
    strip_directory: true,
)

foreach t : lib_types
    lib_name = 'xtd_' + build_type + '_' + t
    pkg_name = 'xtd-' + build_type + '-' + t
    pkg_description = 'An extended std library for c++ ' + build_type + ' ' + t
    test_target_name = 'xtd_tests_' + build_type + '_' + t
    test_name = 'xtd_tests ' + build_type + ' ' + t

    if t == 'shared'
        build_args   = ['-DXTD_BUILD_SHARED']
        compile_args = ['-DXTD_SHARED']

        lib = shared_library(lib_name,
            sources,
            include_directories : inc,
            dependencies : deps,
            cpp_args : build_args,
            gnu_symbol_visibility : 'hidden',
            install : true,
            version : meson.project_version(),
        )
    else
        build_args   = ['-DXTD_STATIC']
        compile_args = ['-DXTD_STATIC']

        lib = static_library(lib_name,
            sources,
            include_directories : inc,
            dependencies : deps,
            cpp_args : build_args,
            gnu_symbol_visibility : 'hidden',
            install : true,
            pic : true,
        )
    endif

    dep = declare_dependency(
        link_with : lib,
        include_directories : inc,
        dependencies : deps,
        compile_args : compile_args,
    )

    meson.override_dependency('xtd', dep, static : t == 'static')

    # =========================
    # Install rules
    # =========================
    pkg.generate(
        lib,
        name: pkg_name,
        filebase: pkg_name,
        description: pkg_description,
        extra_cflags: compile_args,
        libraries_private: pc_libs
    )

    # =========================
    # Tests
    # =========================
    tests = executable(
        test_target_name,
        test_sources,
        dependencies : [dep, gtest_dep],
        include_directories : inc,
    )

    test(test_name, tests)
endforeach