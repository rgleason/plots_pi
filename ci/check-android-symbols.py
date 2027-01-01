#!/usr/bin/env python3
"""Fail the Android build if OpenCPN could not load the plugin.

OpenCPN for Android has wxWidgets inside its own library, libgorp.so, which lacks
the classes OpenCPN doesn't use itself (wxChoicebook, for example). A plugin that
needs one of them compiles and links, but Android refuses to load it and OpenCPN
reports it as incompatible. This looks up every symbol the plugin requires in the
libraries it names, using the libgorp.so of the plugin's API version.

usage: check-android-symbols.py --kit OCPNAndroidCommon-master --ndk /opt/android/ndk
                                [--cmake CMakeLists.txt] libplugin_pi.so...
"""
import argparse
from pathlib import Path
import re
import struct
import sys

SHT_DYNAMIC, SHT_DYNSYM = 6, 11
DT_NEEDED = 1
STB_WEAK = 2
EM_AARCH64 = 183


class Library:
    """The dynamic symbols and needed libraries of a 64-bit ARM shared library."""

    def __init__(self, path):
        data = Path(path).read_bytes()
        if data[:6] != b"\x7fELF\x02\x01" or struct.unpack_from("<H", data, 18)[0] != EM_AARCH64:
            raise ValueError(f"{path} is not an arm64 library")
        table, = struct.unpack_from("<Q", data, 40)
        size, count = struct.unpack_from("<HH", data, 58)
        # type, offset, size, link of each section
        sections = [(s[1], s[4], s[5], s[6]) for s in
                    (struct.unpack_from("<IIQQQQIIQQ", data, table + i * size) for i in range(count))]

        def text(section, offset):
            start = sections[section][1] + offset
            return data[start:data.index(b"\0", start)].decode()

        self.needed, self.required, self.exported = [], set(), set()
        for kind, offset, length, link in sections:
            if kind == SHT_DYNAMIC:
                for tag, value in struct.iter_unpack("<qQ", data[offset:offset + length]):
                    if tag == DT_NEEDED:
                        self.needed.append(text(link, value))
            elif kind == SHT_DYNSYM:
                for name, info, _, section, _, _ in struct.iter_unpack("<IBBHQQ", data[offset:offset + length]):
                    if not name:
                        continue
                    if section:
                        self.exported.add(text(link, name))
                    elif info >> 4 != STB_WEAK:  # a missing weak symbol doesn't stop loading
                        self.required.add(text(link, name))
        if not self.exported:
            raise ValueError(f"{path} has no dynamic symbols")


def api_minor(cmake):
    match = re.search(r'^\s*set\(OCPN_API_VERSION_MINOR\s+"?(\d+)', Path(cmake).read_text(encoding="utf-8"), re.M)
    if not match:
        raise ValueError(f"no OCPN_API_VERSION_MINOR in {cmake}")
    return int(match[1])


def library_paths(kit, ndk, minor):
    """File name -> path of every library a plugin can be linked with."""
    gorp = Path(kit, "opencpn", f"API-1{minor}", "libarm64", "libgorp.so")
    if not gorp.is_file():
        raise ValueError(f"the Android kit has no {gorp}")
    sysroots = sorted(Path(ndk).glob("toolchains/llvm/prebuilt/*/sysroot/usr/lib/aarch64-linux-android"))
    if not sysroots:
        raise ValueError(f"no arm64 libraries in the NDK {ndk}")
    found = {}
    # 21 is CMAKE_SYSTEM_VERSION in cmake/android-aarch64-toolchain.cmake
    for folder in (sysroots[0], sysroots[0] / "21", Path(kit, "qt5/build_arm64_O3/qtbase/lib")):
        found.update({path.name: path for path in folder.glob("*.so")})
    found["libgorp.so"] = gorp
    return found


def missing_symbols(plugin, paths):
    library = Library(plugin)
    unknown = [name for name in library.needed if name not in paths]
    if unknown:
        raise ValueError(f"{plugin} needs libraries that are not in the kit or NDK: {', '.join(unknown)}")
    available = set(library.exported)
    for name in library.needed:
        available |= Library(paths[name]).exported
    return sorted(library.required - available)


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--kit", required=True)
    parser.add_argument("--ndk", required=True)
    parser.add_argument("--cmake", default=str(Path(__file__).parents[1] / "CMakeLists.txt"))
    parser.add_argument("plugins", nargs="+")
    args = parser.parse_args(argv)
    failed = False
    try:
        paths = library_paths(args.kit, args.ndk, api_minor(args.cmake))
        for plugin in args.plugins:
            missing = missing_symbols(plugin, paths)
            if missing:
                failed = True
                print(f"ERROR: Android OpenCPN can't load {plugin}; it lacks {len(missing)} symbol(s):")
                for name in missing:
                    print(f"  {name}")
            else:
                print(f"{plugin}: every symbol found, using {paths['libgorp.so']}")
    except (OSError, ValueError) as error:
        print(f"ERROR: {error}")
        return 1
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
