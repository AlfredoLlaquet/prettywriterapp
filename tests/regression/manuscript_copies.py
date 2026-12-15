"""Use File → Export for every manuscript, then give both readers the same copies."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import tempfile
import unicodedata

from formats import FORMATS

ORIGINALS = Path(__file__).resolve().with_name("manuscripts")
SUFFIXES = ("docx", "odt", "pdf", "html", "md", "txt", "fixed")


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def verify_originals(folder=ORIGINALS):
    entries = (ORIGINALS / "SHA256SUMS").read_text(encoding="utf-8").splitlines()
    expected = {name: checksum for checksum, name in (entry.split("  ", 1) for entry in entries)}
    files = sorted(folder.glob("*/*"))
    assert len(entries) == len(files) == len(expected) == 30
    assert {path.relative_to(folder).as_posix(): digest(path) for path in files} == expected
    assert sum(path.stat().st_size for path in files) == 282056
    sources = sorted(folder.glob("*/*.pretty.txt"))
    assert len(sources) == 10 and len({source.parent for source in sources}) == 10
    for source in sources:
        assert source.name == source.parent.name + ".pretty.txt"
        assert len(list(source.parent.glob("*.png"))) == 2
    assert sum(len(reference(source)) for source in sources) == 58415
    return sources


def normalize(text):
    """Compare letters, numbers and punctuation in order. Check spacing and style separately."""
    return re.sub(r"[\s\u2500-\u257f◖◃◂▹▸]", "", unicodedata.normalize("NFC", text))


def reference(source):
    # All links and pictures in these ten examples occupy one line each.
    # Readers check the actual addresses and picture contents independently.
    text = source.read_text(encoding="utf-8")
    text, images = re.subn(r"(?m)^● [^\n]+ ○$", "", text)
    text, links = re.subn(r"(?m)^◖(.+)◗ \([^)]+\)$", r"\1", text)
    assert (images, links) == (2, 2), source
    return normalize(text)


def export(binary, root):
    verify_originals()
    manuscripts = root / "manuscripts"
    shutil.copytree(ORIGINALS, manuscripts)
    copies = root / "copies"
    copies.mkdir()
    records = []
    with tempfile.TemporaryDirectory() as scratch:
        env = dict(os.environ, XDG_CONFIG_HOME=scratch, XDG_DATA_HOME=scratch)
        observed = Path(scratch) / "observed.txt"
        for source in verify_originals(manuscripts):
            name = source.parent.name
            for fmt, width in [(kind, None) for kind in SUFFIXES] + [
                    ("fixed", columns) for columns in (24, 42, 110)]:
                folder = copies if width is None else root / "columns" / str(width)
                folder.mkdir(parents=True, exist_ok=True)
                path = folder / (name + (".fixed.txt" if fmt == "fixed" else "." + fmt))
                args = [binary, "export-columns" if width else "export", source,
                        FORMATS[fmt], path, observed]
                if width:
                    args.append(str(width))
                subprocess.run(args, check=True, timeout=40, env=env, cwd=scratch)
                assert observed.read_bytes() == source.read_bytes(), path
                observed.unlink()
                records.append(dict(source=source.relative_to(root).as_posix(),
                                    source_sha256=digest(source), characters=len(reference(source)),
                                    copy=path.relative_to(root).as_posix(), sha256=digest(path),
                                    columns=width or (80 if fmt == "fixed" else None)))
            print(f"{name} passed all seven export commands and three additional column widths.", flush=True)
    assert len(list(copies.iterdir())) == 70 and len(records) == 100
    verify_originals(manuscripts)
    revision = subprocess.check_output(["git", "rev-parse", "HEAD"], cwd=ORIGINALS, text=True).strip()
    (root / "exports.json").write_text(json.dumps(dict(revision=revision, driver_sha256=digest(binary),
                                                       exports=records), indent=2) + "\n", encoding="utf-8")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("binary", type=Path)
    parser.add_argument("results", type=Path, help="New folder for copies, working manuscripts and the export record")
    args = parser.parse_args()
    args.results.mkdir(parents=True, exist_ok=True)
    try:
        export(args.binary.resolve(), args.results.resolve())
    finally:
        verify_originals()
