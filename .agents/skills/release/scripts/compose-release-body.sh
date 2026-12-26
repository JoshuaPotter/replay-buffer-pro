#!/usr/bin/env bash
# Prints the full GitHub release body for a tagged version: the hand-written
# notes, then the fixed Installation and Requirements sections, then the
# checksums block CI wrote into the draft release.
#
# Usage: compose-release-body.sh VERSION NOTES_FILE
set -euo pipefail

version="$1"
notes="$2"

# Requirements come from the tagged commit, not from whatever is checked out.
obs="$(git show "${version}:buildspec.json" | jq -r '.dependencies["obs-studio"].version')"
macos="$(git show "${version}:CMakePresets.json" \
  | jq -r '.configurePresets[] | select(.name == "macos") | .cacheVariables.CMAKE_OSX_DEPLOYMENT_TARGET')"
checksums="$(gh release view "$version" --json body --jq .body | tr -d '\r' | sed -n '/^### Checksums/,$p')"

if [[ -z "$checksums" ]]; then
  echo "error: the ${version} release has no checksums block yet; wait for the tag build" >&2
  exit 1
fi

tr -d '\r' < "$notes"
echo
sed -e "s/@VERSION@/${version}/g" -e "s/@OBS@/${obs}/g" -e "s/@MACOS@/${macos}/g" <<'EOF'
## Installation

**Windows**
1. Download `replay-buffer-pro-@VERSION@-windows-x64-setup.exe`.
2. Close OBS and run it. If Windows shows "Windows protected your PC", click **More info**, then **Run anyway**.

To install by hand, or into portable OBS, use `replay-buffer-pro-@VERSION@-windows-x64.zip`: extract it and copy the `replay-buffer-pro` folder into `%ALLUSERSPROFILE%\obs-studio\plugins\`, or into `data\plugins\` inside a portable OBS folder, overwriting the existing install.

**macOS**
1. Download `replay-buffer-pro-@VERSION@-macos-universal.pkg`.
2. Close OBS and run the installer. The plugin installs to `~/Library/Application Support/obs-studio/plugins/`.

**Ubuntu 24.04**
1. Download `replay-buffer-pro-@VERSION@-x86_64-ubuntu24.04-linux-gnu.deb`.
2. Close OBS and run `sudo apt install ./replay-buffer-pro-@VERSION@-x86_64-ubuntu24.04-linux-gnu.deb`. It needs OBS Studio from `ppa:obsproject/obs-studio`; for the Flatpak version of OBS, use the `.flatpak` below.

**Ubuntu 26.04**
1. Download `replay-buffer-pro-@VERSION@-x86_64-ubuntu26.04-linux-gnu.deb`.
2. Close OBS and run `sudo apt install ./replay-buffer-pro-@VERSION@-x86_64-ubuntu26.04-linux-gnu.deb`. It needs OBS Studio from `ppa:obsproject/obs-studio`; for the Flatpak version of OBS, use the `.flatpak` below.

**Linux (Flatpak OBS from Flathub)**
1. Download `replay-buffer-pro-@VERSION@-x86_64.flatpak`.
2. Close OBS and run `flatpak install --user ./replay-buffer-pro-@VERSION@-x86_64.flatpak`.

## Requirements

- OBS Studio @OBS@+ (Ubuntu 24.04: OBS 32.2+ from its PPA)
- Windows 10/11 (64-bit), macOS @MACOS@+, Ubuntu 24.04 or 26.04 (x86_64), or Flatpak OBS on any x86_64 Linux

---

EOF
printf '%s\n' "$checksums"
