"""Open Pretty Writer's Markdown copies with Pandoc, markdown-it and cmark."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
from urllib.parse import unquote, urlsplit
from xml.etree import ElementTree as ET

from PIL import Image

from formats import FORMATS, test_illustrated_transfer

ORIGINALS = Path(__file__).parent / "manuscripts"
READERS = ("commonmark", "gfm", "markdown-it", "cmark")
MARKDOWN = "Markdown (*.md *.markdown)"


def verify_originals():
    entries = (ORIGINALS / "SHA256SUMS").read_text(encoding="utf-8").splitlines()
    assert len(entries) == 30
    for line in entries:
        digest, name = line.split("  ", 1)
        assert hashlib.sha256((ORIGINALS / name).read_bytes()).hexdigest() == digest, name


def convert(binary, env, source, copy, importing=False):
    observation = copy.with_suffix(".observed.txt")
    operation = "import" if importing else "export"
    subprocess.run([binary, operation, source, MARKDOWN, copy, observation], check=True, env=env, timeout=30,
                   stdout=subprocess.PIPE)
    text = observation.read_text(encoding="utf-8")
    if not importing:
        assert text == source.read_text(encoding="utf-8"), source
    observation.unlink()
    return text


def rendered(copy, reader):
    if reader == "cmark":
        # Retain the anchors in these test documents. cmark otherwise removes
        # embedded HTML, leaving internal links with no destination.
        command = ["cmark", "--unsafe", copy]
    elif reader == "markdown-it":
        command = ["markdown-it", copy]
    else:
        command = ["pandoc", "-f", reader, "-t", "html5", "--wrap=none", copy]
    html = subprocess.check_output(command, timeout=15)
    return ET.fromstring(b"<body>" + html + b"</body>")


def words(element):
    return "".join(element.itertext())


def pixels(path):
    with Image.open(path) as image:
        return image.size, image.convert("RGBA").tobytes()


def pictures(body, copy, expected):
    images = body.findall(".//img")
    assert len(images) == len(expected), (copy, [node.get("src") for node in images])
    evidence = []
    for image, (original, reference) in zip(images, expected.items()):
        src = image.attrib["src"]
        url = urlsplit(src)
        assert not (url.scheme or url.netloc or url.query or url.fragment), src
        target = (copy.parent / unquote(url.path)).resolve()
        assert target == original.resolve(), (copy, src, original)
        if reference is None:
            assert not target.exists()
            continue
        size, rgba = pixels(target)
        assert (size, rgba) == reference, src
        evidence.append(dict(address=src, size=size, rgba_sha256=hashlib.sha256(rgba).hexdigest()))
    return evidence


def check_manuscript(source, copy, body):
    text = source.read_text(encoding="utf-8")
    title = re.search(r"^━ (.+) ━$", text, re.M)[1]
    website, back = re.findall(r"◖([^◗]+)◗ \((.*)\)", text)
    assert back[1] == f'#main"{title}"'
    links = [(words(node), node.attrib["href"]) for node in body.findall(".//a[@href]")]
    assert len(links) == 2 and links[0] == website and links[1][0] == back[0], links
    target = links[1][1]
    assert target.startswith("#PW_") and len(body.findall(f'.//a[@id="{target[1:]}"]')) == 1, target
    heading = body.find("h1")
    assert words(heading) == title and heading.find(f'a[@id="{target[1:]}"]') is not None, title

    # An exported grid keeps the literal Pretty Text markers in each cell.
    # Check every emphasized phrase outside those literal blocks.
    styles = {}
    for tag, pattern in (("strong", r"^◂(.+?)▸$"), ("em", r"^◃(.+?)▹$")):
        styles[tag] = [words(node) for node in body.iter(tag)]
        assert styles[tag] == re.findall(pattern, text, re.M), (copy, styles)
    names = re.findall(r"● (.+?) ○", text)
    assert len(names) == 2
    expected = {source.parent / name: pixels(ORIGINALS / source.parent.name / name) for name in names}
    checks = pictures(body, copy, expected)
    return dict(title=title, links=links, emphasis=styles, pictures=checks)


def short_examples(binary, env, folder):
    folder.mkdir()
    source = folder / "Two titles.pretty.txt"
    query = "https://example.org/Mercury_(planet)?view=one&size=2#day"
    literal = r"# *stars* _text_ [label](address) <em>word</em> ~~ordinary~~ &copy; \\"
    text = f"""─ A ◃blue▹ day ─
