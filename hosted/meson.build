xtd_hosted_inc = include_directories('include')

xtd_lib_deps = [xtd_freestanding_dep]
xtd_pc_libs = []
if host_machine.system() == 'windows'
    # WaitOnAddress / WakeByAddress* live in Synchronization.lib
    xtd_lib_deps += meson.get_compiler('cpp').find_library('synchronization')
    xtd_pc_libs += ['-lsynchronization']
endif

xtd_sources = files(
    'src/xtd/threading/NativeThread.cpp',
    'src/xtd/time/Detail.cpp',
    'src/xtd/platform/Utilities.cpp',
)

install_subdir('include',
    install_dir : get_option('includedir'),
    strip_directory : true,
)

xtd_lib_type = get_option('default_library')
xtd_build_type = get_option('debug') ? 'debug' : 'release'
xtd_lib_types = xtd_lib_type == 'both' ? ['shared', 'static'] : [xtd_lib_type]

# Filled here, used by tests/meson.build
xtd_deps = {}

foreach t : xtd_lib_types
    xtd_lib_name = 'xtd_' + xtd_build_type + '_' + t
    xtd_pkg_name = 'xtd-' + xtd_build_type + '-' + t

    if t == 'shared'
        xtd_build_args = ['-DXTD_BUILD_SHARED']
        xtd_compile_args = ['-DXTD_SHARED']

        xtd_lib = shared_library(xtd_lib_name, xtd_sources,
            include_directories : xtd_hosted_inc,
            dependencies : xtd_lib_deps,
            cpp_args : xtd_build_args,
            gnu_symbol_visibility : 'hidden',
            install : true,
            version : meson.project_version(),
        )
    else
        xtd_build_args = ['-DXTD_STATIC']
        xtd_compile_args = ['-DXTD_STATIC']

        xtd_lib = static_library(xtd_lib_name, xtd_sources,
            include_directories : xtd_hosted_inc,
            dependencies : xtd_lib_deps,
            cpp_args : xtd_build_args,
            gnu_symbol_visibility : 'hidden',
            install : true,
            pic : true,
        )
    endif

    xtd_hosted_dep = declare_dependency(
        link_with : xtd_lib,
        include_directories : xtd_hosted_inc,
        dependencies : xtd_lib_deps,
        compile_args : xtd_compile_args,
    )

    meson.override_dependency('xtd', xtd_hosted_dep, static : t == 'static')
    xtd_deps += {t : xtd_hosted_dep}

    pkg.generate(xtd_lib,
        name : xtd_pkg_name,
        filebase : xtd_pkg_name,
        description : 'An extended std library for c++ ' + xtd_build_type + ' ' + t,
        extra_cflags : xtd_compile_args,
        libraries_private : xtd_pc_libs,
    )
endforeach
