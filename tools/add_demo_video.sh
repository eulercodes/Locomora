#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
# Adds a screen recording of the application to the repository and the README.
#
#   tools/add_demo_video.sh /path/to/recording.mp4 [max-gif-seconds]
#
# - copies the video to docs/media/locomora-demo.<ext>
# - if ffmpeg is installed, also makes docs/images/locomora-demo.gif (the first N seconds,
#   default 12, 800 px wide), because GitHub shows GIFs inline in a README but not videos that
#   live in the repository
# - replaces the screenshot (or placeholder) in the README's "Desktop application" section with
#   the GIF linked to the full video (or, without ffmpeg, with a link to the video)
# Run it again with another file to replace the demo.
set -euo pipefail
cd "$(dirname "$0")/.."

src="${1:-}"
if [ -z "$src" ]; then
  read -r -p "Path to the video file: " src
fi
# allow a quoted path, a path with ~, or a drag-and-dropped path with escaped spaces
src="${src%\"}"; src="${src#\"}"; src="${src%\'}"; src="${src#\'}"
src="${src/#\~/$HOME}"
src="${src//\\ / }"
[ -f "$src" ] || { echo "not a file: $src" >&2; exit 1; }

secs="${2:-12}"
ext="${src##*.}"
ext="$(printf '%s' "$ext" | tr '[:upper:]' '[:lower:]')"
case "$ext" in
  mp4|webm|mov|m4v) ;;
  *) echo "unsupported video type .$ext (use mp4, webm, mov or m4v)" >&2; exit 1 ;;
esac

mkdir -p docs/media docs/images
rm -f docs/media/locomora-demo.*
cp "$src" "docs/media/locomora-demo.$ext"
video="docs/media/locomora-demo.$ext"

size_mb=$(( ($(wc -c < "$video") + 1048575) / 1048576 ))
echo "Copied video ($size_mb MB) to $video"
if [ "$size_mb" -gt 50 ]; then
  echo "WARNING: GitHub rejects files over 100 MB and warns above 50 MB; consider shortening it." >&2
fi

gif=""
if command -v ffmpeg >/dev/null 2>&1; then
  gif="docs/images/locomora-demo.gif"
  ffmpeg -y -loglevel error -t "$secs" -i "$video" \
    -vf "fps=12,scale=800:-1:flags=lanczos,split[a][b];[a]palettegen=max_colors=128[p];[b][p]paletteuse=dither=bayer:bayer_scale=4" \
    "$gif"
  echo "Made $gif ($(( ($(wc -c < "$gif") + 1048575) / 1048576 )) MB, first $secs s)"
else
  echo "ffmpeg not found: the README will link to the video instead of showing it inline." >&2
  echo "Install ffmpeg and run this script again for an inline GIF." >&2
fi

DEMO_VIDEO="$video" DEMO_GIF="$gif" python3 - <<'PY'
import os, re

video, gif = os.environ["DEMO_VIDEO"], os.environ["DEMO_GIF"]
alt = "Locomora desktop application replaying a simulated walk"
if gif:
    block = f"[![{alt}]({gif})]({video})\n\n*Click the animation for the full video.*"
else:
    block = f"[Watch the demo video]({video})"
block = f"<!-- DEMO -->\n{block}\n<!-- /DEMO -->"

s = open("README.md").read()
demo = re.compile(r"<!-- DEMO -->.*?<!-- /DEMO -->", re.S)
placeholder = "<!-- SCREENSHOT: run tools/update_screenshot.sh after CI is green; it adds the image here. -->"
shot = re.compile(r"!\[Locomora desktop application[^\]]*\]\(docs/images/locomora-app\.png\)")
if demo.search(s):
    s = demo.sub(lambda m: block, s)
elif placeholder in s:
    s = s.replace(placeholder, block)
elif shot.search(s):
    s = shot.sub(lambda m: block, s)
else:
    marker = "## Desktop application"
    if marker not in s:
        raise SystemExit("README has no 'Desktop application' section")
    head, tail = s.split(marker, 1)
    first, _, rest = tail.partition("\n\n")
    first2, _, rest2 = rest.partition("\n\n")
    s = head + marker + first + "\n\n" + first2 + "\n\n" + block + "\n\n" + rest2
open("README.md", "w").write(s)
print("README updated")
PY
echo
echo "Next: git add docs/media docs/images README.md && git commit -m 'Add demo video to README' && git push origin main"
