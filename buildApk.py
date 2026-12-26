#!/usr/bin/env python3
# SPDX-License-Identifier: BSD-3-Clause
"""Builds Owl 3D's APK, signs it, installs it and opens it.

The user, 2026-12-25: "Faz um buildapk.py no owl3d local e um action que monta
o apk no gh". The cloud (.github/workflows/build-apk.yml) runs this same file,
so the two never build in different ways.

  ./buildApk.py              the app: build, sign, install, open
  ./buildApk.py -D           the test one beside it (com.rocha.owl3d.debug)
  ./buildApk.py -x           the app at its fastest; slower to build
  ./buildApk.py -g           the same, but the cloud builds it
  ./buildApk.py -n           only the APK, into apk/
  ./buildApk.py -xg          letters combine: the fastest one, by the cloud
  ./buildApk.py -l           what this machine has, and what is missing

On the phone it runs in native Termux: called from the Fedora container, it
goes there by itself (native). On a computer it takes the Qt and the SDK it
finds, or the ones $QT_HOST, $QT_ANDROID, $ANDROID_HOME and $ANDROID_NDK_HOME
name.

The app is signed with ~/.android/release.keystore (its password in
release.pass, beside it), and with no other key: without it the APK is left as
...-unsigned.apk. The test one takes ~/.android/debug.keystore. An install
that Android refuses stays refused: nothing here ever uninstalls an app.

Each run's log is in logs/ (the 20 newest).
"""

from __future__ import annotations

import argparse
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
import time
import zipfile
from collections.abc import Mapping, Sequence
from dataclasses import dataclass, field, replace
from pathlib import Path
from typing import NoReturn, TextIO, cast

ROOT = Path(__file__).resolve().parent
REPO = "JoaoRoch4/owl3d"
ACTIVITY = "org.qtproject.qt.android.bindings.QtActivity"
QT = "6.12"
"""The Qt the app needs: the newest of these that is found."""
NDK = "30.0.16248370"
LOGS_KEPT = 20

TERMUX = Path("/data/data/com.termux/files")
SHARED = Path("/storage/emulated/0/Download")
"""Where Shizuku's shell reads: not Termux's own folders."""

REFUSED = "status code 429"
WAITS = (60, 180)
"""Seconds before each new try when Maven refuses this machine (429)."""
POLL = 15
"""Seconds between two looks at the cloud."""


@dataclass(frozen=True)
class Variant:
    """One of the APKs: a CMake preset, a package and the key it is signed with."""

    preset: str
    package: str
    suffix: str
    keystore: str
    alias: str
    choice: str
    """Its name in build-apk.yml's variant."""
    each_push: bool = True
    """Whether the Build workflow makes it too, or only Build APK, asked to."""

    @property
    def release(self) -> bool:
        """Signed with the release key, and with no other."""
        return self.keystore == "release"

    def optimized(self) -> Variant:
        """The same app, as fast as the compiler makes it: CMakePresets.json."""
        return replace(self, preset=f"{self.preset}-max", suffix=f"{self.suffix}-max",
                       choice=f"{self.choice}-max", each_push=False)


APP = Variant("android", "com.rocha.owl3d", "", "release", "release", "release")
TEST = Variant("android-test", "com.rocha.owl3d.debug", "-test", "debug",
               "androiddebugkey", "debug")


class Stop(Exception):
    """Ends the run with a line for the user, and an exit code."""

    def __init__(self, message: str, code: int = 1) -> None:
        super().__init__(message)
        self.code = code


def home() -> Path:
    return Path(os.environ.get("HOME", "/"))


def on_termux() -> bool:
    return sys.executable.startswith(str(TERMUX))


def in_container() -> bool:
    """The Fedora container on the phone: Termux's files, another Python."""
    return not on_termux() and (TERMUX / "usr").is_dir()


# --- what this machine has ---------------------------------------------------


