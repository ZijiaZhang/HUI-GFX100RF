"""Create the local generator ZIP using only reviewed exports and committed source."""

import argparse
import io
import subprocess
from pathlib import Path
from zipfile import ZIP_DEFLATED, ZipFile, ZipInfo

from make_card import ASSETS, ROOT, check_assets, digest


def git(*args):
    return subprocess.check_output(["git", *args], cwd=ROOT)


def source():
    if git("status", "--porcelain", "--untracked-files=no"):
        raise ValueError("Commit the reviewed changes before packaging.")
    # Export specific text sources from Git. Never walk the user's working tree.
    paths = [
        "native",
        "release",
        "README.md",
        "NOTICE.md",
        "LICENSE",
        "requirements.txt",
        "notices/NotoSansSC-OFL.txt",
        "Usage.md",
    ]
    snapshot = git("archive", "--format=zip", "HEAD", "--", *paths)
    with ZipFile(io.BytesIO(snapshot)) as archive:
        data = {}
        for name in archive.namelist():
            if name.endswith("/"):
                continue
            if name not in paths and Path(name).suffix not in {
                ".S",
                ".c",
                ".h",
                ".ld",
                ".py",
                ".sh",
                ".csv",
                ".cmd",
                ".json",
                ".md",
            }:
                raise ValueError(f"Unexpected source file: {name}")
            content = archive.read(name)
            content.decode("utf-8")
            if b"\0" in content:
                raise ValueError(f"Expected text source: {name}")
            if name in {"release/MakeCard.cmd", "release/PrepareTool.cmd"}:
                name = Path(name).name
                content = content.replace(b"\r\n", b"\n").replace(b"\n", b"\r\n")
            data[name] = content
        return data


def package(assets, output):
    check_assets(assets)
    payload = source()
    payload.update({"assets/" + name: (assets / name).read_bytes() for name in ASSETS})
    with ZipFile(output, "x") as archive:
        for name, data in sorted(payload.items()):
            entry = ZipInfo(f"{output.stem}/{name}")
            entry.create_system = 3
            entry.external_attr = 0o100644 << 16
            archive.writestr(entry, data, compress_type=ZIP_DEFLATED, compresslevel=9)
    print(f"{digest(output)}  {output.name}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("assets", type=Path, help="Directory created by --export-live")
    parser.add_argument("output", type=Path, help="New .zip path")
    args = parser.parse_args()
    package(args.assets, args.output)
