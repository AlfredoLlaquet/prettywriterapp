"""Render Pretty Writer PDFs and use LibreOffice to print its OpenDocument files.

Run with Python 3, Pillow, PyMuPDF, Poppler's pdftoppm and pdftotext, and LibreOffice.
The arguments are the test-tableexports executable and a folder for the results.
"""
import argparse
import hashlib
from pathlib import Path
import shutil
import subprocess
import tempfile
from xml.etree import ElementTree as ET
import zipfile

import fitz
from PIL import Image, ImageChops

POINTS_PER_MM = 72 / 25.4
TABLE = "┌───────────┬───────────┐\n│ Apples    │ Pears     │\n└───────────┴───────────┘"
MUSEUM = Path(__file__).parent / "manuscripts" / "10-Museum-Catalog"


def render(path, scale, output=None):
    """One PDF point spans scale pixels on each axis."""
    folder = output if output is not None else path.parent
    subprocess.run(["pdftoppm", "-r", str(72 * scale), "-png", path, folder / path.stem],
                   check=True, timeout=30)
    for name in sorted(folder.glob(path.stem + "-*.png")):
        with Image.open(name) as image:
            yield image.convert("RGB")


def word_boxes(path, scale):
    xml = subprocess.check_output(["pdftotext", "-bbox", path, "-"], timeout=15)
    for index, page in enumerate(ET.fromstring(xml).findall(".//{*}page")):
        for word in page.findall("./{*}word"):
            box = tuple(round(float(word.get(side)) * scale) for side in ("xMin", "yMin", "xMax", "yMax"))
            yield word.text, (index, box)


def test_print_colors(binary, folder):
    folder.mkdir()
    for path in MUSEUM.iterdir():
        shutil.copyfile(path, folder / path.name)
    (folder / "Reading.pretty.txt").write_text("Reading.", encoding="utf-8")
    (folder / "Details.pretty.txt").write_text("\n".join((
        "━ Catalog ━", "─ Fruit ─", "◖Vendors◗ (https://example.org/)", TABLE,
        " ━" * 50, "Paper sample", " ═" * 50, "● missing.png ○", "● fruit.png ○")), encoding="utf-8")
    Image.new("RGB", (240, 96), "red").save(folder / "fruit.png")
    subprocess.run([binary, "--print-colors", folder], check=True, timeout=60)
    for source in sorted(folder.glob("*.pretty.txt")):
        reference = None
        for view in ("writing", "pretty"):
            for theme in ("light", "dark", "again", "desktop-light", "desktop-dark"):
                path = folder / f"{source.stem}-{view}-{theme}.pdf"
                pages = []
                for page in render(path, 1):
                    assert page.convert("L").getextrema()[0] < 60, (path, "missing dark ink")
                    if source.name == "Details.pretty.txt" and reference is None:
                        words = dict(word_boxes(path, 1))
                        for label in ("Catalog", "Fruit", "Vendors", "Apples", "Pears", "Paper"):
                            box = words[label][1]
                            assert page.crop(box).convert("L").getextrema()[0] < 110, (path, label)
                    pages.append(hashlib.sha256(page.tobytes()).digest())
                assert pages, path
                if reference is None:
                    reference = pages
                assert pages == reference, (path, "the rendered pages changed with the screen colors or view")
        print(f"All 10 printed copies of {source.name} matched pixel for pixel. Pages per copy: {len(reference)}.")


