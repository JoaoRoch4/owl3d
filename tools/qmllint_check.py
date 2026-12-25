#!/usr/bin/env python3
# SPDX-License-Identifier: BSD-3-Clause
"""The QML lint's verdict, from qmllint's JSON (the all_qmllint_json target).

  qmllint_check.py <build dir> <source dir>

.qmllint.ini turns the compiler category on: a binding or function that
can't be compiled to typed C++ is a warning, and any warning fails. Except
one note: "Member X of Y can be shadowed". Qt 6.12 never treats a method as
final, nor the properties of Qt's own types, so a call such as
playlist.remove() or a read of MediaPlayer.duration gets it; the binding
still compiles (with a check that the member wasn't overridden), so it
isn't a typing problem and can't be fixed from the app. Everything else is
printed as file:line:column: message [category], and the exit code is 1.
Run the target first (with ninja's -k 0: it fails on a warning itself).
"""

import json
import pathlib
import re
import sys

SHADOWED = re.compile(r"^Member \S+ of .* can be shadowed$")


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    build_dir, source_dir = map(pathlib.Path, sys.argv[1:])
    reports = sorted(build_dir.rglob("*_qmllint.json"))
    if not reports:
        sys.exit(f"qmllint_check: no *_qmllint.json under {build_dir}; "
                 "build the all_qmllint_json target first")
    found = 0
    allowed = 0
    for report in reports:
        for entry in json.loads(report.read_text())["files"]:
            name = entry["filename"]
            try:
                name = str(pathlib.Path(name).relative_to(source_dir.resolve()))
            except ValueError:
                pass
            if not entry.get("success", True) and not entry["warnings"]:
                print(f"{name}: qmllint couldn't read it")
                found += 1
            for warning in entry["warnings"]:
                if warning["type"] == "info":
                    continue
                if SHADOWED.match(warning["message"]):
                    allowed += 1
                    continue
                print(f"{name}:{warning.get('line', 0)}:{warning.get('column', 0)}: "
                      f"{warning['message']} [{warning.get('id', '')}]")
                found += 1
    print(f"qmllint: {found} to fix, {allowed} shadowing notes left as they are")
    sys.exit(1 if found else 0)


if __name__ == "__main__":
    main()
