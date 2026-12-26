#!/usr/bin/env bash
# SPDX-License-Identifier: BSD-3-Clause
#
# The app in an Android emulator, as a person uses it: opened, turned, taken to
# the other place, made of stone and of brick, the compressor in the cube's
# place, its shadows chosen in the settings, and these closed by Back; then two
# other shapes, of glass and of stone, and two other models.
# Writes a picture of each step and logcat into <out>.
#
#   tools/emulator.sh <apk> <out>      ($IMAGE: the system image; needs KVM)
#
# $QT_LOG: Qt's logging rules for the app ("qt.qpa.*=true"), into logcat. When
# a step fails, threads.txt and stacks.txt say where each thread of it stood.
#
# First it opens the app 4 times, newly installed each time, and changes one of
# the system's overlays meanwhile: what made Android replace the activity and
# left the app blank (AndroidManifest.xml). starts.txt says how long each
# window took; one that never comes leaves the app's threads. $STARTS: only
# this, so many times.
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
# threads <pid>: each one's name, state, user and system time, and where it
# waits in the kernel.
threads() {
  timeout 60 adb shell "cd /proc/$1/task && for t in *; do
    echo \"\$t \$(cat \$t/comm) | \$(sed 's/.*) //' \$t/stat | cut -d' ' -f1,12,13) | \$(cat \$t/wchan)\"; done"
}
# Where the app stands: its threads, with their stacks (this image has root).
diagnose() {
  local pid
  [ -n "${pkg:-}" ] || return 0
  pid=$(timeout 20 adb shell pidof "$pkg" | tr -d '\r')
  [ -n "$pid" ] || { echo "$pkg isn't running"; return 0; }
  timeout 20 adb root > /dev/null
  timeout 60 adb wait-for-device
  threads "$pid" > "$out/threads.txt"
  timeout 120 adb shell debuggerd -b "$pid" > "$out/stacks.txt" 2>&1
  timeout 60 adb shell debuggerd -j "$pid" > "$out/stacks-java.txt" 2>&1
  echo "the app's threads (state, user and system time, where it waits):"
  cat "$out/threads.txt"
}

emulator=
trap 'kill "$emulator" 2> /dev/null || true' EXIT
# On, and past Android's first minutes, its busiest: until its load settles,
# or 3 min. Fails if the emulator ends meanwhile.
boot() {
  local load
  "$ANDROID_HOME/emulator/emulator" -avd owl3d -memory 6144 -no-window \
    -gpu lavapipe -feature GuestAngle -noaudio -no-boot-anim -no-snapshot \
    -camera-back none > "$out/emulator.log" 2>&1 &
  emulator=$!
  timeout 300 adb wait-for-device || return 1
  for _ in $(seq 1 120); do
    kill -0 "$emulator" 2> /dev/null || return 1
    [ "$(adb shell getprop sys.boot_completed 2> /dev/null | tr -d '\r')" = 1 ] && break
    sleep 5
  done
  for _ in $(seq 1 36); do
    kill -0 "$emulator" 2> /dev/null || return 1
    load=$(adb shell cat /proc/loadavg 2> /dev/null | cut -d. -f1)
    [ "${load:-99}" -lt 4 ] && return 0
    sleep 5
  done
  adb get-state > /dev/null
}
# The emulator itself sometimes ends as it boots, before the app is even
# there (run 51739896779): once more, then it is an error.
if ! boot; then
  echo "::warning::the emulator ended while booting: once more"
  tail -n 5 "$out/emulator.log"
  kill "$emulator" 2> /dev/null || true
  wait "$emulator" 2> /dev/null || true
  boot || fail 'the emulator ended twice while booting'
fi

