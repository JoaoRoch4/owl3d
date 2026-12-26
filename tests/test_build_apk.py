#!/usr/bin/env python3
# SPDX-License-Identifier: BSD-3-Clause
"""buildApk.py against fake tools: what it calls, in which order, and what it
never does. Nothing here builds, signs or installs for real.

  python3 tests/test_build_apk.py
"""

from __future__ import annotations

import contextlib
import io
import json
import os
import sys
import tempfile
import unittest
import zipfile
from collections.abc import Mapping, Sequence
from pathlib import Path
from unittest import mock

sys.path.insert(0, str(Path(__file__).resolve().parent.parent))
import buildApk  # noqa: E402

# Every fake is this one program under another name: it writes down how it was
# called, and answers what the test left for it in answers.json, as
# [exit code, words] for "<name>" or "<name> <first word that matches>".
FAKE = """#!{python}
import json, pathlib, shutil, sys, zipfile
box = pathlib.Path({box!r})
name, words = pathlib.Path(sys.argv[0]).name, sys.argv[1:]
with (box / "calls").open("a") as calls:
    calls.write(" ".join([name, *words]) + "\\n")
answers = json.loads((box / "answers.json").read_text())
line = " ".join([name, *words])
for key, replies in answers.items():
    if key in line:
        code, said = replies.pop(0) if len(replies) > 1 else replies[0]
        (box / "answers.json").write_text(json.dumps(answers))
        if said.startswith("file:"):
            sys.stdout.buffer.write(pathlib.Path(said[5:]).read_bytes())
        else:
            print(said)
        if code:
            sys.exit(code)
        break
if name == "cmake" and "--build" in words:
    preset = words[words.index("--preset") + 1]
    apk = box / "root/build" / preset / "android-build/owl3d.apk"
    apk.parent.mkdir(parents=True, exist_ok=True)
    shutil.copyfile(box / "built.apk", apk)
if name == "zipalign":
    shutil.copyfile(words[-2], words[-1])
if name == "apksigner" and words[0] == "sign":
    shutil.copyfile(words[-1], words[words.index("--out") + 1])
"""

BADGING = "package: name='{package}' versionCode='1' versionName='1.2.3'\nnative-code: 'arm64-v8a'"


