"""Read the 40 HTML, Markdown and text exports in the shared manuscript results.

Use Playwright's Firefox offline. The browser must load the local pictures and
jump to the requested heading. Run this while the test folders are still in
place because HTML can name a picture by its full path on this computer.
"""
import argparse
from collections import Counter
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import tempfile
from urllib.parse import unquote, urlsplit

from playwright.sync_api import sync_playwright

from manuscript_copies import digest, normalize, reference
from markdown import MARKDOWN, ORIGINALS, READERS, check_manuscript, pixels, rendered, words

LINK = re.compile(r"◖([^◗]+)◗ \((.*)\)")
IMAGE = re.compile(r"● (.+?) ○")
ITEM = re.compile(r"^(?:[*•-]|\(\d+\)|\d+\.) ")
CELL = re.compile("[│┃║]")


def blocks(text):
    """Identify the blocks as written in these ten examples, including blank lines."""
    lines = iter(text.split("\n"))
    for line in lines:
        if line.startswith(("┌", "┏", "╔")):
            grid = [line]
            for row in lines:
                grid.append(row)
                if row.startswith(("└", "┗", "╚")):
                    break
            assert all(len(row) == 100 for row in grid)
            yield "table", "\n".join(grid)
        elif line == " ━" * 50:
            cue = []
            for row in lines:
                if row == " ═" * 50:
                    break
                cue.append(row)
            assert len(cue) == 5
            yield "pre", "\n".join(cue)
        elif line == "─" * 100:
            yield "hr", line
        elif line.startswith(("━ ", "─ ")):
            yield "h" + str(max(1, line.count("─ "))), line
        else:
            yield "p", line


def readable(line):
    """Only remove complete pairs of markers used by the example manuscripts."""
    if IMAGE.fullmatch(line) or line == "─" * 100:
        return ""
    if link := LINK.fullmatch(line):
        return link[1]
    if line.startswith(("━ ", "─ ")):
        return re.sub("^(?:[━─] )+", "", line).removesuffix(" ─").removesuffix(" ━")
    if (line.startswith("◂") and line.endswith("▸")) or (line.startswith("◃") and line.endswith("▹")):
        return line[1:-1]
    return line


def check_blocks(location, expected, actual):
    for number, (want, got) in enumerate(zip(expected, actual, strict=True), 1):
        assert got == want, (location, "Block", number, "expected", want, "read", got)


def markdown(source, path, original):
    # Markdown readers combine blank paragraphs. Check the actual spaces and
    # empty lines in the copy before inspecting the rendered paragraphs.
    parts = path.read_text(encoding="utf-8").removesuffix("\n").split("\n\n")
    assert [not part for part in parts] == [not line for _, line in original], path
    expected = [("pre", line) if tag in ("table", "pre") else (tag, readable(line))
                for tag, line in original if line]
    evidence = {}
    for reader in READERS:
        body = rendered(path, reader)
        evidence[reader] = check_manuscript(source, path, body)
        assert normalize(words(body)) == reference(source), (path, reader)
        check_blocks((path, reader), expected,
                     [(node.tag, words(node).removesuffix("\n")) for node in body])
    return evidence


def reimport(binary, source, copy, folder):
    """Open the same Markdown copy in Pretty Writer and read the imported text."""
    folder.mkdir(exist_ok=True)
    observed = folder / source.name
    before = digest(copy)
    with tempfile.TemporaryDirectory() as work:
        # A separate tab keeps startup backups away from the test inputs.
        first = Path(work) / "First.pretty.txt"
        first.write_text("First manuscript", encoding="utf-8")
        env = dict(os.environ, XDG_DATA_HOME=work, XDG_CONFIG_HOME=work)
        if not env.get("DISPLAY"):
            env.setdefault("QT_QPA_PLATFORM", "offscreen")
        subprocess.run([binary, "import", first, MARKDOWN, copy, observed],
                       check=True, timeout=30, cwd=work, env=env)
    assert digest(copy) == before, copy
    # Markdown readers combine blank paragraphs. The external readers also
    # check their spacing in the raw Markdown. Compare every nonempty line,
    # including all markers, grid padding and the now absolute picture names.
    expected = IMAGE.sub(lambda m: f"● {source.parent / m[1]} ○", source.read_text(encoding="utf-8"))
    got = observed.read_text(encoding="utf-8")
    check_blocks(copy, [line for line in expected.split("\n") if line], [line for line in got.split("\n") if line])
    return digest(observed)


