#!/usr/bin/env python3
# SPDX-License-Identifier: BSD-3-Clause
"""Qt for Android (and the desktop Qt) straight from download.qt.io, no aqt.

The user, 2026-12-20: "faz o OwlView parar de usar o AQT". The same files
aqtinstall and jurplel/install-qt-action fetched, read from the repository's
Updates.xml, each checked against the SHA-1 published beside it and unpacked
with 7-Zip, as tools/termux/setup-termux.py does on the phone. The layout is
aqt's: <dest>/<version>/android_arm64_v8a and <dest>/<version>/gcc_64.

    .github/qt-download.py 6.12.1 /opt/Qt android
    .github/qt-download.py 6.12.1 /opt/Qt desktop --cache ~/.cache/qt

A finished install leaves `.qt-download` with its version and archives in the
arch's folder, and a second run with the same ones does nothing.
"""

from __future__ import annotations

import argparse
import hashlib
import shutil
import subprocess
import sys
import time
import urllib.error
import urllib.request
from collections.abc import Callable
from dataclasses import dataclass
from http.client import HTTPException
from pathlib import Path
from xml.etree import ElementTree

REPOSITORY = "https://download.qt.io/online/qtsdkrepository"
# The modules the app links (Core, Quick, QuickControls2, Svg, Multimedia,
# Network, Test, the translations) and the tools of its build, as
# setup-termux.py's QT_MODULES and QT_ADDONS.
MODULES = ("qtbase", "qtsvg", "qtdeclarative", "qttools", "qttranslations")
ADDONS = ("qtmultimedia", "qtshadertools", "qtimageformats")


@dataclass(frozen=True)
class Target:
    """Where one kind of Qt lives in Qt's repository, and its folder."""

    folder: str  # aqt's name for it: <dest>/<version>/<folder>
    index: str  # the Updates.xml's folder, after REPOSITORY, with {tag}
    package: str  # the main package's name, with {tag}
    addon: str  # an add-on's package name, with {tag} and {addon}
    extra: tuple[str, ...] = ()  # the main package's modules only it has


TARGETS = {
    "android": Target(
        "android_arm64_v8a",
        "all_os/android/qt6_{tag}/qt6_{tag}_arm64_v8a",
        "qt.qt6.{tag}.android_arm64_v8a",
        "qt.qt6.{tag}.addons.{addon}.android_arm64_v8a",
    ),
    "desktop": Target(
        "gcc_64",
        "linux_x64/desktop/qt6_{tag}/qt6_{tag}",
        "qt.qt6.{tag}.linux_gcc_64",
        "qt.qt6.{tag}.addons.{addon}.linux_gcc_64",
        # The ICU this Qt links (no distribution ships that version), and the
        # Wayland platform (x11.yml's SCREEN=wayland).
        ("icu", "qtwayland"),
    ),
}


# Seconds before each new try. download.qt.io sometimes takes over a minute to
# answer, and one silence used to throw a whole build away (2026-12-25).
WAITS = (5, 20, 60)


def patiently[T](what: str, attempt: Callable[[], T]) -> T:
    """attempt(), again after each of WAITS when the network fails it.

    A 4xx is an answer, not a failure: a wrong address stays wrong.
    """
    for wait in WAITS:
        try:
            return attempt()
        except (OSError, HTTPException) as error:
            if isinstance(error, urllib.error.HTTPError) and error.code < 500 and error.code != 429:
                raise
            print(f"qt-download: {what}: {error!r}; again in {wait} s", flush=True)
            time.sleep(wait)
    return attempt()


def read_url(url: str) -> bytes:
    def read() -> bytes:
        with urllib.request.urlopen(url, timeout=60) as response:
            return response.read()

    return patiently(url, read)


