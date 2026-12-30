# xtd

A C++26 library built with Meson, split into two parts:

| Part | What it contains | When it is available |
|---|---|---|
| `freestanding/` | Header-only modules that don't need a hosted environment | Always |
| `hosted/` | Modules that need a hosted environment | When `freestanding=false` |

## Requirements

- Meson 1.3 or newer
- A C++26 compiler (developed with GCC 15)
- GoogleTest, only when tests are enabled

## Options

| Option | Default | Effect |
|---|---|---|
| `freestanding` | `false` | Skips the hosted modules and hosted tests |
| `tests` | `true` | Builds the tests |

## Building

### Hosted (everything)

```sh
meson setup build
meson compile -C build
meson test -C build
```

### Freestanding

```sh
meson setup build-freestanding -Dfreestanding=true
meson compile -C build-freestanding
```

### Variations

```sh
meson setup build-release --buildtype=release          # release build
meson test -C build --suite freestanding               # run one suite
```

## Using xtd in your project

Add xtd as a subproject, either as a Git submodule:

```sh
mkdir -p subprojects
git submodule add <repository-url> subprojects/xtd
```

or as a symlink for local development:

```sh
mkdir -p subprojects
ln -s /path/to/xtd subprojects/xtd
```

### Hosted project

```meson
project('my_app', 'cpp',
    meson_version : '>=1.3',
    default_options : ['cpp_std=c++26'])

xtd = subproject('xtd',
    default_options : ['freestanding=false', 'tests=false'])

executable('my_app', 'main.cpp',
    dependencies : [
        xtd.get_variable('xtd_freestanding_dep'),
        xtd.get_variable('xtd_hosted_dep'),
    ])
```

### Freestanding project

```meson
project('my_kernel', 'cpp',
    meson_version : '>=1.3',
    default_options : ['cpp_std=c++26', 'cpp_eh=none', 'cpp_rtti=false'])

xtd = subproject('xtd',
    default_options : ['freestanding=true', 'tests=false'])

static_library('my_code', 'code.cpp',
    dependencies : xtd.get_variable('xtd_freestanding_dep'),
    cpp_args : ['-ffreestanding'])
```

Keep in mind:

- xtd does not add `-ffreestanding` to your targets. Set it yourself.
- The headers are compiled with **your** flags and C++ standard.
- With `cpp_eh=none`, headers that use `throw` will not compile.
- freestanding modules do not throw and must use provided allocators

### Changing options later

The `default_options` passed to `subproject()` apply when the build directory is first configured. To change one afterwards, prefix it with the subproject name:

```sh
meson configure build -Dxtd:tests=true
```