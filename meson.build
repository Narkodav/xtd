project('xtd', 'cpp', version : '0.1.0', default_options : ['cpp_std=c++20', 'warning_level=3'])

xtd_inc = include_directories('include')

xtd_sources = files(
    # threading
    'src/xtd/threading/NativeThread.cpp',

    # time
    'src/xtd/time/Detail.cpp',

    # platform
    'src/xtd/platform/Utilities.cpp',
)

is_windows = host_machine.system() == 'windows'

xtd_deps = []
xtd_pc_libs = []
if is_windows
    # WaitOnAddress / WakeByAddress* live in Synchronization.lib
    xtd_deps += meson.get_compiler('cpp').find_library('synchronization')
    xtd_pc_libs += ['-lsynchronization']
endif

xtd_shared_lib = shared_library('xtd_shared',
    xtd_sources,
    include_directories : xtd_inc,
    dependencies : xtd_deps,
    cpp_args : ['-DXTD_BUILD_SHARED'],
    gnu_symbol_visibility : 'hidden',
    install : true,
    version : meson.project_version()
)

xtd_static_lib = static_library('xtd_static',
    xtd_sources,
    include_directories : xtd_inc,
    dependencies : xtd_deps,
    cpp_args : ['-DXTD_STATIC'],
    install : true,
    pic : true,
)

xtd_dep_shared = declare_dependency(
    include_directories : xtd_inc,
    link_with : xtd_shared_lib,
    dependencies : xtd_deps,
    compile_args : ['-DXTD_SHARED'],
)

# A static lib doesn't link anything itself, so consumers need the
# system lib too. (Meson usually propagates this automatically, but
# being explicit is harmless.)
xtd_dep_static = declare_dependency(
    include_directories : xtd_inc,
    link_with : xtd_static_lib,
    dependencies : xtd_deps,
    compile_args : ['-DXTD_STATIC'],
)

meson.override_dependency('xtd', xtd_dep_shared, static: false)
meson.override_dependency('xtd', xtd_dep_static, static: true)

install_subdir('include/', install_dir: get_option('includedir'), strip_directory: true)

pkg = import('pkgconfig')
pkg.generate(
    xtd_shared_lib,
    name: 'xtd-shared',
    description: 'An extended std library for c++ (shared)',
    version: '0.1.0',
    filebase: 'xtd-shared',
    extra_cflags: ['-DXTD_SHARED'],
    libraries_private: xtd_pc_libs
)
pkg.generate(
    xtd_static_lib,
    name: 'xtd-static',
    description: 'An extended std library for c++ (static)',
    version: '0.1.0',
    filebase: 'xtd-static',
    extra_cflags: ['-DXTD_STATIC'],
    libraries: xtd_pc_libs
)

gtest_dep = dependency('gtest', main: true, 
    fallback: ['gtest', 'gtest_main_dep'],
    default_options: ['default_library=static'])

xtd_test_sources = files(
    # #macros
    # 'tests/xtd/debug/Checks.cpp',

    # # containers
    # 'tests/xtd/containers/Traits.cpp',
    # 'tests/xtd/containers/Array.cpp',
    # 'tests/xtd/containers/Vector.cpp',
    # 'tests/xtd/containers/Span.cpp',
    # 'tests/xtd/containers/Iterators.cpp',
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
    'tests/xtd/math/UintOperations.cpp',
)

xtd_shared_tests = executable(
    'xtd_test_shared',
    xtd_test_sources,
    dependencies : [xtd_dep_shared, gtest_dep],
    include_directories : xtd_inc,
)

xtd_static_tests = executable(
    'xtd_test_static',
    xtd_test_sources,
    dependencies : [xtd_dep_static, gtest_dep],
    include_directories : xtd_inc,
)

test('xtd_tests_shared', xtd_shared_tests)
test('xtd_tests_static', xtd_static_tests)