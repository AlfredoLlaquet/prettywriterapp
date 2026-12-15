"""Inspect ten Word, ten OpenDocument and ten PDF exports in a shared results folder.

Word and OpenDocument need both checks. A picture can be present in a package
and still fail to appear when LibreOffice prints the document. Poppler renders
every page, including Pretty Writer’s direct PDF copies. PyMuPDF supplies the
locations of text, links and pictures to check against the rendered page.
"""
import argparse
import hashlib
from io import BytesIO
import json
from pathlib import Path
import re
import subprocess
import tempfile
import unicodedata
from xml.etree import ElementTree as ET
import zipfile

import fitz
from PIL import Image, ImageChops, ImageStat

from formats import attribute, local
from manuscript_copies import normalize, reference
from page_layout import render


class Manuscript:
    """Read the particular conventions of the ten source manuscripts independently of Qt."""
    def __init__(self, path):
        self.path = path
        self.text = reference(path)
        source = path.read_text(encoding="utf-8")
        self.links = re.findall(r"◖([^◗]+)◗ \((.*)\)", source)
        self.pictures = [path.parent / name for name in re.findall("● (.*) ○", source)]
        self.bold = re.findall("◂([^▸]+)▸", source)
        self.italic = re.findall("◃([^▹]+)▹", source)
        self.headings = []
        self.items = []
        self.table = []
        self.paragraphs = []
        self.strong = []
        for line in source.splitlines():
            if line.startswith(("│", "║", "┃")):
                cells = [s.strip() for s in re.split("[│║┃]", line)[1:-1]]
                self.table.append([s.strip("◂▸") for s in cells])
                self.paragraphs.extend(self.table[-1])
            elif line.startswith(("─ ", "━ ")):
                words = line.strip(" ─━")
                self.headings.append((line.count("─ ") if line.startswith("─") else 0, words))
                self.paragraphs.append(words)
                self.strong.append(words)
            elif line and not re.fullmatch(r"[\u2500-\u257f ]+|● .* ○", line):
                if re.match(r"^(?:[*•-]|\(\d+\)|\d+\.) ", line):
                    self.items.append(line)
                self.paragraphs.append(line.partition("◗")[0].strip("◖◃◂▹▸"))
            self.strong.extend(re.findall("◂([^▸]+)▸", line))
        assert len(self.items) == 6 and len(self.pictures) == len(self.links) == 2, path
        assert normalize("".join(self.paragraphs)) == self.text, path
        assert self.links[1][1] == f'#main"{self.headings[0][1]}"', path


def same(actual, expected, location):
    """Report the first difference, even when only the length differs."""
    if actual != expected:
        i = next((i for i, (a, b) in enumerate(zip(actual, expected)) if a != b), min(len(actual), len(expected)))
        size = 40 if isinstance(actual, str) else 1
        raise AssertionError((location, i, "read", actual[i:i+size], "expected", expected[i:i+size]))


def printed(text):
    # A typesetter can replace an f and an i with one ligature.
    return normalize(unicodedata.normalize("NFKC", text))


