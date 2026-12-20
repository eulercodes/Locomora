#!/usr/bin/env bash
# SPDX-License-Identifier: Apache-2.0
# Rebuilds the logo variants and renders banner and social preview.
# Requires Python with Pillow and numpy, and rsvg-convert (librsvg).
set -euo pipefail
cd "$(dirname "$0")/.."
python3 src/make_logo.py
python3 src/generate.py
rsvg-convert -w 2560 banner.svg           -o banner.png
rsvg-convert -w 1280 social-preview.svg   -o social-preview.png
echo "done"