def html(page, source, path, original, screenshots):
    page.goto(path.as_uri())
    page.screenshot(path=screenshots / (path.stem + ".png"), full_page=True)
    data = page.evaluate("""() => {
        const all = (selector, read) => Array.from(document.querySelectorAll(selector), read)
        return {
            text: document.body.innerText,
            blocks: all('body > *', e => [e.localName, e.localName === 'table' ? '' : e.textContent]),
            bold: all('strong', e => [e.innerText, +getComputedStyle(e).fontWeight >= 700]),
            italic: all('em', e => [e.innerText, getComputedStyle(e).fontStyle === 'italic']),
            links: all('a[href]', e => [e.innerText, e.getAttribute('href')]),
            pictures: all('img', e => [e.currentSrc, e.naturalWidth, e.naturalHeight, e.width, e.height]),
            cells: all('tr', row => Array.from(row.cells, cell => cell.innerText)),
            widths: all('tr:first-child td', e => e.getBoundingClientRect().width),
            dividers: all('hr', e => parseFloat(getComputedStyle(e).borderTopWidth))
        }
    }""")
    text = source.read_text(encoding="utf-8")
    assert normalize(data.pop("text")) == reference(source), path
    expected = [(tag, "" if tag == "table" else line if tag == "pre" else readable(line))
                for tag, line in original]
    check_blocks(path, expected, [tuple(pair) for pair in data.pop("blocks")])
    assert data["bold"] == [[label, True] for label in re.findall("◂([^▸]+)▸", text)], path
    assert data["italic"] == [[label, True] for label in re.findall("◃([^▹]+)▹", text)], path
    assert data["dividers"] == [1], path

    grid, = [line for tag, line in original if tag == "table"]
    rows = [CELL.split(line)[1:-1] for line in grid.splitlines() if CELL.match(line)]
    assert data["cells"] == [[readable(cell.removeprefix(" ").rstrip(" ")) for cell in row] for row in rows], path
    total = sum(data["widths"])
    for width, cell in zip(data["widths"], rows[0], strict=True):
        expected_width = total * len(cell) / sum(map(len, rows[0]))
        assert abs(width / expected_width - 1) <= .01, (path, width, expected_width)

    checks = []
    for image, name in zip(data["pictures"], IMAGE.findall(text), strict=True):
        address, w, h, shown_w, shown_h = image
        url = urlsplit(address)
        target = Path(unquote(url.path))
        assert url.scheme == "file" and not url.netloc and target == source.parent / name, image
        size, rgba = pixels(ORIGINALS / source.parent.name / name)
        assert size == (w, h) and (size, rgba) == pixels(target), image
        assert shown_w and shown_h and abs(shown_w / shown_h * h / w - 1) <= .01, image
        checks.append(dict(address=address, pixels=size, shown=[shown_w, shown_h],
                           rgba_sha256=hashlib.sha256(rgba).hexdigest()))
    data["pictures"] = checks
    website, back = LINK.findall(text)
    first, second = data["links"]
    assert tuple(first) == website and second[0] == back[0] and second[1].startswith("#PW_"), path
    page.locator("a[href^='#']").click()
    target = page.locator("h1.main-title:has(:target)")
    target.wait_for(state="visible")
    data["return_title"] = target.inner_text()
    assert back[1] == f'#main"{data["return_title"]}"' and -1 <= target.bounding_box()["y"] < 100, path
    return data