def inspect_xml(copy, source):
    """Follow actual drawing and bookmark references. Ignore the stored Pretty Text addresses."""
    word = copy.suffix == ".docx"
    with zipfile.ZipFile(copy) as book:
        root = ET.fromstring(book.read("word/document.xml" if word else "content.xml"))
        if word:
            relations = ET.fromstring(book.read("word/_rels/document.xml.rels"))
            targets = {relation.get("Id"): relation.get("Target") for relation in relations}
            paths = ["word/" + targets[attribute(blip, "embed")] for blip in root.findall(".//{*}blip")]
            def words(node):
                return "".join(run.text or "" for run in node.findall(".//{*}t"))
        else:
            paths = [attribute(node, "href") for node in root.findall(".//{*}image")]
            styles = {attribute(node, "name"): node for node in root.findall(".//{*}style")}
            for space in root.findall(".//{*}s"):
                space.text = " " * int(attribute(space, "c") or 1)
            def words(node):
                return "".join("".join(run.itertext()) for run in node.findall(".//{*}span"))
        digests = []
        for path, original in zip(paths, source.pictures, strict=True):
            with Image.open(BytesIO(book.read(path))) as embedded, Image.open(original) as image:
                assert embedded.size == image.size, (copy, path, embedded.size, image.size)
                pixels = embedded.convert("RGBA").tobytes()
                assert pixels == image.convert("RGBA").tobytes(), (copy, path, "different pixels")
                digests.append(hashlib.sha256(pixels).hexdigest())

    headings, bold, italic, paragraphs, links = [], [], [], [], []
    bookmarks = {}
    dividers = 0
    for p in root.iter():
        if local(p.tag) not in ("p", "h"):
            continue
        text = words(p)
        if text:
            paragraphs.append(text)
        if word:
            style = p.find("{*}pPr/{*}pStyle")
            name = attribute(style, "val") if style is not None else ""
            if name == "Title" or name.startswith("Heading"):
                headings.append((0 if name == "Title" else int(name[7:]), text))
            dividers += p.find("{*}pPr/{*}pBdr/{*}bottom") is not None
            for run in p.findall(".//{*}r"):
                if run.find("{*}rPr/{*}b") is not None:
                    bold.append(words(run))
                if run.find("{*}rPr/{*}i") is not None:
                    italic.append(words(run))
            for mark in p.findall("{*}bookmarkStart"):
                bookmarks[attribute(mark, "name")] = text
            for link in p.findall("{*}hyperlink"):
                anchor = attribute(link, "anchor")
                links.append((words(link), bookmarks[anchor] if anchor else targets[attribute(link, "id")]))
        else:
            name = attribute(p, "style-name")
            if local(p.tag) == "h":
                level = 0 if name == "CrumbMainTitle" else int(attribute(p, "outline-level"))
                headings.append((level, text))
            dividers += bool(attribute(styles[name].find("{*}paragraph-properties"), "border-bottom"))
            for run in p.findall(".//{*}span"):
                props = styles[attribute(run, "style-name")].find("{*}text-properties")
                if attribute(props, "font-weight") == "bold":
                    bold.append("".join(run.itertext()))
                if attribute(props, "font-style") == "italic":
                    italic.append("".join(run.itertext()))
            for mark in p.findall("{*}bookmark"):
                bookmarks[attribute(mark, "name")] = text
            for link in p.findall("{*}a"):
                address = attribute(link, "href")
                links.append((words(link), bookmarks[address[1:]] if address.startswith("#") else address))
    table, = root.findall(".//{*}tbl" if word else ".//{*}table")
    rows = [[words(c) for c in r.findall("{*}tc" if word else "{*}table-cell")]
            for r in table.findall("{*}tr" if word else "{*}table-row")]
    same(rows, source.table, copy)
    same(headings, source.headings, copy)
    same(paragraphs, source.paragraphs, copy)
    same(bold, source.bold, copy)
    same(italic, source.italic, copy)
    same(links, [source.links[0], (source.links[1][0], source.headings[0][1])], copy)
    assert dividers == 1, (copy, dividers)
    return {"pixels_sha256": digests, "links": links}


def rendered_picture(page, pixels, scale, box, original):
    """Measure the displayed picture and compare its colors after printing."""
    rect = fitz.Rect(box)
    assert page.rect.contains(rect), (original, rect)
    with Image.open(original) as image:
        # None of these twenty originals requests resizing. Pretty Writer uses
        # 96 pixels per inch and PDF pages use 72 points per inch.
        assert abs(rect.width / (image.width * .75) - 1) < .01, (original, rect)
        assert abs(rect.height / (image.height * .75) - 1) < .01, (original, rect)
        assert abs((rect.width / rect.height) / (image.width / image.height) - 1) < .01, (original, rect)
        # Rounding and compression differ among the three PDF writers.
        sample = pixels.crop(tuple(round(v * scale) for v in rect)).resize((96, 32))
        difference = ImageChops.difference(image.convert("RGB").resize(sample.size), sample)
        error = max(ImageStat.Stat(difference).mean)
        assert error < 10, (original, "rendered picture changed", error)
    return {"page": page.number + 1, "bounds_points": list(rect), "mean_channel_error": round(error, 2)}


