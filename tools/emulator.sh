#!/usr/bin/env bash
# SPDX-License-Identifier: BSD-3-Clause
#
# The app in an Android emulator, as a person uses it: opened, turned, taken to
# the other place, made of stone, and its settings opened and closed by Back.
# Writes a picture of each step and logcat into <out>.
#
#   tools/emulator.sh <apk> <out>      ($IMAGE: the system image; needs KVM)
#
# $QT_LOG: Qt's logging rules for the app ("qt.qpa.*=true"), into logcat. When
# a step fails, threads.txt and stacks.txt say where each thread of it stood.
set -euo pipefail

apk=$1
out=$2
mkdir -p "$out"
export PATH="$ANDROID_HOME/platform-tools:$PATH" ANDROID_AVD_HOME="$HOME/.android/avd"
mkdir -p "$ANDROID_AVD_HOME"
sdk="$ANDROID_HOME/cmdline-tools/latest/bin"
yes | "$sdk/sdkmanager" --licenses > /dev/null || true
"$sdk/sdkmanager" --install emulator platform-tools "$IMAGE" > /dev/null
echo no | "$sdk/avdmanager" create avd -n owl3d -k "$IMAGE" -d pixel_6 --force > /dev/null

fail() {
  echo "::error::$1"
  tail -n 30 "$out/emulator.log"
  diagnose || true
  exit 1
}
# Where the app stands: its threads, with their stacks (this image has root).
diagnose() {
  local pid
  [ -n "${pkg:-}" ] || return 0
  pid=$(timeout 20 adb shell pidof "$pkg" | tr -d '\r')
  [ -n "$pid" ] || { echo "$pkg isn't running"; return 0; }
  timeout 20 adb root > /dev/null
  timeout 60 adb wait-for-device
  timeout 60 adb shell "cd /proc/$pid/task && for t in *; do
    echo \"\$t \$(cat \$t/comm) | \$(sed 's/.*) //' \$t/stat | cut -d' ' -f1,12,13) | \$(cat \$t/wchan)\"; done" \
    > "$out/threads.txt"
  timeout 120 adb shell debuggerd -b "$pid" > "$out/stacks.txt" 2>&1
  timeout 60 adb shell debuggerd -j "$pid" > "$out/stacks-java.txt" 2>&1
  echo "the app's threads (state, user and system time, where it waits):"
  cat "$out/threads.txt"
}

"$ANDROID_HOME/emulator/emulator" -avd owl3d -memory 6144 -no-window \
  -gpu lavapipe -feature GuestAngle -noaudio -no-boot-anim -no-snapshot \
  -camera-back none > "$out/emulator.log" 2>&1 &
emulator=$!
trap 'kill "$emulator" 2> /dev/null || true' EXIT
timeout 300 adb wait-for-device || fail 'no device in 5 min'
for _ in $(seq 1 120); do
  [ "$(adb shell getprop sys.boot_completed | tr -d '\r')" = 1 ] && break
  kill -0 "$emulator" 2> /dev/null || fail 'the emulator ended'
  sleep 5
done
# Android's first minutes are its busiest: until its load settles, or 3 min.
for _ in $(seq 1 36); do
  [ "$(adb shell cat /proc/loadavg | cut -d. -f1)" -lt 4 ] && break
  sleep 5
done

tools=("$ANDROID_HOME"/build-tools/*/)
pkg=$("${tools[-1]}aapt2" dump packagename "$apk")
adb install -r "$apk"
# Its own tip over a full screen would cover the app.
adb shell settings put secure immersive_mode_confirmations confirmed
adb logcat -c
adb logcat -v time > "$out/logcat.txt" 2>&1 &
adb shell am start -n "$pkg/org.qtproject.qt.android.bindings.QtActivity" \
  ${QT_LOG:+--es extraenvvars_QT_LOGGING_RULES "'$QT_LOG'"}

shot() { adb exec-out screencap -p > "$out/$1.png"; }
# Where the button of that name is, by Android's own tree of the screen.
place_of() {
  adb shell uiautomator dump /sdcard/tree.xml > /dev/null 2>&1 || return 1
  adb exec-out cat /sdcard/tree.xml > "$out/tree.xml"
  python3 - "$out/tree.xml" "$1" << 'PY'
import re, sys, xml.etree.ElementTree as tree
for node in tree.parse(sys.argv[1]).iter('node'):
    if sys.argv[2] in (node.get('content-desc'), node.get('text')):
        left, top, right, bottom = map(int, re.findall(r'\d+', node.get('bounds')))
        print((left + right) // 2, (top + bottom) // 2)
        sys.exit()
sys.exit(1)
PY
}
# tap <name>...: the first of these that is on the screen.
tap() {
  local at name
  for _ in $(seq 1 10); do
    for name in "$@"; do
      if at=$(place_of "$name"); then
        # shellcheck disable=SC2086  # Two numbers.
        adb shell input tap $at
        echo "tapped $name at $at"
        return
      fi
    done
    sleep 2
  done
  shot missing
  fail "nothing named $* on the screen"
}

sleep 25 # The place and the stone are read off the disk, by translated code.
shot 1-open
read -r width height < <(adb shell wm size | sed -n 's/.*: \([0-9]*\)x\([0-9]*\).*/\1 \2/p' | tail -n 1)
adb shell input swipe $((width * 3 / 10)) $((height / 2)) $((width * 7 / 10)) $((height / 2 + 80)) 250
sleep 1
shot 2-turned
tap Day Night
sleep 15
shot 3-other-place
tap Stone
sleep 3
shot 4-stone
tap Settings
sleep 2
shot 5-settings
tap GRAPHICS Graphics
sleep 2
shot 6-graphics
adb shell input keyevent KEYCODE_BACK
sleep 2
shot 7-back
adb shell dumpsys gfxinfo "$pkg" > "$out/gfxinfo.txt" || true
sleep 1

adb shell pidof "$pkg" > /dev/null || fail 'the app ended'
if grep -E 'cube: not drawn|FATAL EXCEPTION|Fatal signal' "$out/logcat.txt" | grep -v googlequicksearch; then
  fail 'see the lines above'
fi
# The middle of the screen is the cube's, and never close to one flat color.
for step in 1-open 3-other-place 4-stone; do
  colors=$(convert "$out/$step.png" -gravity center -crop '50%x40%+0+0' +repage -format %k info:)
  echo "$step: $colors colors in the middle"
  [ "$colors" -gt 2000 ] || fail "$step is nearly one color: the cube was not drawn"
done