def test_continued_paragraph(binary, folder):
    """A visually blank margin must not add another copy of a line to the text."""
    folder.mkdir()
    Image.new("RGB", (240, 96), "red").save(folder / "fruit.png")
    words = [f"word{i:04}" for i in range(940)]
    expected = words.copy()
    for i, label, notation in ((391, "Italic", "◃Italic▹"), (429, "Bold", "◂Bold▸"),
                               (580, "Visit", "◖Visit◗ (https://example.org/)"),
                               (795, "Back", '◖Back◗ (#main"Long")')):
        words[i], expected[i] = notation, label
    words.insert(645, "● (25%,>,~) fruit.png ○")
    (folder / "Long.pretty.txt").write_text("━ Long ━\n" + " ".join(words), encoding="utf-8")
    subprocess.run([binary, "--print-colors", folder], check=True, timeout=60)
    copies = sorted(folder.glob("*.pdf"))
    assert len(copies) == 10, copies
    reference = None
    for path in copies:
        # A crop or a reader that honors clipping can hide repeated words.
        text = subprocess.check_output(["pdftotext", "-raw", path, "-"], encoding="utf-8", timeout=15)
        assert text.split() == ["Long", *expected], (path, "missing or repeated text at a page break")
        pages, links, styles, pictures = [], [], {}, []
        with fitz.open(path) as book:
            assert len(book) >= 3, path
            for page in book:
                pixels = page.get_pixmap()
                pages.append(hashlib.sha256(pixels.samples).digest())
                for picture in page.get_image_info():
                    bounds = fitz.Rect(picture["bbox"])
                    if page.rect.contains(bounds):
                        assert page.number > 0, (path, "the picture must exercise a continuation page")
                        pictures.append(pixels.pixel(int(bounds.x0 + 5), int(bounds.y0 + 5)))
                if page.number == 0:
                    continue
                links.extend(page.get_links())
                for block in page.get_text("dict", flags=0)["blocks"]:
                    for line in block["lines"]:
                        for span in line["spans"]:
                            label = span["text"].strip()
                            if label:
                                color = 0x174C88 if label in ("Visit", "Back") else 0
                                assert span["color"] == color, (path, page.number + 1, label, span["color"])
                                styles[label] = span["flags"]
        assert styles["Italic"] & fitz.TEXT_FONT_ITALIC and styles["Bold"] & fitz.TEXT_FONT_BOLD, path
        assert len(links) == 2 and links[0].get("uri") == "https://example.org/" and links[1].get("page") == 0
        assert len(pictures) == 1 and pictures[0][0] > 245 and max(pictures[0][1:]) < 10, (path, pictures)
        if reference is None:
            reference = pages
        assert pages == reference, (path, "the printout changed with the desktop colors or view")
    print(f"All ten copies preserved a single paragraph across {len(reference)} pages, including its text and links.")


def create_manuscripts(folder):
    folder.mkdir()
    Image.new("RGB", (240, 96), "red").save(folder / "fruit.png")

    def write(name, text):
        (folder / f"{name}.pretty.txt").write_text(text, encoding="utf-8")

    for name, size in (("quarter", "25%,"), ("half", "50%,"), ("native", ""), ("explicit", "144x60,")):
        write(name, f"● ({size}>) fruit.png ○")
    cell = "● (50%,>,~) fruit.png ○"
    write("cell", "┌" + "─" * 32 + "┬" + "─" * 32 + "┐\n"
          + f"│ {cell:<31}│ {'Pears':<31}│\n" + "└" + "─" * 32 + "┴" + "─" * 32 + "┘")
    for position, symbol in (("left", "<"), ("center", "|"), ("right", ">")):
        for name, caption, flow in (("only", "", "~"), ("mixed", " Fruit for sale.", "~"), ("own", "", "-")):
            write(f"{position}-{name}", f"● (50%,{symbol},{flow}) fruit.png ○{caption}\n{TABLE}")
    # Move the anchor across the page boundary one line at a time.
    for count in range(32, 38):
        for name, caption in (("only", ""), ("mixed", " Fruit for sale.")):
            write(f"break-{count}-{name}", "Before.\n" * count + f"● (50%,>,~) fruit.png ○{caption}\n{TABLE}")


def check_odt(path):
    with zipfile.ZipFile(path) as book:
        root = ET.fromstring(book.read("content.xml"))
    frame, = root.findall(".//{*}frame")
    attributes = {key.split("}")[-1]: value for key, value in frame.attrib.items()}
    assert "rel-width" not in attributes, (path, "the frame specifies two widths")
    if path.name.startswith(("native.", "explicit.")):
        return
    percent = "25%" if path.name.startswith("quarter.") else "50%"
    assert percent in attributes["options"], (path, "the original percentage was lost")
    if path.name.endswith(("-only.pretty.odt", "-mixed.pretty.odt")):
        assert "~" in attributes["options"], (path, "the wrap option was lost")
    if not path.name.startswith(("quarter.", "half.")):
        assert len(root.findall(".//{*}table-cell")) == 2, (path, "the cells are not editable")