@dataclass(frozen=True)
class Machine:
    """Where the parts of the build are; None is a missing one."""

    qt_host: Path | None
    qt_android: Path | None
    sdk: Path | None
    ndk: Path | None
    java: Path | None
    jobs: int

    def missing(self) -> list[str]:
        """What stops a build here, each with how to get it."""
        parts = [
            (self.qt_android, f"Qt {QT} for Android ($QT_ANDROID)",
             f".github/qt-download.py {QT}.1 ~/Qt android --addons qtshadertools"),
            (self.qt_host, f"this machine's Qt {QT} ($QT_HOST)",
             "pkg install qt6-qtdeclarative qt6-qtshadertools qt6-qttools"
             if on_termux() else
             f".github/qt-download.py {QT}.1 ~/Qt desktop --addons qtshadertools"),
            (self.sdk, "the Android SDK ($ANDROID_HOME)", "Android's cmdline-tools"),
            (self.ndk, "the NDK ($ANDROID_NDK_HOME)", f"sdkmanager 'ndk;{NDK}'"),
        ]
        lost = [f"{what}: {how}" for path, what, how in parts if path is None]
        lost += [f"{name}: not on the PATH" for name in ("cmake", "ninja")
                 if shutil.which(name) is None]
        return lost

    def environment(self) -> dict[str, str]:
        """What CMakePresets.json reads, over this process's own."""
        names: Mapping[str, Path | None] = {
            "QT_HOST": self.qt_host, "QT_ANDROID": self.qt_android,
            "ANDROID_HOME": self.sdk, "ANDROID_NDK_HOME": self.ndk,
            "JAVA_HOME": self.java}
        found = {name: str(path) for name, path in names.items() if path is not None}
        return {**os.environ, "CCACHE_BASEDIR": str(ROOT), **found}


def version_of(folder: Path) -> tuple[int, ...]:
    return tuple(int(part) for part in re.findall(r"\d+", folder.name))


def newest(folders: Sequence[Path]) -> Path | None:
    return max(folders, key=version_of, default=None)


def named(variable: str) -> Path | None:
    """The folder an environment variable gives; a wrong one is an error."""
    value = os.environ.get(variable)
    if not value:
        return None
    if not Path(value).is_dir():
        raise Stop(f"${variable} is {value}, which isn't a folder", 2)
    return Path(value)


def find_machine(jobs: int | None) -> Machine:
    qt = newest([folder for root in (home() / "Qt", Path("/opt/Qt"))
                 for folder in root.glob(f"{QT}.*")
                 if (folder / "android_arm64_v8a").is_dir()])
    sdk = named("ANDROID_HOME") or next(
        (folder for folder in (home() / "android-sdk", home() / "Android/Sdk",
                               Path("/opt/android-sdk")) if folder.is_dir()), None)
    ndk = named("ANDROID_NDK_HOME")
    if ndk is None and sdk is not None:
        ndks = [folder for folder in (sdk / "ndk").glob("*") if folder.is_dir()]
        ndk = next((folder for folder in ndks if folder.name == NDK), newest(ndks))
    java = named("JAVA_HOME")
    if on_termux():
        usr = TERMUX / "usr"
        host = usr if (usr / "lib/cmake/Qt6").is_dir() else None
        # Gradle's Java, as OwlView's; Termux's own default is an older one.
        java = java or newest(list((usr / "lib/jvm").glob("java-*-openjdk")))
    else:
        host = qt / "gcc_64" if qt and (qt / "gcc_64").is_dir() else None
    # More than three compilers at once, and Android kills Termux.
    return Machine(named("QT_HOST") or host,
                   named("QT_ANDROID") or (qt / "android_arm64_v8a" if qt else None),
                   sdk, ndk, java,
                   jobs or (3 if on_termux() else os.cpu_count() or 4))


