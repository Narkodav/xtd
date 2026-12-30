project('xtd', 'cpp',
    version : '0.1.0',
    default_options : [
        'cpp_std=c++26,c++latest',
        'warning_level=3',
        'gtest:cpp_std=c++26,c++latest',
    ])

pkg = import('pkgconfig')

xtd_freestanding = get_option('freestanding')
xtd_freestanding_args = xtd_freestanding ? ['-ffreestanding'] : []

# Freestanding, always available
subdir('freestanding')   # add cpp_args : freestanding_args to its library

if not xtd_freestanding
    subdir('hosted')
    subdir('tests')
endif