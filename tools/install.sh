#!/usr/bin/env bash
# SPDX-License-Identifier: BSD-3-Clause
#
# The cloud's newest APK of main, signed with the release key and installed on
# the phone, in Termux:
#
#   tools/install.sh           # sign and install
#   tools/install.sh --sign    # only sign, into apk/
#
# It needs gh (logged in), zipalign, apksigner and, to install, adb with the
# phone connected (ADB_SERIAL, or the one `native --adb` finds). The key stays
# where it is: ~/.android/release.keystore, its password in
# ~/.android/release.pass. It never uninstalls anything.
set -euo pipefail

cd "$(dirname "$0")/.."
repo=JoaoRoch4/owl3d
key=$HOME/.android/release.keystore
pass=$HOME/.android/release.pass
for file in "$key" "$pass"; do
  [ -r "$file" ] || { echo "missing: $file" >&2; exit 1; }
done

run=$(gh run list -R "$repo" --workflow build.yml --branch main --status success \
  --limit 1 --json databaseId --jq '.[0].databaseId // empty')
[ -n "$run" ] || { echo "no green Build of main" >&2; exit 1; }
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
gh run download "$run" -R "$repo" -n owl3d-android -D "$work"
unsigned=$(find "$work" -name '*-unsigned.apk')
[ -n "$unsigned" ] || { echo "run $run has no unsigned APK" >&2; exit 1; }

mkdir -p apk
name=$(basename "$unsigned")
signed=apk/${name%-unsigned.apk}.apk
# Pages of 16 KB for the libraries, as Android asks since 15.
zipalign -P 16 -f 4 "$unsigned" "$work/aligned.apk"
apksigner sign --ks "$key" --ks-key-alias release --ks-pass "file:$pass" \
  --out "$signed" "$work/aligned.apk"
rm -f "$signed.idsig"
apksigner verify "$signed"
echo "signed: $signed (run $run)"
[ "${1:-}" = --sign ] && exit

serial=${ADB_SERIAL:-$(native --adb)}
adb -s "$serial" install -r "$signed"
adb -s "$serial" shell am start -n com.rocha.owl3d/org.qtproject.qt.android.bindings.QtActivity