def sdk_tool(name: str, machine: Machine) -> str:
    """zipalign, apksigner or aapt2: the SDK's; in Termux, Termux's (ARM)."""
    if not on_termux() and machine.sdk is not None:
        tools = newest(list((machine.sdk / "build-tools").glob("*")))
        if tools is not None and (tools / name).is_file():
            return str(tools / name)
    if found := shutil.which(name):
        return found
    raise Stop(f"no {name}: it comes with the SDK's build-tools (in Termux, "
               f"pkg install {'aapt2' if name != 'apksigner' else name})", 2)


# --- running things ----------------------------------------------------------


@dataclass
class Run:
    """The programs this run calls: on the screen, and in its log."""

    log: TextIO
    env: dict[str, str] = field(default_factory=dict[str, str])

    def say(self, text: str) -> None:
        print(text, flush=True)
        self.log.write(f"{text}\n")
        self.log.flush()

    def stream(self, command: Sequence[str | Path]) -> tuple[int, str]:
        """The command's exit code and its words, shown as they come."""
        words = [str(word) for word in command]
        self.say(f"\n$ {' '.join(words)}")
        kept: list[str] = []
        with subprocess.Popen(words, cwd=ROOT, env=self.env or None, text=True,
                              errors="replace", stdin=subprocess.DEVNULL,
                              stdout=subprocess.PIPE,
                              stderr=subprocess.STDOUT) as child:
            assert child.stdout is not None
            for line in child.stdout:
                self.say(line.rstrip("\n"))
                kept.append(line)
        return child.returncode, "".join(kept)

    def do(self, command: Sequence[str | Path], failed: str) -> str:
        code, said = self.stream(command)
        if code != 0:
            raise Stop(f"{failed} (exit {code})")
        return said

    def ask(self, command: Sequence[str | Path], seconds: int = 60) -> str | None:
        """What the command prints, quietly; None if it fails or isn't there."""
        try:
            done = subprocess.run([str(word) for word in command], cwd=ROOT,
                                  capture_output=True, text=True, timeout=seconds,
                                  errors="replace", stdin=subprocess.DEVNULL,
                                  check=False)
        except (OSError, subprocess.TimeoutExpired):
            return None
        return done.stdout.strip() if done.returncode == 0 else None


def open_log(variant: Variant) -> TextIO:
    folder = ROOT / "logs"
    folder.mkdir(exist_ok=True)
    for old in sorted(folder.glob("buildApk-*.log"),
                      key=lambda log: log.stat().st_mtime)[: 1 - LOGS_KEPT]:
        old.unlink()
    stamp = time.strftime("%Y%m%d-%H%M%S")
    return (folder / f"buildApk-{variant.preset}-{stamp}.log").open("w")


# --- the build ---------------------------------------------------------------


def build(run: Run, variant: Variant, machine: Machine, clean: bool,
          check: bool) -> Path:
    folder = ROOT / "build" / variant.preset
    if clean and folder.exists():
        run.say(f"from nothing: {folder}")
        shutil.rmtree(folder)
    launchers = [f"-DCMAKE_{language}_COMPILER_LAUNCHER=ccache" for language in ("C", "CXX")
                 if shutil.which("ccache")]
    run.do(["cmake", "--preset", variant.preset, *launchers], "the configure failed")
    if check:
        # It fails on a warning itself; the script below has the last word.
        run.stream(["cmake", "--build", folder, "--target", "owl3d_scene_qmllint_json",
                    "--", "-k", "0"])
        run.do([sys.executable, "tools/qmllint_check.py", folder, "."],
               "the QML has something to fix")
    command = ["cmake", "--build", "--preset", variant.preset, "-j", str(machine.jobs)]
    for wait in (*WAITS, None):
        code, said = run.stream(command)
        if code == 0:
            break
        # Only this refusal is worth another try: any other error stays.
        if wait is None or REFUSED not in said:
            raise Stop(f"the build failed (exit {code})")
        run.say(f"Maven refused this machine (429): again in {wait} s")
        time.sleep(wait)
    apk = folder / "android-build" / "owl3d.apk"
    if not apk.is_file():
        raise Stop(f"the build ended well and left no {apk}")
    return apk


