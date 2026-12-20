"""Test an extracted beta ZIP using a local DAT. Run in WSL, never on a card."""

import argparse
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path
from zipfile import ZipFile

from make_card import ASSETS, FACTORY, check_assets, digest, verify


def test_package(archive, dat):
    if digest(dat) != FACTORY:
        raise ValueError("Test requires the original GFX100RF 1.14 update.")
    with tempfile.TemporaryDirectory(prefix="HUI release ") as tmp:
        with ZipFile(archive) as z:
            if len(set(z.namelist())) != len(z.namelist()):
                raise ValueError("Duplicate archive names")
            for name in z.namelist():
                path = Path(name)
                if path.parts[0] != archive.stem or ".." in path.parts:
                    raise ValueError(name)
                rel = path.relative_to(archive.stem)
                if rel.parts[0] == "assets" and str(rel) in {
                    "assets/" + f for f in ASSETS
                }:
                    continue
                if rel.parts[0] not in {"native", "release", "notices"} and str(
                    rel
                ) not in {
                    "MakeCard.cmd",
                    "PrepareTool.cmd",
                    "LICENSE",
                    "README.md",
                    "NOTICE.md",
                    "requirements.txt",
                    "Usage.md",
                }:
                    raise ValueError(name)
                if path.suffix.lower() in {
                    ".dat",
                    ".bin",
                    ".wasm",
                    ".ttf",
                    ".exe",
                    ".img",
                }:
                    raise ValueError(name)
                z.read(name).decode("utf-8")
            z.extractall(tmp)
        root = Path(tmp) / archive.stem
        profile = check_assets(root / "assets")

        def run(expected, success=False):
            result = subprocess.run(
                [sys.executable, "-B", "release/make_card.py"],
                cwd=root,
                check=False,
                stdout=subprocess.PIPE,
                stderr=subprocess.STDOUT,
                text=True,
            )
            if (result.returncode == 0) != success or expected not in result.stdout:
                raise RuntimeError(result.stdout)
            print("OK", expected)

        file = root / "GXUP0008.DAT"
        run("Place GXUP0008.DAT")
        file.write_bytes(b"wrong version")
        run("Expected the original")
        shutil.copyfile(dat, file)
        asset = root / "assets/screen.img"
        data = asset.read_bytes()
        asset.write_bytes(data[:-1])
        run("Package file changed")
        asset.write_bytes(data)
        target = root / "SD"
        target.mkdir()
        other = target / "unrelated.txt"
        other.write_bytes(b"preserve")
        run("SD contains unexpected files")
        if other.read_bytes() != b"preserve":
            raise RuntimeError("Output folder was modified")
        target.rename(root / "protected")
        run("Verified both files", success=True)
        verify(target, profile)
        run("Existing SD files match", success=True)
        (target / "ffboot.bin").write_bytes(b"wrong")
        run("Verification failed for ffboot.bin")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("archive", type=Path)
    parser.add_argument("dat", type=Path)
    args = parser.parse_args()
    test_package(args.archive, args.dat)
