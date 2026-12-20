#!/usr/bin/env bash
# Run the checks that use no camera or firmware files.
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p .work/checks
out=.work/checks
ccflags=(-std=c11 -O2 -Wall -Wextra -Werror -Inative/.build -Inative)
python3 -B -c 'from pathlib import Path; from native.card.build import write_dial_header; write_dial_header(Path("native/.build"))'
for unit in about body_options layout frame canvas; do
    cc "${ccflags[@]}" "native/card/live/test_$unit.c" -o "$out/$unit"
    "$out/$unit"
done
cc "${ccflags[@]}" -DGFX_CAMERA_OSD native/card/live/test_canvas.c -o "$out/body-colour"
"$out/body-colour"
cc "${ccflags[@]}" native/card/test_controls.c -o "$out/controls"
"$out/controls"
cc "${ccflags[@]}" native/card/test_pages.c native/card/dashboard.c -o "$out/pages"
"$out/pages"
