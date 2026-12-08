#!/usr/bin/env bash
# Starts the Android emulator with the QME-200 passed through over USB, so the native app can talk to a real pedal.
# Plug the pedal into this PC (not the phone) and run this from the repository root.
set -euo pipefail

VID="${QME_VID:-84ef}"
PID="${QME_PID:-0282}"
SDK="${ANDROID_SDK_ROOT:-$HOME/.local/toolchains/android-sdk}"
EMU="$SDK/emulator/emulator"
AVD="${AVD_NAME:-waveod}"

dev=""
for f in /sys/bus/usb/devices/*/idVendor; do
  [ -r "$f" ] || continue
  if [ "$(cat "$f")" = "$VID" ] && [ "$(cat "${f%/idVendor}/idProduct")" = "$PID" ]; then
    dev="$(dirname "$f")"
    break
  fi
done
if [ -z "$dev" ]; then
  echo "QME-200 ($VID:$PID) is not on this PC's USB. Plug the pedal into the PC and run again." >&2
  lsusb | sed 's/^/  /' >&2
  exit 1
fi
name="$(basename "$dev")"                 # e.g. 1-3 or 1-3.4
bus="${name%%-*}"
port="${name#*-}"
echo "QME-200 at $name (hostbus=$bus hostport=$port)" >&2

exec "$EMU" -avd "$AVD" -no-window -no-audio -no-boot-anim -gpu off -no-snapshot \
  -usb-passthrough "vendorid=0x$VID,productid=0x$PID,hostbus=$bus,hostport=$port"
