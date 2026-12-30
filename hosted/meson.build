hosted_inc = include_directories('include')

deps = [freestanding_dep]
pc_libs = []
if host_machine.system() == 'windows'
    # WaitOnAddress / WakeByAddress* live in Synchronization.lib
    deps += meson.get_compiler('cpp').find_library('synchronization')
    pc_libs += ['-lsynchronization']
endif

sources = files(
    'src/xtd/threading/NativeThread.cpp',
    'src/xtd/time/Detail.cpp',
    'src/xtd/platform/Utilities.cpp',
)

install_subdir('include',
    install_dir : get_option('includedir'),
    strip_directory : true,
)

lib_type = get_option('default_library')
build_type = get_option('debug') ? 'debug' : 'release'
lib_types = lib_type == 'both' ? ['shared', 'static'] : [lib_type]

# Filled here, used by tests/meson.build
xtd_deps = {}

foreach t : lib_types
    lib_name = 'xtd_' + build_type + '_' + t
    pkg_name = 'xtd-' + build_type + '-' + t

    if t == 'shared'
        build_args = ['-DXTD_BUILD_SHARED']
        compile_args = ['-DXTD_SHARED']

        lib = shared_library(lib_name, sources,
            include_directories : hosted_inc,
            dependencies : deps,
            cpp_args : build_args,
            gnu_symbol_visibility : 'hidden',
            install : true,
            version : meson.project_version(),
        )
    else
        build_args = ['-DXTD_STATIC']
        compile_args = ['-DXTD_STATIC']

        lib = static_library(lib_name, sources,
            include_directories : hosted_inc,
            dependencies : deps,
            cpp_args : build_args,
            gnu_symbol_visibility : 'hidden',
            install : true,
            pic : true,
        )
    endif

    dep = declare_dependency(
        link_with : lib,
        include_directories : hosted_inc,
        dependencies : deps,
        compile_args : compile_args,
    )

    meson.override_dependency('xtd', dep, static : t == 'static')
    xtd_deps += {t : dep}

    pkg.generate(lib,
        name : pkg_name,
        filebase : pkg_name,
        description : 'An extended std library for c++ ' + build_type + ' ' + t,
        extra_cflags : compile_args,
        libraries_private : pc_libs,
    )
endforeach
