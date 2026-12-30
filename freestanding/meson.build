xtd_freestanding_inc = include_directories('include')

# Header-only: compiled with the consumer's flags and C++ standard
xtd_freestanding_dep = declare_dependency(include_directories : xtd_freestanding_inc)

meson.override_dependency('xtd-freestanding', xtd_freestanding_dep)

install_subdir('include',
    install_dir : get_option('includedir'),
    strip_directory : true,
)

pkg.generate(
    name : 'xtd-freestanding',
    description : 'Freestanding part of xtd',
    version : meson.project_version(),
)