def wrap(text, columns):
    # The ten examples use only single-column characters. Keep whole words
    # where possible, splitting a long address only when it cannot fit alone.
    text = re.sub(r"\. (?! )", ".  ", text)
    while len(text) > columns:
        space = text.rfind(" ", 0, columns + 1)
        end = space if space > 0 else columns
        yield text[:end].rstrip()
        text = text[end:].lstrip()
    yield text


def check_text(source, path, original, columns):
    lines = []
    for tag, line in original:
        if tag in ("table", "pre"):
            lines.append(line)
            continue
        plain = IMAGE.sub(r"[\1]", LINK.sub(r"\1 (\2)", line))
        lines.extend(wrap(plain, columns) if columns else [plain])
    expected = "\n".join(lines).encode("utf-8")
    actual = path.read_bytes()
    if actual != expected:
        check_blocks(path, expected.split(b"\n"), actual.split(b"\n"))
    # Remove just the added addresses, including line breaks inside a long URL.
    text = source.read_text(encoding="utf-8")
    content = normalize(actual.decode("utf-8"))
    for address in [f"[{name}]" for name in IMAGE.findall(text)] + [f"({a})" for _, a in LINK.findall(text)]:
        content = content.replace(normalize(address), "", 1)
    assert content == reference(source), path
    return dict(columns=columns, bytes=len(actual), sha256=hashlib.sha256(actual).hexdigest())


def inspect(root, page, binary):
    screenshots = root / "firefox"
    screenshots.mkdir(exist_ok=True)
    totals = Counter()
    evidence = {}
    for source in sorted((root / "manuscripts").glob("*/*.pretty.txt")):
        name = source.parent.name
        base = root / "copies" / name
        text = source.read_text(encoding="utf-8")
        original = list(blocks(text))
        results = {"html": html(page, source, base.with_suffix(".html"), original, screenshots),
                   "md": markdown(source, base.with_suffix(".md"), original),
                   "plain": check_text(source, base.with_suffix(".txt"), original, None)}
        if binary:
            results["import_sha256"] = reimport(binary, source, base.with_suffix(".md"), root / "markdown-imports")
        for width in (24, 42, 80, 110):
            folder = base.parent if width == 80 else root / "columns" / str(width)
            results[str(width)] = check_text(source, folder / (name + ".fixed.txt"), original, width)
        tags = Counter(tag for tag, _ in original)
        totals.update(characters=len(reference(source)), titles=sum(tags[f"h{n}"] for n in range(1, 6)),
                      items=sum(bool(ITEM.match(line)) for _, line in original),
                      bold=text.count("◂"), italic=text.count("◃"), links=text.count("◖"), pictures=text.count("●"),
                      tables=tags["table"], dividers=tags["hr"])
        evidence[name] = results
        print(f"Checked HTML, Markdown and both text formats for {name}.", flush=True)
    assert len(evidence) == 10 and totals == dict(characters=58415, titles=113, items=60, bold=50, italic=10,
                                                   links=20, pictures=20, tables=10, dividers=10), totals
    record = dict(firefox=page.context.browser.version, totals=totals, manuscripts=evidence)
    (root / "web-copies.json").write_text(json.dumps(record, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
    print("Verified 40 copies and 30 additional fixed-width exports at 24, 42 and 110 columns.")
    if binary:
        print("Pretty Writer reimported every nonempty line of all ten Markdown copies.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("results", type=Path)
    parser.add_argument("--binary", type=Path, help="Path to test-formats-regression to check Markdown import.")
    args = parser.parse_args()
    with sync_playwright() as playwright:
        firefox = playwright.firefox.launch()
        page = firefox.new_page(offline=True, viewport={"width": 1440, "height": 900})
        inspect(args.results.resolve(), page, args.binary.resolve() if args.binary else None)
        firefox.close()
