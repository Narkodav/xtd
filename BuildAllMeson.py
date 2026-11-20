#!/usr/bin/env python3
"""Set up and install the meson build configurations for this project.

Set HEADER_ONLY below per project:
False -> four builds: release/debug x static/shared
True  -> one build:   header.ini

Run from anywhere; the script lives next to meson.build and uses its own
directory as the working directory.

Examples:
    python BuildAllMeson.py                # set up (if needed) and install all four
    python BuildAllMeson.py --reconfigure  # meson setup --reconfigure on existing build dirs
    python BuildAllMeson.py --wipe         # meson setup --wipe, then configure from scratch
    python BuildAllMeson.py --reinstall    # clean each build, rebuild, then install
    python BuildAllMeson.py --force        # --wipe + --reinstall
    python BuildAllMeson.py --only release-static debug-shared   # subset
    python BuildAllMeson.py --no-install   # setup only
"""

import argparse
import subprocess
import sys
from pathlib import Path

# ---- per-project setting ---------------------------------------------------
HEADER_ONLY = False
# ----------------------------------------------------------------------------

ROOT = Path(__file__).resolve().parent

# name -> (build dir, native file)
if HEADER_ONLY:
    CONFIGS = {
        "header": ("build-header", "header.ini"),
    }
else:
    CONFIGS = {
        "release-static": ("build-release-static", "release_static.ini"),
        "release-shared": ("build-release-shared", "release_shared.ini"),
        "debug-static": ("build-debug-static", "debug_static.ini"),
        "debug-shared": ("build-debug-shared", "debug_shared.ini"),
    }


def run(cmd):
    print(f"\n$ {' '.join(cmd)}", flush=True)
    result = subprocess.run(cmd, cwd=ROOT)
    if result.returncode != 0:
        sys.exit(f"Command failed with exit code {result.returncode}: {' '.join(cmd)}")


def is_configured(build_dir):
    return (ROOT / build_dir / "meson-private" / "coredata.dat").exists()


def setup(build_dir, native_file, reconfigure, wipe):
    cmd = ["meson", "setup", build_dir, "--native-file", native_file]
    if is_configured(build_dir):
        if wipe:
            cmd.append("--wipe")
        elif reconfigure:
            cmd.append("--reconfigure")
        else:
            print(f"\n{build_dir} already configured, skipping setup "
                  f"(use --reconfigure or --wipe to redo it)")
            return
    run(cmd)


def install(build_dir, reinstall):
    if reinstall:
        run(["meson", "compile", "-C", build_dir, "--clean"])
    run(["meson", "install", "-C", build_dir])


def main():
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--reconfigure", action="store_true",
                        help="re-run 'meson setup --reconfigure' on existing build dirs")
    parser.add_argument("--wipe", action="store_true",
                        help="re-run 'meson setup --wipe' on existing build dirs")
    parser.add_argument("--reinstall", action="store_true",
                        help="clean each build before installing to force a full rebuild")
    parser.add_argument("--force", action="store_true",
                        help="shorthand for --wipe --reinstall")
    parser.add_argument("--only", nargs="+", choices=CONFIGS, metavar="NAME",
                        help=f"only handle these configs: {', '.join(CONFIGS)}")
    parser.add_argument("--no-install", action="store_true",
                        help="only run setup, skip install")
    args = parser.parse_args()

    if args.force:
        args.wipe = args.reinstall = True

    names = args.only or list(CONFIGS)

    for name in names:
        build_dir, native_file = CONFIGS[name]
        setup(build_dir, native_file, args.reconfigure, args.wipe)

    if not args.no_install:
        for name in names:
            build_dir, _ = CONFIGS[name]
            install(build_dir, args.reinstall)

    print("\nDone.")


if __name__ == "__main__":
    main()