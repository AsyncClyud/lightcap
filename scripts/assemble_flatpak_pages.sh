#!/usr/bin/env bash
# Modified by vii from komaruworld/mocktail. See README "About this fork".
# Copyright 2026 Mocktail Project Authors
# SPDX-License-Identifier: Apache-2.0

set -Eeuo pipefail
umask 022

readonly REPOSITORY="${1:?Flatpak repository path is required}"
readonly BUNDLE="${2:?Flatpak bundle path is required}"
readonly PUBLIC_KEY="${3:?GPG public key path is required}"
readonly OUTPUT="${4:?Pages output path is required}"
readonly BASE_URL="https://asyncclyud.github.io/lightcap"
readonly APP_ID="io.github.asyncclyud.lightcap"
readonly SCRIPT_DIR="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)"
readonly PROJECT_DIR="$(dirname -- "${SCRIPT_DIR}")"

[[ -d "${REPOSITORY}" && ! -L "${REPOSITORY}" ]] || {
  printf 'Flatpak repository is missing or unsafe: %s\n' "${REPOSITORY}" >&2
  exit 1
}
[[ -f "${BUNDLE}" && ! -L "${BUNDLE}" ]] || {
  printf 'Flatpak bundle is missing or unsafe: %s\n' "${BUNDLE}" >&2
  exit 1
}
[[ -s "${PUBLIC_KEY}" && ! -L "${PUBLIC_KEY}" ]] || {
  printf 'Flatpak public key is missing or unsafe: %s\n' "${PUBLIC_KEY}" >&2
  exit 1
}
[[ ! -e "${OUTPUT}" ]] || {
  printf 'Pages output already exists: %s\n' "${OUTPUT}" >&2
  exit 1
}

mkdir -p -- "${OUTPUT}"
cp -a -- "${REPOSITORY}" "${OUTPUT}/repo"
install -m 0644 -- "${BUNDLE}" "${OUTPUT}/Lightcap-x86_64.flatpak"
install -m 0644 -- "${PUBLIC_KEY}" "${OUTPUT}/lightcap-flatpak.gpg"
install -m 0644 -- \
  "${PROJECT_DIR}/packaging/${APP_ID}.svg" \
  "${OUTPUT}/lightcap.svg"
touch -- "${OUTPUT}/.nojekyll"

readonly GPG_KEY="$(base64 --wrap=0 "${PUBLIC_KEY}")"

cat >"${OUTPUT}/lightcap.flatpakrepo" <<EOF
[Flatpak Repo]
Title=Lightcap
Url=${BASE_URL}/repo/
Homepage=https://github.com/AsyncClyud/lightcap
Comment=Lightcap releases
Description=Signed x86_64 release builds of Lightcap
Icon=${BASE_URL}/lightcap.svg
GPGKey=${GPG_KEY}
EOF

WriteFlatpakRef() {
  cat >"$1" <<EOF
[Flatpak Ref]
Title=$2
Name=${APP_ID}
Branch=$3
Url=${BASE_URL}/repo/
RuntimeRepo=https://dl.flathub.org/repo/flathub.flatpakrepo
Homepage=https://github.com/AsyncClyud/lightcap
Comment=Roblox on Linux, tuned for desktop play
Icon=${BASE_URL}/lightcap.svg
GPGKey=${GPG_KEY}
IsRuntime=false
EOF
}

WriteFlatpakRef "${OUTPUT}/lightcap.flatpakref" "Lightcap" stable
WriteFlatpakRef "${OUTPUT}/lightcap-nightly.flatpakref" "Lightcap Nightly" nightly

cat >"${OUTPUT}/index.html" <<EOF
<!doctype html>
<html lang="en">
<head>
  <meta charset="utf-8">
  <title>Lightcap</title>
</head>
<body>
  <h1>Lightcap</h1>
  <p>Install the Flatpak directly with:</p>
  <pre>flatpak install --user ${BASE_URL}/lightcap.flatpakref</pre>
  <p>Lightcap is also available as an AppImage and from source on
  <a href="https://github.com/AsyncClyud/lightcap">GitHub</a>.</p>
</body>
</html>
EOF

cat >"${OUTPUT}/robots.txt" <<EOF
User-agent: *
Allow: /

Sitemap: ${BASE_URL}/sitemap.xml
EOF

cat >"${OUTPUT}/sitemap.xml" <<EOF
<?xml version="1.0" encoding="UTF-8"?>
<urlset xmlns="http://www.sitemaps.org/schemas/sitemap/0.9">
  <url><loc>${BASE_URL}/</loc></url>
</urlset>
EOF