─ ─ Notes
One paragraph
─ ─ ◃Notes▹
Small bell on the counter
◖◃Blue▹◗ (https://example.org)
◖A ◃blue▹ day◗ ({query})
◖Second notes◗ (#tit2"Notes"[2])
◖The bell◗ (#p"Small bell")
◖An◃-other▹ day◗ (https://example.org/a)
◖The ◃captain’▹s day◗ (https://example.org/b)
A ◂bold▸ and ◃quiet▹ and ◂◃both▹▸.
◂Year▸◃-round▹ work.
{literal}
    Four spaces.
\tOne tab."""
    sources = [folder / name for name in ("Pier.png", "deck view.png", "café.png", "a (day).png",
                                           "Port#2.png", "literal%20space.png", "absent picture.png")]
    for index, picture in enumerate(sources):
        text += f"\n● {picture.name} ○"
        if index < len(sources) - 1:
            Image.new("RGB", (90, 40), (200, 30, index)).save(picture)
    source.write_text(text, encoding="utf-8")
    empty, other = folder / "Empty", folder / "Different pictures"
    empty.mkdir()
    other.mkdir()
    for picture in sources:
        Image.new("RGB", (45, 60), "blue").save(other / picture.name)
    expected = {path: pixels(path) if path.exists() else None for path in sources}
    for directory in (folder, empty, other):
        copy = directory / "Two titles.md"
        convert(binary, env, source, copy)
        for reader in READERS:
            body = rendered(copy, reader)
            assert words(body.find("h1")) == "A blue day"
            assert words(body.find("h1/em")) == "blue"
            first, second = body.findall("h2")
            assert words(first) == words(second) == "Notes" and first.find("a") is None
            bell = next(p for p in body.findall("p") if words(p).startswith("Small bell"))
            blue, day, notes, paragraph, leading, trailing = body.findall(".//a[@href]")
            assert words(blue) == words(blue.find("em")) == "Blue" and blue.get("href") == "https://example.org"
            assert words(day) == "A blue day" and words(day.find("em")) == "blue" and day.get("href") == query
            for link, destination in ((notes, second), (paragraph, bell)):
                assert link.attrib["href"] == "#" + destination.find("a").attrib["id"]
            assert words(leading) == "An-other day" and words(leading.find("em")) == "-other"
            assert words(trailing) == "The captain’s day" and words(trailing.find("em")) == "captain’"
            assert [words(e) for e in body.iter("strong")] == ["bold", "both", "Year"]
            assert [words(e) for e in body.iter("em")] == [
                "blue", "Notes", "Blue", "blue", "-other", "captain’", "quiet", "both", "-round"]
            assert body.find(".//strong/em") is not None or body.find(".//em/strong") is not None
            assert literal in [words(p) for p in body.findall("p")]
            assert body.find(".//pre") is None and "Four spaces." in words(body) and "One tab." in words(body)
            pictures(body, copy, expected)
        imported = convert(binary, env, source, copy, importing=True)
        assert re.findall(r"● (.+?) ○", imported) == [p.as_posix() for p in sources], imported
        assert '◖Second notes◗ (#tit2"Notes"[2])\n◖The bell◗ (#p"Small bell")' in imported
        assert "◖An◃-other▹ day◗" in imported and "◖The ◃captain’▹s day◗" in imported


def both_views(binary, env, folder):
    """Keep the original pictures in place when changing the editor view."""
    folder.mkdir()
    source = folder / "Clock.pretty.txt"
    source.write_text('━ Clock ━\nA ◃blue▹ day. Read ◖again◗ (#main"Clock")\n● Clock face.png ○', encoding="utf-8")
    picture = folder / "Clock face.png"
    Image.new("RGB", (90, 40), "red").save(picture)
    observed = folder / "observed.txt"
    hashes = {}
    for kind, suffix in (("md", ".md"), ("txt", ".txt"), ("fixed", ".fixed.txt")):
        copies = []
        for view in ("writing", "pretty-text"):
            copy = folder / (view + suffix)
            subprocess.run([binary, "export", source, FORMATS[kind], copy, observed, view, "0"],
                           check=True, env=env, timeout=30)
            assert observed.read_bytes() == source.read_bytes(), view
            copies.append(copy.read_bytes())
        assert copies[0] == copies[1], (kind, "The active view changed the exported copy.")
        if kind == "md":
            for reader in READERS:
                body = rendered(copy, reader)
                assert words(body.find("p/em")) == "blue"
                assert body.find(".//a[@href]").get("href") == "#" + body.find("h1/a").get("id")
                pictures(body, copy, {picture: pixels(picture)})
        else:
            gap = "  " if kind == "fixed" else " "
            expected = f'━ Clock ━\nA ◃blue▹ day.{gap}Read again (#main"Clock")\n[Clock face.png]'
            assert copies[0] == expected.encode("utf-8"), copies
        hashes[kind] = hashlib.sha256(copies[0]).hexdigest()
    return hashes


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("binary", type=Path)
    parser.add_argument("evidence", type=Path, help="A fresh folder outside the checkout")
    parser.add_argument("--examples-only", action="store_true",
                        help="Use when web_copies.py checks the ten full manuscripts separately.")
    args = parser.parse_args()
    binary, output = args.binary.resolve(), args.evidence.resolve()
    output.mkdir(parents=True, exist_ok=True)
    env = dict(os.environ, XDG_DATA_HOME=str(output / "data"), XDG_CONFIG_HOME=str(output / "settings"))
    env.setdefault("QT_QPA_PLATFORM", "offscreen")
    verify_originals()
    try:
        hashes = both_views(binary, env, output / "Views")
        evidence = {"matching_views": hashes} if args.examples_only else {}
        if not args.examples_only:
            manuscripts = output / "manuscripts"
            shutil.copytree(ORIGINALS, manuscripts)
            copies = output / "copies"
            copies.mkdir()
            for source in sorted(manuscripts.glob("*/*.pretty.txt")):
                copy = copies / (source.parent.name + ".md")
                convert(binary, env, source, copy)
                evidence[copy.name] = {reader: check_manuscript(source, copy, rendered(copy, reader))
                                       for reader in READERS}
                reopened = convert(binary, env, source, copy, importing=True)
                title = evidence[copy.name]["commonmark"]["title"]
                assert f"━ {title} ━" in reopened and f'(#main"{title}")' in reopened, copy
            assert len(evidence) == 10
        short_examples(binary, env, output / "Examples")
        # Follow an embedded Word picture through import, Save As and a new
        # Markdown folder containing a different picture with the same name.
        copy, picture = test_illustrated_transfer(binary, output / "Transfer", env)
        original = pixels(picture)
        assert original != pixels(copy.parent / picture.name)
        for reader in READERS:
            pictures(rendered(copy, reader), copy, {picture: original})
        (output / "evidence.json").write_text(json.dumps(evidence, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")
    finally:
        verify_originals()
    if not args.examples_only:
        print("Pandoc (CommonMark and GFM), markdown-it and cmark verified ten return links, ten websites, twenty pictures and all emphasized phrases.")
    print("Writing View and Pretty Text produced identical Markdown, plain text and fixed-width text.")
    print("All Markdown readers checked the short examples in three folders and the imported Word picture.")
    print("Pretty Writer reopened the short examples. All 30 originals are unchanged.")


if __name__ == "__main__":
    main()
