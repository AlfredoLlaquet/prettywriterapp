"""Check release downloads, the README links, source parts and their signed checksum list."""

import hashlib
import json
from pathlib import Path
import re
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch
from xml.etree import ElementTree


ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "packaging/release"))
import assets
import prepare


class ReleaseAssets(unittest.TestCase):
    def setUp(self):
        self.version = assets.project_version()
        self.names = assets.installers(self.version)

    def test_freebsd_package_revisions(self):
        with patch.dict(assets.FREEBSD_REVISIONS, {(self.version, "freebsd15"): 1}):
            packages = assets.installers(self.version)
            self.assertEqual(packages["freebsd15"], f"prettywriter-{self.version}_1-FreeBSD-15-amd64.pkg")
            self.assertEqual(packages["freebsd14"], f"prettywriter-{self.version}-FreeBSD-14-amd64.pkg")
        self.assertEqual(assets.revised_version(self.version, 0), self.version)
        self.assertEqual(assets.revised_version(self.version, 2), f"{self.version}_2")

    def test_linux_release_format(self):
        self.assertEqual(self.names["flatpak"], f"PrettyWriter-{self.version}-Linux-x86_64.flatpak")
        self.assertFalse(any(name.endswith(".deb") for name in self.names.values()))
        self.assertIn("flatpak-runtime-sources", prepare.SOURCE_PACKAGES)

    def test_flatpak_desktop_identity(self):
        app_id = "org.thecrumbs.PrettyWriter"
        recipe = ROOT / "packaging/flatpak"
        manifest = json.loads((recipe / f"{app_id}.json").read_text())
        metadata = ElementTree.parse(recipe / f"{app_id}.metainfo.xml.in")
        self.assertEqual(manifest["app-id"], app_id)
        self.assertEqual(metadata.findtext("id"), app_id)
        self.assertEqual(metadata.findtext("launchable"), f"{app_id}.desktop")
        self.assertEqual(manifest["command"], "prettywriter")
        self.assertIn("--share=network", manifest["finish-args"], "Writing View can load an image from its web address")
        self.assertTrue((ROOT / "data" / f"{app_id}.desktop").is_file())

    def test_readme_navigation(self):
        readme = (ROOT / "README.md").read_text(encoding="utf-8")
        attribution = "Created and directed by **Alfredo Llaquet-Alsina**. Implemented by **ChatGPT**."
        main_title, introduction = readme.split("\n\n", 1)
        self.assertTrue(main_title.startswith("# ") and main_title.endswith(" Pretty Writer™"))
        self.assertTrue(introduction.startswith(attribution + "\n\n"))
        headings = re.findall(r"^## (.+)$", readme, re.MULTILINE)
        self.assertEqual(headings[-1], "Nerd Section")
        self.assertEqual(headings[-2], "About the Author")
        self.assertEqual(headings[:3], ["Contents", "Install", "Update"])
        for topic in ("What travels with your document",
                      "How Words Are Counted", "Working with several documents", "Find and replace",
                      "Characters, Recurring, and spelling", "Statistics and daily count", "Bookmarks and saves"):
            self.assertIn(topic, headings, "The inherited reader guide and its offline Help topic must stay available")
        artwork = ElementTree.fromstring(main_title.removeprefix("# ").removesuffix(" Pretty Writer™"))
        self.assertEqual(artwork.get("href"), "data/prettywriter-mascot.png")
        image = artwork.find("img")
        self.assertEqual(image.get("align"), "right")
        self.assertEqual(image.get("src"), artwork.get("href"))
        self.assertEqual(artwork.get("aria-label"), "Open the full-size image")
        self.assertEqual(image.get("alt"), "")
        self.assertEqual(image.get("width"), "150")
        self.assertEqual(image.get("height", "150"), "150")
        for element in (image, artwork):
            self.assertIsNone(element.get("title"))
        self.assertNotIn("Project mascot", readme)
        self.assertNotIn("-caption.svg", readme)
        # Compare the approved artwork byte for byte, including its trademark.
        logo = (ROOT / image.get("src")).read_bytes()
        self.assertEqual(hashlib.sha256(logo).hexdigest(),
                         "b63787c55c74a0f0a6ddf56148250f6e1b6363c64c7b38109710c91fd97bdd7b")

        contents = readme.split("\n## Contents\n", 1)[1].split("\n## ", 1)[0].strip()
        sections = re.findall(r"^(#{2,6}) (.+)$", readme, re.MULTILINE)[1:]
        expected = []
        for level, title in sections:
            anchor = re.sub(r"[^\w -]", "", title.lower()).replace(" ", "-")
            expected.append("  " * (len(level) - 2) + f"- [{title}](#{anchor})")
        self.assertEqual(contents.splitlines(), expected)
        for platform in ("FreeBSD", "OpenBSD", "Linux", "macOS", "Windows"):
            for action in ("Install", "Update"):
                self.assertIn(f"### {action} on {platform}\n", readme)
        anchors = set()
        for heading in re.findall(r"^#{1,6} (.+)$", readme, re.MULTILINE):
            anchor = re.sub(r"[^\w -]", "", heading.lower()).replace(" ", "-")
            self.assertNotIn(anchor, anchors, heading)
            anchors.add(anchor)
        for target in re.findall(r"\]\(#([^)]+)\)", readme):
            self.assertIn(target, anchors, "Internal link must work on GitHub and in offline Help")

    def test_openbsd_description(self):
        # OpenBSD's pkg_create rejects the Unicode trademark sign in DESCR.
        description = (ROOT / "packaging/openbsd/port/pkg/DESCR").read_text(encoding="ascii")
        self.assertIn("Pretty Writer (TM)", description)

    def test_writing_resources(self):
        for file in ("data/prettywriter.qrc", "Makefile", "CMakeLists.txt"):
            self.assertNotIn("hidden-syntax.ttf", (ROOT / file).read_text(encoding="utf-8"))
        self.assertFalse((ROOT / "data/hidden-syntax.ttf").exists())

    def test_download_links(self):
        readme = (ROOT / "README.md").read_text(encoding="utf-8")
        notes = subprocess.check_output([sys.executable, assets.__file__, "notes", "owner/project",
                                         f"v{self.version}"], text=True)
        self.assertIn("pkg install ./" + self.names["freebsd15"], readme)
        self.assertIn("pkg install ./" + self.names["freebsd14"], readme)
        self.assertNotIn("/development/", readme + notes)
        for name in self.names.values():
            self.assertIn(f"[{name}](https://github.com/AlfredoLlaquet/prettywriterapp/releases/download/v{self.version}/{name})", readme)
            self.assertIn(f"https://github.com/owner/project/releases/download/v{self.version}/{name}", notes)
        self.assertNotRegex(notes, r"@[a-zA-Z0-9.]+@")
        self.assertNotIn(".deb", notes)

    def test_packaged_bytes(self):
        with tempfile.TemporaryDirectory() as temp:
            base = Path(temp)
            incoming, dist = base / "incoming", base / "dist"
            expected = {}
            for i, (target, name) in enumerate(self.names.items()):
                artifact = incoming / f"{target}-installer"
                artifact.mkdir(parents=True)
                expected[name] = bytes([i])
                (artifact / name).write_bytes(expected[name])
            for artifact, template in prepare.SOURCE_PACKAGES.items():
                name = template.format(version=self.version)
                folder = incoming / artifact
                folder.mkdir()
                (folder / name).write_bytes(b"123456789")
                expected[f"{name}.part001"] = b"12345678"
                expected[f"{name}.part002"] = b"9"
            with patch.object(prepare, "PART_SIZE", 8):
                prepare.collect(incoming, dist)
            self.assertEqual(set(path.name for path in dist.iterdir()), {*expected, "SHA256SUMS"})
            hashes = []
            for name, data in sorted(expected.items()):
                self.assertEqual((dist / name).read_bytes(), data)
                hashes.append(f"{hashlib.sha256(data).hexdigest()}  {name}\n")
            self.assertEqual((dist / "SHA256SUMS").read_text(encoding="ascii"), "".join(hashes))


if __name__ == "__main__":
    unittest.main()