def check_apk(run: Run, apk: Path, variant: Variant, machine: Machine) -> None:
    """The right app, of this version, with code for the phone."""
    badging = run.ask([sdk_tool("aapt2", machine), "dump", "badging", apk])
    if badging is None:
        raise Stop(f"{apk} isn't an APK aapt2 can read")
    run.say("\n" + "\n".join(line for line in badging.splitlines() if line.startswith(
        ("package:", "application-label:", "minSdk", "targetSdk", "native-code"))))
    named_ = re.search(r"^package: name='([^']*)'.* versionName='([^']*)'", badging, re.M)
    found = named_.groups() if named_ else ()
    if found != (variant.package, version()):
        raise Stop(f"{apk} is {' '.join(found) or 'nameless'}, "
                   f"not {variant.package} {version()}")
    with zipfile.ZipFile(apk) as inside:
        if not any(name.startswith("lib/arm64-v8a/libowl3d") for name in inside.namelist()):
            raise Stop(f"{apk} has no libowl3d for arm64")


def version() -> str:
    return (ROOT / "VERSION").read_text().split()[0]


def sign(run: Run, apk: Path, variant: Variant, machine: Machine) -> tuple[Path, bool]:
    """The APK in apk/, and whether it is signed."""
    folder = ROOT / "apk"
    folder.mkdir(exist_ok=True)
    name = f"owl3d-{version()}{variant.suffix}"
    signed = folder / f"{name}.apk"
    signer = sdk_tool("apksigner", machine)
    key = home() / ".android" / f"{variant.keystore}.keystore"
    password = key.with_suffix(".pass")
    if not key.is_file() or (variant.release and not password.is_file()):
        # The test's comes signed by Gradle, with a key it makes when needed.
        if run.ask([signer, "verify", apk]) is not None:
            shutil.copyfile(apk, signed)
            return signed, True
        if not variant.release:
            raise Stop(f"the test APK came unsigned, and there is no {key}")
        unsigned = folder / f"{name}-unsigned.apk"
        shutil.copyfile(apk, unsigned)
        run.say(f"no {key} with its {password.name}: left unsigned")
        return unsigned, False
    with tempfile.TemporaryDirectory() as scratch:
        aligned = Path(scratch) / "aligned.apk"
        # Pages of 16 KB for the libraries, as Android asks since 15.
        run.do([sdk_tool("zipalign", machine), "-P", "16", "-f", "4", apk, aligned],
               "zipalign failed")
        run.do([signer, "sign", "--ks", key, "--ks-key-alias", variant.alias, "--ks-pass",
                f"file:{password}" if variant.release else "pass:android",
                "--out", signed, aligned], "the signing failed")
    signed.with_suffix(".apk.idsig").unlink(missing_ok=True)
    run.do([signer, "verify", signed], "the signature doesn't verify")
    return signed, True


# --- the cloud ---------------------------------------------------------------


def github(run: Run, path: str, *more: str) -> dict[str, object]:
    said = run.ask(["gh", "api", f"repos/{REPO}/{path}", *more])
    if said is None:
        raise Stop(f"gh couldn't reach {REPO} (gh auth login?): {path}")
    return cast("dict[str, object]", json.loads(said or "{}"))


def listed(answer: dict[str, object], name: str) -> list[dict[str, object]]:
    return cast("list[dict[str, object]]", answer.get(name, []))