def check_table(path, ink, words, scale, cell_picture):
    # A red picture has a bright red channel. Only real black ink counts
    # toward the letters and borders, even if a PDF search finds hidden text.
    _, top, _, bottom = words["Pears"][1]
    if cell_picture:
        top, bottom = min(top, cell_picture[1]), max(bottom, cell_picture[3])
        assert cell_picture[2] <= ink.width / 2, (path, "the picture extends into the other cell")
    for word in ("Pears",) if cell_picture else ("Apples", "Pears"):
        letters = ink.crop(words[word][1])
        assert sum(letters.getprojection()[0]) > letters.width / 2, (path, "hidden word", word)
    edges = []
    for y in range(top - 8 * scale, bottom + 8 * scale):
        row = ink.crop((0, y, ink.width, y + 1))
        if sum(row.getprojection()[0]) > ink.width * 0.75:
            edges.append(y)
    assert edges and edges[0] <= top and edges[-1] >= bottom - 1, (path, "missing horizontal border", edges)
    left, _, right, _ = ink.crop((0, edges[0], ink.width, edges[0] + 1)).getbbox()
    for x in (left, (left + right) // 2, right):
        stripe = ink.crop((x - 3 * scale, top, x + 3 * scale, bottom))
        assert all(stripe.getprojection()[1]), (path, "missing vertical border", x)
    return edges[0]


def check_page_layout(path, office):
    name = path.name.split(".")[0]
    has_table = "-" in name or name == "cell"
    scale = 3 if has_table else 4
    words = dict(word_boxes(path, scale)) if has_table else {}
    pictures = []
    table_top = None
    for index, page in enumerate(render(path, scale)):
        red, green, _ = page.split()
        bounds = ImageChops.subtract(red, green).point(lambda value: 255 if value > 128 else 0).getbbox()
        if bounds:
            pictures.append((index, bounds))
            center = ((bounds[0] + bounds[2]) // 2, (bounds[1] + bounds[3]) // 2)
            r, g, b = page.getpixel(center)
            assert r > 245 and max(g, b) < 10, (path, "the picture changed color")
        if "Pears" in words and index == words["Pears"][0]:
            ink = red.point(lambda value: 255 if value < 170 else 0)
            table_top = index, check_table(path, ink, words, scale, bounds if name == "cell" else None)
    assert len(pictures) == 1, (path, "missing or split picture", pictures)
    number, (x0, y0, x1, y1) = pictures[0]
    width, height = (x1 - x0) / scale, (y1 - y0) / scale
    margin = 20 * POINTS_PER_MM if office else 60
    available = 170 * POINTS_PER_MM if office else page.width / scale - 2 * margin
    expected = {"explicit": 108, "native": 180, "quarter": available / 4,
                "cell": (available / 2 - (8 if office else 4.5)) / 2}.get(name, available / 2)
    ratio = 2.4 if name == "explicit" else 2.5
    assert abs(width / expected - 1) <= .01, (path, width, expected)
    assert abs(width / height / ratio - 1) <= .01, (path, width, height)
    if name.startswith("left-"):
        assert abs(x0 / scale - margin) < 1, (path, "left", x0)
    elif name.startswith("center-"):
        assert abs(x1 + x0 - page.width) <= 2 * scale, (path, "center", x0, x1)
    elif name != "cell":
        assert abs((page.width - x1) / scale - margin) < 1, (path, "right", x1)
    assert y0 >= (margin - 1) * scale and y1 <= page.height - (margin - 1) * scale, (path, "page margins")
    if name.endswith("-mixed"):
        line, box = words["Fruit"]
        assert line == number and y0 - scale <= box[1] < y1, (path, "text did not wrap beside the picture")
    if "-" in name:
        assert table_top and (number, y1 - 1) <= table_top, (path, "overlap", pictures, table_top)
    print(f"{path.parent.name}/{name} measured {width:.2f} × {height:.2f} points, ratio {width / height:.3f}.")
    return table_top and table_top[0] > number


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("binary", type=Path)
    parser.add_argument("evidence", type=Path)
    args = parser.parse_args()
    args.evidence.mkdir(exist_ok=True, parents=True)
    root = Path(tempfile.mkdtemp(prefix="pages-", dir=args.evidence.resolve()))
    print(f"Test copies and rendered pages are in {root}", flush=True)
    binary = args.binary.resolve()
    test_print_colors(binary, root / "colors")
    test_continued_paragraph(binary, root / "continuation")
    direct, office = root / "direct", root / "office"
    create_manuscripts(direct)
    subprocess.run([binary, "--render-pages", direct], check=True, timeout=45)
    originals = sorted(direct.glob("*.odt"))
    assert originals
    for path in originals:
        check_odt(path)
    office.mkdir()
    subprocess.run(["soffice", "-env:UserInstallation=" + (root / "profile").as_uri(),
                    "--headless", "--convert-to", "pdf", "--outdir", office, *originals],
                   check=True, timeout=90, stdout=subprocess.DEVNULL)
    for folder in (direct, office):
        breaks = [check_page_layout(folder / path.with_suffix(".pdf").name, folder == office) for path in originals]
        assert any(breaks), (folder, "no table moved to the next page")


if __name__ == "__main__":
    main()