class BuildApk(unittest.TestCase):
    def setUp(self) -> None:
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.box = Path(folder.name)
        self.root = self.box / "root"
        self.home = self.box / "home"
        for made in (self.root, self.home / ".android", self.box / "bin",
                     self.home / "Qt/6.12.1/android_arm64_v8a", self.home / "Qt/6.12.1/gcc_64",
                     self.home / "android-sdk/ndk/30.0.16248370"):
            made.mkdir(parents=True)
        (self.root / "VERSION").write_text("1.2.3\n")
        with zipfile.ZipFile(self.box / "built.apk", "w") as apk:
            apk.writestr("lib/arm64-v8a/libowl3d_arm64-v8a.so", "code")
        for name in ("cmake", "ninja", "ccache", "aapt2", "zipalign", "apksigner", "adb", "gh", "git"):
            self.fake(name)
        self.answer({"dump badging": [[0, BADGING.format(package="com.rocha.owl3d")]],
                     "adb devices": [[0, "List of devices attached\nphone\tdevice"]],
                     " install ": [[0, "Success"]]})
        python = str(Path(sys.executable).resolve().parent)
        for patch in (
                mock.patch.object(buildApk, "ROOT", self.root),
                mock.patch.object(buildApk, "TERMUX", self.box / "termux"),
                mock.patch.object(buildApk, "WAITS", (0, 0)),
                mock.patch.object(buildApk, "POLL", 0),
                mock.patch.dict(os.environ, {"PATH": f"{self.box / 'bin'}:{python}",
                                             "HOME": str(self.home)}, clear=True)):
            patch.start()
            self.addCleanup(patch.stop)

    def fake(self, name: str) -> None:
        path = self.box / "bin" / name
        path.write_text(FAKE.format(python=sys.executable, box=str(self.box)))
        path.chmod(0o755)

    def answer(self, more: Mapping[str, Sequence[Sequence[object]]]) -> None:
        kept = self.box / "answers.json"
        old: dict[str, object] = json.loads(kept.read_text()) if kept.exists() else {}
        # The newest first: the first that matches answers.
        kept.write_text(json.dumps({**more, **{k: v for k, v in old.items() if k not in more}}))

    def key(self, name: str) -> None:
        (self.home / ".android" / f"{name}.keystore").write_text("key")
        if name == "release":
            (self.home / ".android/release.pass").write_text("secret")

    def run_it(self, *words: str) -> tuple[int, str]:
        out = io.StringIO()
        with contextlib.redirect_stdout(out):
            code = buildApk.main(words)
        return code, out.getvalue()

    def calls(self, part: str = "") -> list[str]:
        path = self.box / "calls"
        return [line for line in (path.read_text().splitlines() if path.exists() else [])
                if part in line]

    def assertOrder(self, parts: Sequence[str]) -> None:
        said = self.calls()
        at = [next((i for i, line in enumerate(said) if part in line), -1) for part in parts]
        self.assertTrue(-1 not in at and at == sorted(at), f"{list(zip(parts, at))} in {said}")

    def tearDown(self) -> None:
        self.assertEqual(self.calls("uninstall"), [], "it never uninstalls")

    def test_the_app_is_built_signed_installed_and_opened(self) -> None:
        self.key("release")
        code, said = self.run_it()
        self.assertEqual(code, 0, said)
        self.assertOrder(["cmake --preset android", "cmake --build --preset android", "zipalign -P 16",
                          "apksigner sign", "apksigner verify", "adb -s phone install -r -g",
                          "am start -n com.rocha.owl3d/"])
        self.assertIn("--ks-key-alias release", self.calls("apksigner sign")[0])
        self.assertNotIn("secret", said)
        self.assertTrue((self.root / "apk/owl3d-1.2.3.apk").is_file())
        self.assertEqual(len(list((self.root / "logs").glob("buildApk-android-*.log"))), 1)

    def test_without_the_release_key_it_stays_unsigned(self) -> None:
        self.key("debug")  # Another key never takes its place.
        self.answer({"apksigner verify": [[1, "DOES NOT VERIFY"]]})
        code, said = self.run_it("-n")
        self.assertEqual(code, 0, said)
        self.assertTrue((self.root / "apk/owl3d-1.2.3-unsigned.apk").is_file())
        self.assertEqual(self.calls("apksigner sign"), [])
        code, said = self.run_it()
        self.assertEqual(code, 1, said)
        self.assertEqual(self.calls(" install "), [])

    def test_the_test_one_has_its_own_package_and_key(self) -> None:
        self.key("release")
        self.key("debug")
        self.answer({"dump badging": [[0, BADGING.format(package="com.rocha.owl3d.debug")]]})
        code, said = self.run_it("-D")
        self.assertEqual(code, 0, said)
        self.assertIn("debug.keystore", self.calls("apksigner sign")[0])
        self.assertOrder(["cmake --build --preset android-test", "am start -n com.rocha.owl3d.debug/"])

    def test_the_fastest_is_the_same_app_with_the_same_key(self) -> None:
        self.key("release")
        code, said = self.run_it("-x")
        self.assertEqual(code, 0, said)
        self.assertOrder(["cmake --preset android-max", "cmake --build --preset android-max",
                          "am start -n com.rocha.owl3d/"])
        self.assertIn("release.keystore", self.calls("apksigner sign")[0])
        self.assertTrue((self.root / "apk/owl3d-1.2.3-max.apk").is_file())

    def test_the_fastest_waits_for_the_release_key_too(self) -> None:
        self.key("debug")
        self.answer({"apksigner verify": [[1, "DOES NOT VERIFY"]]})
        code, said = self.run_it("-xn")
        self.assertEqual(code, 0, said)
        self.assertTrue((self.root / "apk/owl3d-1.2.3-max-unsigned.apk").is_file())
        self.assertEqual(self.calls("apksigner sign"), [])

    def test_the_fastest_test_one_is_the_test_one(self) -> None:
        self.key("debug")
        self.answer({"dump badging": [[0, BADGING.format(package="com.rocha.owl3d.debug")]]})
        code, said = self.run_it("-Dxn")
        self.assertEqual(code, 0, said)
        self.assertOrder(["cmake --build --preset android-test-max", "apksigner sign"])
        self.assertTrue((self.root / "apk/owl3d-1.2.3-test-max.apk").is_file())

    def test_the_wrong_app_is_not_signed(self) -> None:
        self.key("release")
        self.answer({"dump badging": [[0, BADGING.format(package="com.other")]]})
        code, said = self.run_it()
        self.assertEqual(code, 1, said)
        self.assertEqual(self.calls("apksigner sign") + self.calls(" install "), [])

    def test_only_mavens_refusal_is_tried_again(self) -> None:
        refusal = [1, "Received status code 429 from server: Too Many Requests"]
        self.answer({"cmake --build": [refusal, [0, "built"]]})
        self.assertEqual(self.run_it("-n")[0], 0)
        self.assertEqual(len(self.calls("cmake --build")), 2)
        self.answer({"cmake --build": [[1, "error: no member named 'x'"]]})
        self.assertEqual(self.run_it("-n")[0], 1)
        self.assertEqual(len(self.calls("cmake --build")), 3)
        self.answer({"cmake --build": [refusal]})
        self.assertEqual(self.run_it("-n")[0], 1)
        self.assertEqual(len(self.calls("cmake --build")), 6)

    def test_another_key_on_the_phone_is_told_and_left_alone(self) -> None:
        self.key("release")
        self.answer({" install ": [[1, "Failure [INSTALL_FAILED_UPDATE_INCOMPATIBLE: x]"]]})
        code, said = self.run_it()
        self.assertEqual(code, 1)
        self.assertIn("Nothing was uninstalled", said)
        self.assertEqual(self.calls("am start"), [])

    def test_no_phone_keeps_the_apk(self) -> None:
        self.key("release")
        self.answer({"adb devices": [[0, "List of devices attached"]]})
        code, said = self.run_it()
        self.assertEqual(code, 1)
        self.assertIn("no phone", said)
        self.assertTrue((self.root / "apk/owl3d-1.2.3.apk").is_file())

    def test_shizuku_installs_when_adb_reaches_no_phone(self) -> None:
        self.key("release")
        self.fake("rish")
        self.answer({"adb devices": [[0, "List of devices attached"]],
                     # rish ends with 0 even when pm failed.
                     "pm install": [[0, "Failure [INSTALL_FAILED_INVALID_APK]"], [0, "Success"]]})
        with mock.patch.object(buildApk, "on_termux", return_value=True), \
                mock.patch.object(buildApk, "SHARED", self.box):
            (self.box / "termux/usr/lib/cmake/Qt6").mkdir(parents=True)
            with mock.patch.object(buildApk, "in_container", return_value=False):
                self.assertEqual(self.run_it()[0], 1)
                self.assertEqual(self.calls("am start"), [])
                code, said = self.run_it()
        self.assertEqual(code, 0, said)
        self.assertOrder(["pm install -r -g /data/local/tmp/owl3d-1.2.3.apk",
                          "rish -c am start -n com.rocha.owl3d/"])
        self.assertFalse((self.box / "owl3d-1.2.3.apk").exists())

    def test_what_is_missing_is_said_before_anything_runs(self) -> None:
        with mock.patch.dict(os.environ, {"HOME": str(self.box / "empty")}), \
                mock.patch.object(buildApk, "newest", return_value=None):
            code, said = self.run_it()
        self.assertEqual(code, 2)
        self.assertIn("for Android ($QT_ANDROID)", said)
        self.assertEqual(self.calls("cmake"), [])

    def test_clean_empties_only_its_own_folder(self) -> None:
        for preset in ("android", "android-test"):
            (self.root / "build" / preset).mkdir(parents=True)
            (self.root / "build" / preset / "old").write_text("")
        self.assertEqual(self.run_it("-nc")[0], 0)
        self.assertFalse((self.root / "build/android/old").exists())
        self.assertTrue((self.root / "build/android-test/old").exists())

    def test_the_container_hands_over_to_termux(self) -> None:
        (self.box / "termux/usr").mkdir(parents=True)
        with mock.patch.object(os, "execvp", side_effect=SystemExit) as gone, \
                mock.patch.object(os, "chdir"), self.assertRaises(SystemExit):
            buildApk.main(["-Dc", "-j", "2"])
        gone.assert_called_once_with(
            "native", ["native", "python3", "buildApk.py", "-Dc", "-j", "2"])

    def cloud(self, runs: Sequence[Sequence[object]]) -> None:
        with zipfile.ZipFile(self.box / "artifact.zip", "w") as archive:
            archive.write(self.box / "built.apk", "owl3d-1.2.3-unsigned.apk")
        self.answer({"artifacts/7/zip": [[0, f"file:{self.box / 'artifact.zip'}"]],
                     "runs/5/artifacts": [[0, json.dumps({"artifacts": []})]],
                     "actions/runs?": runs, "git rev-parse --abbrev-ref": [[0, "main"]],
                     "git rev-parse HEAD": [[0, "abc"]]})

    def test_the_clouds_apk_is_asked_for_and_awaited(self) -> None:
        self.key("release")
        one = {"id": 5, "name": "Build APK", "event": "workflow_dispatch", "html_url": "the-run",
               "conclusion": "success"}
        self.cloud([[0, json.dumps({"workflow_runs": []})],
                    [0, json.dumps({"workflow_runs": [{**one, "status": "in_progress"}]})],
                    [0, json.dumps({"workflow_runs": [{**one, "status": "completed"}]})]])
        made = {"name": "owl3d-android", "id": 7, "expired": False}
        self.answer({"runs/5/artifacts": [[0, json.dumps({"artifacts": []})],
                                          [0, json.dumps({"artifacts": [made]})]]})
        code, said = self.run_it("-g")
        self.assertEqual(code, 0, said)
        self.assertEqual(len(self.calls("build-apk.yml/dispatches")), 1)
        self.assertIn("-f ref=main -f inputs[variant]=release", self.calls("dispatches")[0])
        self.assertEqual(self.calls("cmake"), [])
        self.assertOrder(["build-apk.yml/dispatches", "artifacts/7/zip", "apksigner sign", " install "])

    def test_the_fastest_is_asked_for_though_a_push_is_building(self) -> None:
        self.key("release")
        push = {"id": 4, "name": "Build", "event": "push", "html_url": "the-push",
                "conclusion": None, "status": "in_progress"}
        mine = {"id": 5, "name": "Build APK", "event": "workflow_dispatch", "html_url": "the-run",
                "conclusion": "success", "status": "completed"}
        self.cloud([[0, json.dumps({"workflow_runs": [push]})],
                    [0, json.dumps({"workflow_runs": [push, mine]})]])
        made = {"name": "owl3d-android-max", "id": 7, "expired": False}
        self.answer({"runs/5/artifacts": [[0, json.dumps({"artifacts": [made]})]]})
        code, said = self.run_it("-xg")
        self.assertEqual(code, 0, said)
        self.assertIn("inputs[variant]=release-max", self.calls("dispatches")[0])
        self.assertTrue((self.root / "apk/owl3d-1.2.3-max.apk").is_file())

    def test_a_red_build_in_the_cloud_ends_the_wait(self) -> None:
        red = {"id": 5, "name": "Build APK", "event": "workflow_dispatch", "html_url": "the-run",
               "conclusion": "failure", "status": "completed"}
        self.cloud([[0, json.dumps({"workflow_runs": []})],
                    [0, json.dumps({"workflow_runs": [red]})]])
        code, said = self.run_it("-g")
        self.assertEqual(code, 1)
        self.assertIn("ended failure: the-run", said)
        self.assertEqual(self.calls(" install "), [])


if __name__ == "__main__":
    unittest.main()