def from_cloud(run: Run, variant: Variant, scratch: Path) -> Path:
    """The cloud's APK of this commit: made already, on its way, or asked for."""
    commit = run.ask(["git", "rev-parse", "HEAD"])
    branch = run.ask(["git", "rev-parse", "--abbrev-ref", "HEAD"])
    if commit is None or branch is None:
        raise Stop("this isn't a git checkout: the cloud builds a commit")
    if run.ask(["git", "status", "--porcelain", "--untracked-files=no"]):
        run.say("the changes not committed here aren't in the cloud's APK")
    artifact = f"owl3d-{variant.preset}"
    makers = ("Build", "Build APK") if variant.each_push else ("Build APK",)
    asked = False
    told = ""
    while True:
        waiting = ""
        runs = listed(github(run, f"actions/runs?head_sha={commit}&per_page=30"),
                      "workflow_runs")
        for one in (one for one in runs if one["name"] in makers):
            for made in listed(github(run, f"actions/runs/{one['id']}/artifacts"), "artifacts"):
                if made["name"] == artifact and not made["expired"]:
                    run.say(f"the cloud's APK: {one['html_url']}")
                    return download(run, int(cast(int, made["id"])), scratch)
            if one["status"] != "completed":
                waiting = str(one["html_url"])
            elif asked and one["event"] == "workflow_dispatch":
                raise Stop(f"the cloud's build ended {one['conclusion']}: {one['html_url']}")
        if not waiting and not asked:
            if run.ask(["gh", "api", "-X", "POST",
                        f"repos/{REPO}/actions/workflows/build-apk.yml/dispatches",
                        "-f", f"ref={branch}", "-f", f"inputs[variant]={variant.choice}"]) is None:
                raise Stop(f"the cloud didn't take {branch}: is this commit pushed?")
            run.say(f"asked the cloud for {branch}'s APK")
            asked = True
        elif waiting and waiting != told:
            run.say(f"the cloud is building it: {waiting}")
            told = waiting
        time.sleep(POLL)


def download(run: Run, artifact: int, scratch: Path) -> Path:
    archive = scratch / "artifact.zip"
    with archive.open("wb") as out:
        if subprocess.run(["gh", "api", f"repos/{REPO}/actions/artifacts/{artifact}/zip"],
                          stdout=out, check=False).returncode != 0:
            raise Stop("the download failed")
    with zipfile.ZipFile(archive) as inside:
        apks = [name for name in inside.namelist() if name.endswith(".apk")]
        if len(apks) != 1:
            raise Stop(f"the cloud's artifact has {len(apks)} APKs")
        return Path(inside.extract(apks[0], scratch))


# --- the phone ---------------------------------------------------------------


def adb_serial(run: Run) -> str | None:
    """The phone adb reaches: $ADB_SERIAL, native's, or the only one there."""
    if serial := os.environ.get("ADB_SERIAL"):
        return serial
    if serial := run.ask(["native", "--adb"], 90):
        return serial.splitlines()[-1].strip()
    devices = [line.split("\t")[0] for line in (run.ask(["adb", "devices"]) or "").splitlines()
               if line.endswith("\tdevice")]
    if len(devices) > 1:
        raise Stop(f"adb sees {len(devices)} devices: say which in $ADB_SERIAL")
    return devices[0] if devices else None


def install(run: Run, apk: Path, variant: Variant) -> None:
    start = f"am start -n {variant.package}/{ACTIVITY}"
    if serial := adb_serial(run):
        code, said = run.stream(["adb", "-s", serial, "install", "-r", "-g", apk])
        shell: list[str | Path] = ["adb", "-s", serial, "shell", start]
    elif on_termux() and run.ask(["rish", "-c", "true"], 30) is not None:
        shared = SHARED / apk.name
        inner = f"/data/local/tmp/{apk.name}"
        shutil.copyfile(apk, shared)
        code, said = run.stream(["rish", "-c", f"cp {shared} {inner}; pm install -r -g "
                                 f"{inner}; rm -f {inner}"])
        shared.unlink(missing_ok=True)
        shell = ["rish", "-c", start]
    else:
        raise Stop(f"no phone to install on (adb, $ADB_SERIAL or Shizuku): {apk}")
    if "INSTALL_FAILED_UPDATE_INCOMPATIBLE" in said:
        raise Stop(f"{variant.package} is installed with another key, and Android refuses "
                   "this one over it. Nothing was uninstalled: that would erase its settings.")
    # rish ends with 0 whatever happened: pm's own word counts.
    if code != 0 or "Success" not in said:
        raise Stop("the install failed")
    run.do(shell, "it is installed, but didn't open")