tools=("$ANDROID_HOME"/build-tools/*/)
pkg=$("${tools[-1]}aapt2" dump packagename "$apk")
adb root > /dev/null
adb wait-for-device
# Android starts with the gestures: the first change is to the three buttons.
bars=(gestural threebutton)
for n in $(seq 1 "${STARTS:-4}"); do
  adb uninstall "$pkg" > /dev/null 2>&1 || true
  adb install "$apk" > /dev/null
  adb logcat -c
  # The moment that matters is short, and not the same on each start.
  after=0.$((n % 9 + 1))
  adb shell "am start -n $pkg/org.qtproject.qt.android.bindings.QtActivity; sleep $after;
    cmd overlay enable-exclusive --category com.android.internal.systemui.navbar.${bars[n % 2]}" > /dev/null ||
    echo "::warning::start $n: the overlay didn't change"
  began=$(date +%s%N)
  shown=
  for look in $(seq 1 80); do
    # Each time: Qt starts its process again for an activity it gets later on.
    pid=$(adb shell pidof "$pkg" | tr -d '\r') || true
    # Its window asks for the whole screen as it shows.
    if [ -n "$pid" ] && adb logcat -d --pid "$pid" | grep -q 'Setting requestedVisibleTypes'; then shown=1; break; fi
    case $look in
      6 | 16 | 76)
        threads "$pid" > "$out/start$n-threads$look.txt" || true
        timeout 60 adb shell debuggerd -b "$pid" > "$out/start$n-stacks$look.txt" 2>&1 || true ;;
    esac
    sleep 0.5
  done
  echo "start $n, overlay after $after s: $([ -n "$shown" ] && echo shown || echo 'NO WINDOW') after $((($(date +%s%N) - began) / 1000000)) ms, activity replaced $(adb logcat -d -b system,main | grep -c "finishDrawing of relaunch.*$pkg") times, load $(adb shell cat /proc/loadavg | cut -d' ' -f1)" | tee -a "$out/starts.txt"
  adb logcat -d ${pid:+--pid "$pid"} > "$out/start$n-logcat.txt"
  adb shell am force-stop "$pkg"
done
! grep -q 'NO WINDOW' "$out/starts.txt" || { echo "::error::the app started without a window"; exit 1; }
[ -z "${STARTS:-}" ] || exit 0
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

# look <name> <picture> [<menu>]: that one, out of the menu.
look() {
  tap "${3:-What to look at}"
  sleep 2
  tap "$1"
  sleep 15 # Its textures and its shaders, by translated code.
  shot "$2"
}

sleep 25 # The place and the model are read off the disk, by translated code.
shot 1-open
read -r width height < <(adb shell wm size | sed -n 's/.*: \([0-9]*\)x\([0-9]*\).*/\1 \2/p' | tail -n 1)
adb shell input swipe $((width * 3 / 10)) $((height / 2)) $((width * 7 / 10)) $((height / 2 + 80)) 250
sleep 1
shot 2-turned
tap Day Night
sleep 15
shot 3-other-place
look Stone 4-stone
look 'Old brick' 5-brick
look 'Air compressor' 6-compressor
tap Settings
sleep 2
shot 7-settings
tap GRAPHICS Graphics
sleep 2
shot 8-graphics
# A combo: its list opens, and the compressor is drawn with the choice.
tap 'Shadow resolution'
sleep 3
shot 9-combo
tap 4096
sleep 3
adb shell input keyevent KEYCODE_BACK
sleep 5
shot 10-back
look Glass 11-glass
look Ring 12-glass-ring Shape
look Ball 13-glass-ball Shape
look Stone 14-stone-ball
look Lantern 15-lantern
look Ukulele 16-ukulele
adb shell dumpsys gfxinfo "$pkg" > "$out/gfxinfo.txt" || true
sleep 1

adb shell pidof "$pkg" > /dev/null || fail 'the app ended'
if grep -E 'owl3d: (not drawn|the .* read)|FATAL EXCEPTION|Fatal signal' "$out/logcat.txt" | grep -v googlequicksearch; then
  fail 'see the lines above'
fi
# The middle of the screen is the cube's, and never close to one flat color.
for step in 1-open 3-other-place 4-stone 5-brick 6-compressor 10-back 12-glass-ring 13-glass-ball 14-stone-ball 15-lantern 16-ukulele; do
  colors=$(convert "$out/$step.png" -gravity center -crop '50%x40%+0+0' +repage -format %k info:)
  echo "$step: $colors colors in the middle"
  [ "$colors" -gt 2000 ] || fail "$step is nearly one color: the cube was not drawn"
done
