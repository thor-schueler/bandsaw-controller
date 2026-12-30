#!/usr/bin/env bash
# Compiles the firmware with the same settings as .github/workflows/build.yml. It never uploads anything.
#
#   build_firmware.sh
#
# The tools and the build go to $BANDSAW_BUILD_DIR (default: ~/.cache/bandsaw-build), not into the repository.
# The first run downloads the ESP32 core, which takes about 7 GB of disk space. Needs git, python3, jq and curl on Linux x86-64.
set -euo pipefail

repo=$(git -C "$(dirname "${BASH_SOURCE[0]}")" rev-parse --show-toplevel)
work=${BANDSAW_BUILD_DIR:-$HOME/.cache/bandsaw-build}
sketch=$work/bandsaw-controller            # arduino-cli needs the name of the .ino file, whatever the clone is called
mkdir -p "$work/bin"
work=$(cd "$work" && pwd)

export ARDUINO_DIRECTORIES_DATA=$work/data ARDUINO_DIRECTORIES_USER=$work/user
# arduino-cli does not read HTTPS_PROXY.
if [[ -n ${HTTPS_PROXY:-} ]]; then export ARDUINO_NETWORK_PROXY=$HTTPS_PROXY; fi

cli=$(command -v arduino-cli || true)
if [[ -z $cli ]]; then
  cli=$work/bin/arduino-cli
  [[ -x $cli ]] || curl -fsSL https://downloads.arduino.cc/arduino-cli/arduino-cli_latest_Linux_64bit.tar.gz | tar xz -C "$work/bin" arduino-cli
fi

# The versions come from the repository, so that they cannot drift apart.
workflow=$repo/.github/workflows/build.yml
core=$(sed -nE 's/^ *ESP32_CORE_VERSION: *([^ ]+).*/\1/p' "$workflow")
index=$(sed -nE 's/^ *ESP32_INDEX_URL: *([^ ]+).*/\1/p' "$workflow")
size=$(sed -nE 's/^ *APP_PARTITION_SIZE: *([^ ]+).*/\1/p' "$workflow")
mapfile -t libraries < <(sed -nE 's/^ *- "(.+) \(([^)]+)\)".*$/\1@\2/p' "$repo/sketch.yaml")

if ! "$cli" core list 2>/dev/null | grep -qE "^esp32:esp32 +${core//./\\.} "; then
  "$cli" core update-index --additional-urls "$index"
  "$cli" core install "esp32:esp32@$core" --additional-urls "$index"
fi
stamp=$work/libraries.txt
if [[ ! -f $stamp || $(<"$stamp") != "${libraries[*]}" ]]; then
  "$cli" lib update-index
  "$cli" lib install "${libraries[@]}"
  echo "${libraries[*]}" > "$stamp"
fi

(cd "$repo" && python3 build_number.py)

rm -rf "$sketch"
mkdir -p "$sketch"
cp "$repo"/{bandsaw-controller.ino,partitions.csv} "$repo"/*.cpp "$repo"/*.h "$sketch/"
cp -r "$repo/src" "$sketch/src"

config=$repo/.vscode/arduino.json
fqbn=$(jq -r '"\(.board):\(.configuration)"' "$config")
mapfile -t properties < <(jq -r '.buildPreferences[] | select(.[0] != "upload.maximum_size") | "--build-property=\(.[0])=\(.[1])"' "$config")
"$cli" compile --fqbn "$fqbn" "${properties[@]}" --build-property "upload.maximum_size=$size" \
  --build-path "$work/build" "$sketch"
