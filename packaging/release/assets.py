"""Names shared by native packagers, release staging and signed build records."""

from pathlib import Path
import re
import sys


ROOT = Path(__file__).resolve().parents[2]
INSTALLERS = {
    "freebsd15": "prettywriter-{version}-FreeBSD-15-amd64.pkg",
    "freebsd14": "prettywriter-{version}-FreeBSD-14-amd64.pkg",
    "openbsd": "prettywriter-{version}.tgz",
    "flatpak": "PrettyWriter-{version}-Linux-x86_64.flatpak",
    "windows": "PrettyWriter-{version}-Windows-x64-Setup.exe",
    "macos": "PrettyWriter-{version}-macOS-Universal.dmg",
}
# The first public package must upgrade the trial package already in use on FreeBSD 15.
FREEBSD_REVISIONS = {("0.7.0", "freebsd15"): 1}


def revised_version(version, revision):
    return f"{version}_{revision}" if revision else version


def project_version():
    header = (ROOT / "src/qt/buildinfo.h").read_text(encoding="utf-8")
    match = re.search(r'^inline constexpr char version\[\] = "(\d+\.\d+(?:\.\d+)?)";$',
                      header, re.MULTILINE)
    if not match:
        raise ValueError("Missing or invalid version in src/qt/buildinfo.h")
    return match.group(1)


def installers(version):
    return {target: name.format(version=revised_version(version, FREEBSD_REVISIONS.get((version, target), 0)))
            for target, name in INSTALLERS.items()}


if __name__ == "__main__":
    version = project_version()
    targets = installers(version)
    command = sys.argv[1:]
    if command == ["version"]:
        print(version)
    elif command == ["all"]:
        print(*targets.values(), sep="\n")
    elif len(command) == 3 and command[0] == "notes":
        repository, tag = command[1:]
        if tag != f"v{version}":
            sys.exit("Release tag and application version differ")
        notes = Path(__file__).with_name("notes.md").read_text(encoding="utf-8")
        changelog = Path(__file__).with_name("changes") / f"{version}.md"
        changes = changelog.read_text(encoding="utf-8").strip() if changelog.is_file() else ""
        for key, value in dict(targets, REPOSITORY=repository, TAG=tag, CHANGES=changes).items():
            notes = notes.replace(f"@{key}@", value)
        if re.search(r"@[a-zA-Z0-9.]+@", notes):
            sys.exit("Unknown placeholder in release notes")
        print(notes.lstrip(), end="")
    elif len(command) == 1 and command[0] in targets:
        print(targets[command[0]])
    else:
        sys.exit("Usage: assets.py {version|all|" + "|".join(targets) + "}\n"
                 "       assets.py notes REPOSITORY TAG")
