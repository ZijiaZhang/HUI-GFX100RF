#!/usr/bin/env bash
# Build only the SD packaging tool. No XP5 simulator or simulator patches required.
set -euo pipefail
work=${GFX_BUILD:-"$HOME/hui-gfx100rf-b2"}
revision=cfface2d47b948cad05e9f64db0ab5b200c8167a
mkdir -p "$work"
cd "$work"
export PATH="${CARGO_HOME:-$HOME/.cargo}/bin:$PATH"
export RUSTUP_TOOLCHAIN=nightly-2026-10-10
cargo --version
if [[ ! -e fujimod ]]; then
    git init -q fujimod
    git -C fujimod remote add origin https://github.com/Junsudo/fujimod.git
    git -C fujimod fetch --no-tags --depth=1 origin "$revision"
    git -C fujimod switch --detach FETCH_HEAD
fi
cd fujimod
[[ $(git rev-parse HEAD) == "$revision" ]] || { echo "Unexpected revision in $PWD" >&2; exit 1; }
[[ -z $(git status --porcelain) ]] || { echo "Local changes in $PWD. Use a clean checkout." >&2; exit 1; }
export CARGO_TARGET_DIR="$PWD/target"
cargo build --locked --release -p fujimod-recovery --bin fujimod-sd-card
