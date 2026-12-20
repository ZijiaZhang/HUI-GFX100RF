#!/usr/bin/env bash
# Run after a successful Live build so its headers match the reviewed assets.
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p .work/checks
cc -std=c11 -O2 -Wall -Wextra -Werror -DGFX_LIVE_PREVIEW -DLIVE_TEST \
    -Inative/.build/live -Inative/.build -Inative \
    native/card/live/test_live.c native/card/dashboard.c -o .work/checks/live
.work/checks/live
