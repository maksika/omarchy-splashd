#!/bin/bash
set -euo pipefail
cd -- "$(dirname -- "$0")"
out=${1:-preview-out}
mkdir -p "$out"
make preview
python3 - "${2:-../omarchy/themes/hackerman/colors.toml}" >"$out/colors" <<'PY'
import sys, tomllib
with open(sys.argv[1], "rb") as file:
    palette = tomllib.load(file)
for key in ["background", "foreground", "accent", "error"]:
    value = palette.get("splash_" + key, palette.get("red" if key == "error" else key))
    print(f"{key}={value}")
PY
./preview "$out" "$out/colors" >"$out/score"
python3 square.py "$out"
if command -v ffmpeg >/dev/null; then
  ffmpeg -nostdin -loglevel error -y -framerate 40 -i "$out/%03d.png" -i "$out/sequence.wav" \
    -c:v libx264 -threads 4 -crf 14 -pix_fmt yuv420p -c:a aac -movflags +faststart "$out/${PREVIEW_THEME:-mother}.mp4"
fi
