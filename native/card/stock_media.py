"""Prepare the verified GFX100RF 1.14 stock files used by the SD build."""

import hashlib
import shutil
import subprocess
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
CARD = ROOT / "sd" / "stock-114"
FILES = {
    "marble_init.bin": (
        174592,
        "e4b72e52841bfdd4015ba8206ca015a104afa7f432d72550663d617e2e173b98",
    ),
    "ffboot.bin": (
        115953664,
        "0ec03ea6bf30573388323ae4ea767d2fd87f58168283f9185c440bfd126daf72",
    ),
}


def check(directory):
    for name, (size, expected) in FILES.items():
        path = directory / name
        if path.is_symlink() or not path.is_file() or path.stat().st_size != size:
            raise ValueError(f"Missing or unexpected 1.14 startup file: {path}")
        with path.open("rb") as stream:
            if hashlib.file_digest(stream, "sha256").hexdigest() != expected:
                raise ValueError(f"Unexpected 1.14 startup content: {path}")
    if {p.name for p in directory.iterdir()} != set(FILES):
        raise ValueError(f"Unexpected stock SD root in {directory}")


def prepare(tool, dat):
    if CARD.exists():
        check(CARD)
        return CARD
    CARD.parent.mkdir(exist_ok=True)
    # The upstream tool also emits an updater. Stage only the two startup files.
    with tempfile.TemporaryDirectory(prefix=".card-", dir=CARD.parent) as work:
        built = Path(work) / "build"
        subprocess.run(
            [tool, "sd-boot-v1-startup", "gfx100rf-114", dat, built],
            check=True,
            stdout=subprocess.PIPE,
        )
        staged = Path(work) / "card"
        staged.mkdir()
        for name in FILES:
            shutil.copyfile(built / name, staged / name)
        check(staged)
        try:
            staged.rename(CARD)
        except OSError:
            if not CARD.exists():
                raise
    check(CARD)
    return CARD
