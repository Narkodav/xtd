project('xtd', 'cpp',
    version : '0.1.0',
    default_options : [
        'cpp_std=c++26,c++latest',
        'warning_level=3',
        'gtest:cpp_std=c++26,c++latest',
    ])

pkg = import('pkgconfig')

# Freestanding, always available
subdir('freestanding')

if get_option('hosted')
    subdir('hosted')
    if get_option('tests')
        subdir('tests')
    endif
endif
