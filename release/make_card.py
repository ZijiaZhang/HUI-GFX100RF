"""Generate the verified Live SD pair from a locally supplied factory update."""

import hashlib
import json
import os
import platform
import shutil
import subprocess
import sys
from pathlib import Path
from tempfile import TemporaryDirectory

ROOT = Path(__file__).resolve().parents[1]
FACTORY = "414a5ddec3c858c24e0193f0a1c0e7720b95dc6f7d47422b60030c06a165db84"
FILES = ("marble_init.bin", "ffboot.bin")
ASSETS = ("screen.img", "catalog.img", "display.json", "profile.json")


def digest(path):
    with path.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


def verify(directory, profile):
    if directory.is_symlink() or not directory.is_dir():
        raise ValueError("Expected a regular SD folder.")
    if {p.name for p in directory.iterdir()} != set(FILES):
        raise ValueError("SD contains unexpected files. Use a fresh extraction.")
    for name in FILES:
        path = directory / name
        if path.is_symlink() or not path.is_file() or digest(path) != profile[name]:
            raise ValueError(f"Verification failed for {name}. Use a fresh extraction.")


def check_assets(assets):
    hashes = json.loads((ROOT / "release/assets.json").read_bytes())
    if not isinstance(hashes, dict) or set(hashes) != set(ASSETS):
        raise ValueError("Incomplete release manifest.")
    for name in ASSETS:
        path = assets / name
        if path.is_symlink() or not path.is_file() or digest(path) != hashes[name]:
            raise ValueError(f"Package file changed: {name}. Extract the ZIP again.")
    profile = json.loads((assets / "profile.json").read_bytes())
    if set(profile) != set(FILES) or profile != json.loads(
        (ROOT / "native/card/live/profile.json").read_bytes()
    ):
        raise ValueError("Invalid release profile.")
    return profile


def prepare():
    if sys.platform != "linux" or platform.machine() != "x86_64":
        raise ValueError("Run MakeCard.cmd on Windows with WSL Ubuntu-24.04 x64.")
    dat = ROOT / "GXUP0008.DAT"
    if not dat.is_file():
        raise ValueError("Place GXUP0008.DAT beside MakeCard.cmd and try again.")
    if dat.stat().st_size != 106613548 or digest(dat) != FACTORY:
        raise ValueError("Expected the original GFX100RF 1.14 GXUP0008.DAT.")
    assets = ROOT / "assets"
    profile = check_assets(assets)
    target = ROOT / "SD"
    if target.exists() or target.is_symlink():
        verify(target, profile)
        print("Existing SD files match this release. No changes made.")
        return
    build = Path(os.environ.get("GFX_BUILD", Path.home() / "hui-gfx100rf-b2"))
    tool = build.resolve() / "fujimod/target/release/fujimod-sd-card"
    if not tool.is_file() or not os.access(tool, os.X_OK):
        raise ValueError("Run PrepareTool.cmd before generating the SD files.")
    print("GFX100RF 1.14 verified. Preparing local SD files...", flush=True)
    with TemporaryDirectory(prefix="gfx100rf-") as temp:
        work = Path(temp)
        output = work / "output"
        subprocess.run(
            [
                tool,
                "sd-boot-v1-startup",
                "gfx100rf-114",
                dat,
                output,
                "--ram-overlay",
                assets / "display.json",
            ],
            cwd=work,
            stdout=subprocess.DEVNULL,
            check=True,
        )
        with TemporaryDirectory(dir=ROOT, prefix=".live-") as staged:
            pair = Path(staged) / "SD"
            pair.mkdir()
            for name in FILES:
                shutil.copyfile(output / name, pair / name)
            verify(pair, profile)
            pair.rename(target)
    verify(target, profile)
    print("Verified both files in the local SD folder. No card was written.")


if __name__ == "__main__":
    try:
        prepare()
    except (OSError, ValueError, subprocess.CalledProcessError) as exc:
        sys.exit(f"Error: {exc}")