def strokes(projection, threshold, scale):
    """Treat the two lines of a double border as a single edge."""
    groups = []
    for position, ink in enumerate(projection.tobytes()):
        if ink < threshold:
            continue
        if not groups or position - groups[-1][-1] > 4 * scale:
            groups.append([])
        groups[-1].append(position)
    return [(g[0] + g[-1]) // 2 for g in groups]


def grid(ink, scale, columns, location):
    """Measure long horizontal lines and check every vertical edge between them."""
    lines = strokes(ink.resize((1, ink.height), Image.Resampling.BOX), 160, scale)
    borders = set()
    rows = []
    # When a table continues on another page Qt extends the vertical edges
    # to the lower margin and draws the next horizontal line on the new page.
    ends = lines[1:]
    if lines and lines[-1] > .7 * ink.height:
        ends.append(ink.getbbox()[3] - 1)
    for top, bottom in zip(lines, ends):
        if bottom - top < 12 * scale:
            continue
        band = ink.crop((0, top + 2 * scale, ink.width, bottom - 2 * scale))
        edges = strokes(band.resize((ink.width, 1), Image.Resampling.BOX), 190, scale)
        if not edges:
            continue
        assert len(edges) == columns + 1, (location, "table borders", edges, top, bottom)
        # The test manuscripts have equal columns, with one extra position
        # assigned to a few columns to fill the grid.
        width = (edges[-1] - edges[0]) / columns
        assert all(abs(right - left - width) < width * .06 for left, right in zip(edges, edges[1:])), edges
        borders.update((top, bottom))
        rows.append((top / scale, bottom / scale, [x / scale for x in edges]))
    return rows, len(set(lines) - borders)


def read_words(words, left, top, right, bottom):
    """Read the words centered inside a printed cell or a clickable link."""
    return printed("".join(word[4] for word in words if left < (word[0] + word[2]) / 2 < right
                           and top < (word[1] + word[3]) / 2 < bottom))


def inspect_print(pdf, source, folder):
    """Check all the words, including the ones in cells, on each printed page."""
    text = subprocess.check_output(["pdftotext", "-raw", pdf, "-"], encoding="utf-8", timeout=30)
    scale = 2
    pictures, rows, links = [], [], {}
    cells, fragments = [], []
    expected_cells = [[normalize(c) for c in row] for row in source.table]
    bold, italic = [], []
    dividers = 0
    # Keep the rendered pages clear of the shared output folder. Poppler names
    # its files after the PDF, so each reader has its own directory.
    folder.mkdir(parents=True)
    with fitz.open(pdf) as book:
        for page, pixels in zip(book, render(pdf, scale, folder), strict=True):
            location = (pdf, page.number + 1)
            ink = pixels.convert("L").point(lambda value: 255 if value < 170 else 0)
            for image in page.get_image_info():
                original = source.pictures[len(pictures)]
                pictures.append(rendered_picture(page, pixels, scale, image["bbox"], original))
                ink.paste(0, tuple(round(v * scale) for v in image["bbox"]))
            words = page.get_text("words")
            for word in words:
                if not word[4].strip():
                    continue
                box = tuple(round(v * scale) for v in word[:4])
                assert ink.crop(box).getbbox(), (location, "missing ink", word)
            for block in page.get_text("dict", flags=0)["blocks"]:
                for line in block["lines"]:
                    for span in line["spans"]:
                        if span["flags"] & fitz.TEXT_FONT_BOLD:
                            bold.append(span["text"])
                        if span["flags"] & fitz.TEXT_FONT_ITALIC:
                            italic.append(span["text"])
            for link in page.get_links():
                if link["kind"] == fitz.LINK_URI:
                    target = link["uri"]
                else:
                    assert link.get("page") == 0, (location, link)
                    target = "first page"
                # A long link can occupy two lines. Every clickable area
                # must cover the corresponding words, even at a page break.
                words_under_link = read_words(words, *link["from"])
                assert words_under_link, (location, "link in a blank area", link)
                links[target] = links.get(target, "") + words_under_link
            # The blue channel excludes long blue link underlines. Black table
            # edges and the divider are dark in all three channels.
            black = pixels.getchannel("B").point(lambda value: 255 if value < 120 else 0)
            for image in page.get_image_info():
                black.paste(0, tuple(round(v * scale) for v in image["bbox"]))
            table_rows, rules = grid(black, scale, len(source.table[0]), location)
            for top, bottom, edges in table_rows:
                fragment = [read_words(words, left, top, right, bottom)
                            for left, right in zip(edges, edges[1:])]
                fragments.extend(fragment)
                if cells and cells[-1] != expected_cells[len(cells) - 1]:
                    # Writer may split a row across pages. Join each column
                    # to its continuation before comparing cells in order.
                    assert rows[-1][0] == page.number, (location, cells[-1])
                    cells[-1] = [a + b for a, b in zip(cells[-1], fragment, strict=True)]
                else:
                    cells.append(fragment)
                rows.append((page.number + 1, top, bottom, edges))
            dividers += rules
        pages = len(book)
    same(cells, expected_cells, (pdf, "printed cells"))
    # Poppler gives the words in print order when a row straddles a page break.
    # Include every character it read, even outside the margins.
    expected = source.text
    if len(rows) > len(expected_cells):
        table = "".join(c for row in expected_cells for c in row)
        expected = expected.replace(table, "".join(fragments))
    same(printed(text), expected, pdf)
    same(printed("".join(bold)), normalize("".join(source.strong)), (pdf, "bold"))
    same(printed("".join(italic)), normalize("".join(source.italic)), (pdf, "italics"))
    same(list(links), [source.links[0][1], "first page"], (pdf, "links"))
    same(list(links.values()), [normalize(label) for label, _ in source.links], (pdf, "link text"))
    assert len(pictures) == 2, (pdf, pictures)
    assert len(rows) >= len(source.table) and dividers == 1, (pdf, rows, dividers)
    return {"pages": pages, "pictures": pictures, "links": links,
            "table_rows": rows, "dividers": dividers, "characters": len(source.text)}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("results", type=Path)
    root = parser.parse_args().results.resolve()
    sources = [Manuscript(p) for p in sorted((root / "manuscripts").glob("*/*.pretty.txt"))]
    assert len(sources) == 10 and sum(len(s.text) for s in sources) == 58415
    assert sum(len(s.headings) for s in sources) == 113
    assert sum(len(s.bold) for s in sources) == 50 and sum(len(s.italic) for s in sources) == 10
    output = Path(tempfile.mkdtemp(prefix="office-", dir=root))
    print("LibreOffice printouts, Poppler pages and measurements are in", output, flush=True)
    results = {}
    for fmt in ("pdf", "docx", "odt"):
        copies = [root / "copies" / (s.path.parent.name + "." + fmt) for s in sources]
        folder = output / fmt
        folder.mkdir()
        if fmt != "pdf":
            subprocess.run(["soffice", "-env:UserInstallation=" + (output / "profile").as_uri(),
                            "--headless", "--convert-to", "pdf", "--outdir", folder, *copies],
                           check=True, timeout=120)
        for copy, source in zip(copies, sources, strict=True):
            check = {}
            pdf = copy
            if fmt != "pdf":
                check = inspect_xml(copy, source)
                pdf = folder / copy.with_suffix(".pdf").name
            check["print"] = inspect_print(pdf, source, folder / copy.stem)
            results[copy.name] = check
            print(copy.name, check["print"]["pages"], "pages checked.", flush=True)
            (output / "measurements.json").write_text(json.dumps(results, indent=2), encoding="utf-8")


if __name__ == "__main__":
    main()