def archives(version: str, target: Target, addons: tuple[str, ...]) -> list[str]:
    """The archives' URLs: every module and add-on the build needs, once."""
    tag = version.replace(".", "")
    base = f"{REPOSITORY}/{target.index.format(tag=tag)}"
    updates = ElementTree.fromstring(read_url(f"{base}/Updates.xml"))
    modules = MODULES + target.extra
    wanted = {target.package.format(tag=tag): modules}
    for addon in addons:
        wanted[target.addon.format(tag=tag, addon=addon)] = (addon,)
    urls: list[str] = []
    found: list[str] = []
    for package in updates.findall("PackageUpdate"):
        name = package.findtext("Name") or ""
        if name not in wanted:
            continue
        stamp = package.findtext("Version") or ""
        for archive in (package.findtext("DownloadableArchives") or "").split(","):
            archive = archive.strip()
            module = archive.split("-")[0]
            # Not the debug symbols nor the modules the build doesn't use.
            if archive and module in wanted[name] and "debug-symbols" not in archive:
                urls.append(f"{base}/{name}/{stamp}{archive}")
                found.append(module)
    expected = sorted(modules + addons)
    if sorted(found) != expected:
        sys.exit(f"qt-download: Qt {version} ({target.folder}): found {sorted(found)}, "
                 f"expected {expected} in {base}/Updates.xml")
    return urls


def download(url: str, local: Path) -> None:
    """url into local, checked against the SHA-1 Qt publishes beside it."""
    want = read_url(url + ".sha1").decode().split()[0].lower()
    if local.exists() and hashlib.sha1(local.read_bytes()).hexdigest() == want:
        return
    local.parent.mkdir(parents=True, exist_ok=True)
    partial = local.with_name(local.name + ".part")

    def fetch() -> None:
        digest = hashlib.sha1()
        with urllib.request.urlopen(url, timeout=120) as response, partial.open("wb") as out:
            while chunk := response.read(1 << 20):
                digest.update(chunk)
                out.write(chunk)
        # A connection cut halfway ends the loop above without an error.
        if digest.hexdigest() != want:
            partial.unlink()
            raise OSError(f"SHA-1 {digest.hexdigest()}, expected {want}")

    patiently(url, fetch)
    partial.replace(local)


def seven_zip() -> str:
    for name in ("7z", "7zz", "7za"):
        if found := shutil.which(name):
            return found
    sys.exit("qt-download: no 7-Zip (7z, 7zz or 7za): install 7zip or p7zip-full")


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("version", help="Qt's version, e.g. 6.12.1")
    parser.add_argument("dest", type=Path, help="the Qt root (aqt's -O)")
    parser.add_argument("target", choices=sorted(TARGETS))
    parser.add_argument("--addons", nargs="*", default=list(ADDONS),
                        help=f"the add-ons (default: {' '.join(ADDONS)})")
    parser.add_argument("--cache", type=Path,
                        help="where the archives are kept (default: not kept)")
    args = parser.parse_args()

    target = TARGETS[args.target]
    folder = args.dest / args.version / target.folder
    urls = archives(args.version, target, tuple(args.addons))
    stamp = folder / ".qt-download"
    record = "\n".join([args.version, "icu in lib", *sorted(u.rsplit("/", 1)[1] for u in urls)]) + "\n"
    if stamp.exists() and stamp.read_text() == record:
        print(f"qt-download: Qt {args.version} ({target.folder}) already in {folder}")
        return 0
    cache = args.cache or args.dest / ".qt-download-cache"
    unpack = seven_zip()
    folder.mkdir(parents=True, exist_ok=True)
    for url in urls:
        local = cache / url.rsplit("/", 1)[1]
        download(url, local)
        # ICU's archive holds its libraries bare; Qt's own look in lib/.
        into = folder / "lib" if "icu-" in local.name else folder
        subprocess.run([unpack, "x", "-aoa", "-bd", f"-o{into}", str(local)],
                       check=True, stdout=subprocess.DEVNULL)
        print(f"qt-download: {local.name}")
    if args.cache is None:
        shutil.rmtree(cache, ignore_errors=True)
    # Qt that can't load its own libraries stops here, not after the 25 min
    # of a cold configure (2026-12-23).
    if args.target == "desktop":
        subprocess.run([folder / "bin" / "qtpaths6", "--qt-version"], check=True)
    stamp.write_text(record)
    print(f"qt-download: Qt {args.version} ({target.folder}) in {folder}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
