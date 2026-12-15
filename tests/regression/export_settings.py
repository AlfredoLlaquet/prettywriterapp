"""Use File → Export with different settings, then inspect the copies outside Qt."""
import argparse
import os
from pathlib import Path
import subprocess
import tempfile
from xml.etree import ElementTree as ET
import zipfile

from formats import FORMATS, attribute, local

# A separate blank line precedes the title, follows the title and separates
# two ordinary paragraphs. No line can serve two purposes in this example.
SOURCE = "\n".join(("Intro", "", "─ Header ─", "", "Body", "", "End",
                    " ━" * 50, "Clock", " ═" * 50, "• One", '"Wait..."\tToday',
                    "● (25%,>,~) Pier.jpg ○ A boat."))
BASE = {"font-family": "DejaVu Sans", "font-size": 20, "use-title-font": "true",
        "title-font-family": "DejaVu Serif", "raw-family": "DejaVu Sans Mono", "raw-size": 12,
        "before-title-percent": 35, "after-title-percent": 55, "blank-line-percent": 80,
        "generic-gap-percent": 0, "tab-width": 4, "image-spacing-percent": 25,
        "maximum-writing-width": 960, "smart-lists": "true", "smart-punctuation": "true"}
CASES = {
    "original": {},
    "paragraph-margin": {"generic-gap-percent": 125},
    "tabs": {"tab-width": 12},
    "writing-area": {"image-spacing-percent": 0, "maximum-writing-width": 480},
    "automatic-edits": {"smart-lists": "false", "smart-punctuation": "false"},
    "block-size": {"raw-size": 21},
    "fonts": {"font-family": "DejaVu Serif", "title-font-family": "DejaVu Sans"},
    "blank-lines": {"before-title-percent": 85, "after-title-percent": 105, "blank-line-percent": 130},
}


def properties(fmt, path):
    """Read each line's font and size, including the empty paragraph marks."""
    if fmt == "html":
        def style(node):
            return dict(part.split(":", 1) for part in node.get("style").split(";") if part)
        body = ET.parse(path).find("body")
        for node in body:
            css = style(node)
            face = css.get("font-family", style(body)["font-family"]).split(",")[0].strip("'")
            yield face, float(css["font-size"].removesuffix("pt")) if "font-size" in css else None
        return
    with zipfile.ZipFile(path) as book:
        root = ET.fromstring(book.read("word/document.xml" if fmt == "docx" else "content.xml"))
    if fmt == "docx":
        for paragraph in root.findall(".//{*}body/{*}p"):
            run = paragraph.find("./{*}r/{*}rPr")
            if run is None:
                run = paragraph.find("./{*}pPr/{*}rPr")
            fonts = run.find("{*}rFonts")
            yield (attribute(fonts, "ascii") if fonts is not None else "",
                   float(attribute(run.find("{*}sz"), "val")) / 2)
        return
    faces = {attribute(e, "name"): attribute(e, "font-family") for e in root.findall(".//{*}font-face")}
    styles = {attribute(e, "name"): e.find("{*}text-properties") for e in root.findall(".//{*}style")}
    for paragraph in root.find(".//{*}body/{*}text"):
        if local(paragraph.tag) not in ("p", "h"):
            continue
        span = paragraph.find("{*}span")
        style = styles[attribute(span if span is not None else paragraph, "style-name")]
        yield faces[attribute(style, "font-name")], float(attribute(style, "font-size").removesuffix("pt"))


def check_pdf(path, settings):
    xml = subprocess.check_output(["pdftohtml", "-xml", "-stdout", "-i", "-zoom", "1", path], timeout=15)
    root = ET.fromstring(xml)
    fonts = {e.get("id"): e for e in root.iter("fontspec")}
    words = {"".join(e.itertext()): e for e in root.iter("text")}
    for word, option in (("Header", "title-font-family"), ("Body", "font-family"), ("Clock", "raw-family")):
        font = fonts[words[word].get("font")]
        assert settings[option].replace(" ", "") in font.get("family").replace(" ", ""), (path, word)
    assert int(fonts[words["Clock"].get("font")].get("size")) == settings["raw-size"], path
    # Short words let us measure each gap without interference from wrapping.
    def gap(above, below):
        return int(words[below].get("top")) - int(words[above].get("top")) - int(words[above].get("height"))
    return [gap("Intro", "Header"), gap("Header", "Body"), gap("Body", "End")]


def contents(fmt, path):
    # Compare visible results, ignoring creation times and archive metadata.
    if fmt in ("odt", "docx"):
        with zipfile.ZipFile(path) as book:
            return {name: book.read(name) for name in book.namelist()}
    if fmt == "pdf":
        return subprocess.check_output(["pdftoppm", "-r", "96", path], timeout=15)
    return path.read_bytes()


def check_copies(binary, work):
    from area_sessions import JPEG
    source = work / "Harbor.pretty.txt"
    source.write_text(SOURCE, encoding="utf-8")
    (work / "Pier.jpg").write_bytes(JPEG)
    observed = work / "observed.txt"
    env = dict(os.environ, XDG_CONFIG_HOME=str(work / "config"), XDG_DATA_HOME=str(work / "data"))
    baseline = {}
    for case, changes in CASES.items():
        folder = work / case
        folder.mkdir()
        settings = {**BASE, **changes}
        ini = folder / "writer.ini"
        ini.write_text("[editor]\n" + "".join(f"{key}={value}\n" for key, value in settings.items()), encoding="utf-8")
        for fmt, menu in FORMATS.items():
            if fmt == "rtf":
                continue
            path = folder / ("Fixed.txt" if fmt == "fixed" else "Harbor." + fmt)
            subprocess.run([binary, "export-settings", source, menu, path, observed, ini],
                           check=True, timeout=25, env=env)
            assert observed.read_bytes() == source.read_bytes() == SOURCE.encode("utf-8"), path
            if fmt == "pdf":
                gaps = check_pdf(path, settings)
                if case == "original":
                    original_gaps = gaps
                    assert 0 < gaps[0] < gaps[1] < gaps[2], gaps
                elif case == "blank-lines":
                    assert all(9 <= new - old <= 15 for old, new in zip(original_gaps, gaps)), gaps
            elif fmt in ("docx", "odt", "html"):
                lines = list(properties(fmt, path))
                assert lines[2][0] == settings["title-font-family"], (path, lines)
                assert lines[4] == (settings["font-family"], 20), (path, lines)
                size = None if fmt == "html" else settings["raw-size"]
                assert lines[7] == (settings["raw-family"], size), (path, lines)
                heights = [settings[k] * settings["font-size"] / 100 for k in ("before-title-percent", "after-title-percent", "blank-line-percent")]
                assert [lines[i][1] for i in (1, 3, 5)] == heights, (path, lines)
            current = contents(fmt, path)
            if case == "original":
                baseline[fmt] = current
            elif (case not in ("fonts", "block-size", "blank-lines") or fmt in ("md", "fixed", "txt")
                  or (fmt == "html" and case == "block-size")):
                assert current == baseline[fmt], (case, "unexpected change", path)
            else:
                assert current != baseline[fmt], (case, "missing change", path)
        print(f"Checked all seven exports with {case} settings.", flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("binary", type=Path)
    parser.add_argument("evidence", type=Path)
    args = parser.parse_args()
    args.evidence.mkdir(exist_ok=True, parents=True)
    results = Path(tempfile.mkdtemp(prefix="settings-", dir=args.evidence.resolve()))
    print(f"Test copies are in {results}", flush=True)
    check_copies(args.binary.resolve(), results)


if __name__ == "__main__":
    main()
