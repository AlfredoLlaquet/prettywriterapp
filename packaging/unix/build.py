"""Create the FreeBSD package from the normal make install tree."""

import argparse
import json
import os
from pathlib import Path
import platform
import re
import shutil
import subprocess
import sys
import tempfile


REPOSITORY = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPOSITORY / "packaging/release"))
from assets import FREEBSD_REVISIONS, INSTALLERS, project_version, revised_version

WEBSITE = "https://github.com/AlfredoLlaquet/prettywriterapp"
CONTACT = "AlfredoLlaquet@users.noreply.github.com"
SUMMARY = "Keyboard-driven editor for plain-text manuscripts"
DESCRIPTION = "Write numbered crumbs, novels and other prose in a word-wrapped Qt 6 editor."
FIXTURE_VERSION = "0.0.1"


def output(*args, cwd=None):
    return subprocess.check_output(args, cwd=cwd, text=True).strip()


def installed_files(root):
    return sorted(path for path in root.rglob("*") if path.is_file())


def build_pkg(stage, work, destination, version, source_commit):
    meta = work / "metadata"
    meta.mkdir(exist_ok=True)
    dependencies = {}
    for name in ("qt6-base", "qt6-wayland", "glib", "hunspell", "en-hunspell", "en-mythes",
                 "poppler-utils", "noto-emoji", "kf6-syntax-highlighting"):
        origin, installed_version = output("pkg", "query", "%o %v", name).split()
        dependencies[name] = {"origin": origin, "version": installed_version}
    manifest = {
        "name": "prettywriter", "origin": "editors/prettywriter", "version": version,
        "comment": SUMMARY, "desc": DESCRIPTION, "maintainer": CONTACT, "www": WEBSITE,
        "prefix": "/usr/local", "categories": ["editors"], "deps": dependencies,
        "licenses": ["GPL-3.0-only", "CC-BY-4.0", "MyThes", "CC0-1.0", "Unicode-DFS-2016", "Unicode-3.0"], "licenselogic": "and",
        "abi": output("pkg", "config", "ABI"),
        "annotations": {"FreeBSD_version": output("uname", "-U")},
    }
    if source_commit:
        manifest["annotations"]["source_commit"] = source_commit
    (meta / "+MANIFEST").write_text(json.dumps(manifest), encoding="utf-8")
    prefix = stage / "usr/local"
    plist = work / "plist"
    plist.write_text("@owner root\n@group wheel\n" +
                     "".join(f"{file.relative_to(prefix)}\n" for file in installed_files(prefix)),
                     encoding="utf-8")
    subprocess.run(["pkg", "create", "-m", meta, "-p", plist, "-r", stage, "-o", work], check=True)
    shutil.copy2(work / f"prettywriter-{version}.pkg", destination)


def native_target():
    if platform.system() == "FreeBSD":
        abi = output("pkg", "config", "ABI").lower()
        for major in ("14", "15"):
            if abi == f"freebsd:{major}:amd64":
                return f"freebsd{major}"
    raise SystemExit("Create this package on amd64 FreeBSD 14 or 15.")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("destination", type=Path)
    parser.add_argument("--upgrade-fixture", action="store_true", help="also build a CI-only, earlier package")
    parser.add_argument("--freebsd-revision", type=int, metavar="N",
                        help="append a FreeBSD package revision, e.g. 4.0_1; the application stays at 4.0")
    parser.add_argument("--build-dir", type=Path, help="stage the executable from this configured CMake build")
    parser.add_argument("--source-commit", help="record the verified Git commit in the package manifest")
    args = parser.parse_args()
    if args.source_commit and not re.fullmatch(r"[0-9a-f]{40}", args.source_commit):
        parser.error("--source-commit requires a full Git commit hash")
    target = native_target()
    prefix = "/usr/local"
    version = project_version()
    revision = FREEBSD_REVISIONS.get((version, target), 0)
    if args.freebsd_revision is not None:
        if args.freebsd_revision < 0:
            parser.error("--freebsd-revision requires a nonnegative revision on FreeBSD")
        revision = args.freebsd_revision
    filename_version = revised_version(version, revision)
    filename = INSTALLERS[target].format(version=filename_version)
    args.destination.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory() as temp:
        work = Path(temp)
        stage = work / "stage"
        if args.build_dir:
            subprocess.run(["cmake", "--install", str(args.build_dir.resolve()), "--prefix", prefix],
                           env={**os.environ, "DESTDIR": str(stage)}, check=True)
        else:
            subprocess.run(["make", "install", f"DESTDIR={stage}", f"PREFIX={prefix}"], cwd=REPOSITORY, check=True)
        payload = stage / prefix.lstrip("/")
        executable = payload / "bin/prettywriter"
        if output(executable, "--version") != f"Pretty Writer™ {version}":
            raise ValueError("The installed executable version differs from src/qt/buildinfo.h.")
        subprocess.run(["strip", executable], check=True)
        build_pkg(stage, work, args.destination / filename, filename_version, args.source_commit)
        if args.upgrade_fixture:
            marker = payload / "share/prettywriter/upgrade-fixture"
            marker.parent.mkdir(exist_ok=True)
            marker.write_text("Removed when the release replaces the CI fixture.\n")
            earlier = revised_version(version, revision - 1) if revision else FIXTURE_VERSION
            build_pkg(stage, work, args.destination / "UpgradeFixture.pkg", earlier, args.source_commit)


if __name__ == "__main__":
    main()