# --- the run -----------------------------------------------------------------


def arguments(words: Sequence[str]) -> argparse.Namespace:
    parser = argparse.ArgumentParser(
        description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("-D", "--debug", action="store_true",
                        help="the test APK, com.rocha.owl3d.debug, beside the app")
    parser.add_argument("-x", "--max", action="store_true",
                        help="as fast as the compiler makes it: a slower build, for keeps")
    parser.add_argument("-g", "--cloud", action="store_true",
                        help="the cloud's APK of this commit, built there if it isn't yet")
    parser.add_argument("-n", "--no-install", action="store_true", help="only the APK, in apk/")
    parser.add_argument("-c", "--clean", action="store_true", help="the build folder from nothing")
    parser.add_argument("-C", "--check", action="store_true",
                        help="qmllint too: a finding stops before the APK")
    parser.add_argument("-j", "--jobs", type=int, metavar="N",
                        help="compilers at once (3 on the phone, else one a core)")
    parser.add_argument("-l", "--list", action="store_true",
                        help="what this machine has and what is missing, and nothing else")
    return parser.parse_args(words)


def show(machine: Machine) -> int:
    for name, value in (("Qt, the phone's", machine.qt_android), ("Qt, this machine's", machine.qt_host),
                        ("Android SDK", machine.sdk), ("NDK", machine.ndk),
                        ("Java", machine.java or shutil.which("java")), ("jobs", machine.jobs),
                        ("ccache", shutil.which("ccache")),
                        ("release key", key if (key := home() / ".android/release.keystore").is_file()
                         else None)):
        print(f"{name:20} {value if value is not None else '-'}")
    lost = machine.missing()
    print("\nmissing:\n  " + "\n  ".join(lost) if lost else "\nnothing is missing")
    return 2 if lost else 0


def to_termux(words: Sequence[str]) -> NoReturn:
    os.chdir(ROOT)
    os.execvp("native", ["native", "python3", "buildApk.py", *words])


def main(words: Sequence[str]) -> int:
    wanted = arguments(words)
    if in_container():
        to_termux(words)
    machine = find_machine(wanted.jobs)
    if wanted.list:
        return show(machine)
    variant = TEST if wanted.debug else APP
    if wanted.max:
        variant = variant.optimized()
    began = time.monotonic()
    with open_log(variant) as log, tempfile.TemporaryDirectory() as scratch:
        run = Run(log)
        try:
            if wanted.cloud:
                apk = from_cloud(run, variant, Path(scratch))
            else:
                if lost := machine.missing():
                    raise Stop("this machine can't build it (-g asks the cloud). "
                               "Missing:\n  " + "\n  ".join(lost), 2)
                run.env = machine.environment()
                apk = build(run, variant, machine, wanted.clean, wanted.check)
            check_apk(run, apk, variant, machine)
            apk, signed = sign(run, apk, variant, machine)
            run.say(f"\n{apk.relative_to(ROOT)}: {apk.stat().st_size / 1e6:.1f} MB")
            if not wanted.no_install:
                if not signed:
                    raise Stop("an unsigned APK can't be installed")
                install(run, apk, variant)
            run.say(f"done in {time.monotonic() - began:.0f} s")
        except Stop as why:
            run.say(f"\nbuildApk: {why}")
            return why.code
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main(sys.argv[1:]))
    except Stop as stopped:
        sys.exit(f"buildApk: {stopped}")
    except KeyboardInterrupt:
        sys.exit(130)
