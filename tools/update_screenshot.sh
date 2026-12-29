#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
# Downloads the screenshot that CI rendered from the real application and puts it in the README.
# Needs the GitHub CLI (gh), logged in. Usage: tools/update_screenshot.sh [run-id]
set -euo pipefail
cd "$(dirname "$0")/.."
run="${1:-$(gh run list --workflow ci.yml --branch main --status success --limit 1 --json databaseId -q '.[0].databaseId')}"
[ -n "$run" ] || { echo "no successful CI run found" >&2; exit 1; }
tmp="$(mktemp -d)"
gh run download "$run" -n locomora-app-screenshot -D "$tmp"
mkdir -p docs/images
cp "$tmp/locomora-app.png" docs/images/locomora-app.png
python3 - <<'PY'
p = "README.md"
s = open(p).read()
marker = "<!-- SCREENSHOT: run tools/update_screenshot.sh after CI is green; it adds the image here. -->"
img = "![Locomora desktop application replaying a simulated walk](docs/images/locomora-app.png)"
if marker in s:
    s = s.replace(marker, img)
elif img not in s:
    raise SystemExit("README has neither the marker nor the image line")
open(p, "w").write(s)
PY
echo "Added docs/images/locomora-app.png. Review it, then commit."
