gtest_dep = dependency('gtest',
    main : true,
    fallback : ['gtest', 'gtest_main_dep'],
    default_options : ['default_library=static', 'cpp_std=c++26,c++latest'])

xtd_test_sources = files(
    'xtd/containers/Vector.cpp',
    'xtd/containers/String.cpp',
    'xtd/containers/BinaryHeap.cpp',
    'xtd/containers/Deque.cpp',
    'xtd/containers/SwissUnorderedSet.cpp',
    'xtd/containers/SwissUnorderedMap.cpp',
    'xtd/containers/RobinHoodUnorderedSet.cpp',
    'xtd/containers/RobinHoodUnorderedMap.cpp',
    'xtd/memory/UniquePtr.cpp',
    'xtd/threading/Thread.cpp',
    'xtd/threading/Mutex.cpp',
    'xtd/threading/TinyMutex.cpp',
    'xtd/math/Int.cpp',
    'xtd/utility/Format.cpp',
    'xtd/io/FileDevice.cpp',
    'xtd/filesystem/PathViewWindows.cpp',
    'xtd/filesystem/PathViewPosix.cpp',
    'xtd/filesystem/DirectoryIteratorTests.cpp',
    'xtd/filesystem/FilesystemIntegrationTests.cpp',
    'xtd/filesystem/OperationsTests.cpp',
)

foreach t, dep : xtd_deps
    exe = executable('xtd_tests_' + xtd_build_type + '_' + t, xtd_test_sources,
        dependencies : [dep, gtest_dep],
    )
    test('xtd_tests ' + xtd_build_type + ' ' + t, exe)
endforeach
