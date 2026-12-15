"""Known external documents in, independently interpreted file contents out."""
import argparse
import hashlib
from html.parser import HTMLParser
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
from xml.etree import ElementTree as ET
import zipfile

TABLE = "┌──────┐\n│ Seed │\n└──────┘"
ADDRESS = "https://example.org/tide"
SOURCE = f"Harbor ◂bold▸ and ◃italic▹. Read ◖notes◗ ({ADDRESS}).\n{TABLE}\n\n"
FORMATS = {"txt":"Plain text (*.txt)", "fixed":"Fixed-width text (*.txt)", "pdf":"PDF document (*.pdf)",
           "html":"HTML document (*.html *.htm)", "md":"Markdown (*.md *.markdown)",
           "docx":"Word document (*.docx)", "odt":"OpenDocument text (*.odt)", "rtf":"Rich Text Format (*.rtf)"}


def local(tag): return tag.rsplit("}",1)[-1]


def pdf_bytes(text):
    objects=[b"<</Type/Catalog/Pages 2 0 R>>",b"<</Type/Pages/Count 1/Kids[3 0 R]>>",
             b"<</Type/Page/Parent 2 0 R/MediaBox[0 0 300 300]/Resources<</Font<</F1 4 0 R>>>>/Contents 5 0 R>>",
             b"<</Type/Font/Subtype/Type1/BaseFont/Helvetica>>"]
    contents=f"BT /F1 14 Tf 40 220 Td ({text}) Tj ET".encode()
    objects.append(b"<</Length "+str(len(contents)).encode()+b">>\nstream\n"+contents+b"\nendstream")
    data=b"%PDF-1.4\n"; offsets=[0]
    for i, obj in enumerate(objects,1):
        offsets.append(len(data));data+=f"{i} 0 obj\n".encode()+obj+b"\nendobj\n"
    xref=len(data); data+=f"xref\n0 {len(offsets)}\n0000000000 65535 f \n".encode()
    for offset in offsets[1:]: data+=f"{offset:010d} 00000 n \n".encode()
    return data+f"trailer <</Size {len(offsets)}/Root 1 0 R>>\nstartxref\n{xref}\n%%EOF".encode()


class HTML(HTMLParser):
    def __init__(self):
        super().__init__();self.tags=[];self.words=[]
    def handle_starttag(self,tag,attributes): self.tags.append((tag,dict(attributes)))
    def handle_data(self,data): self.words.append(data)


def check_export(fmt, path):
    if fmt in ("txt","fixed"):
        # Writing View exports the link as its label followed by the address.
        # Fixed-column export uses two spaces after a sentence.
        text=SOURCE.replace("◖notes◗","notes")
        if fmt=="fixed": text=text.replace(". Read", ".  Read")
        assert path.read_bytes()==text.encode()
    elif fmt=="pdf":
        text=subprocess.check_output(["pdftotext","-layout",str(path),"-"],text=True)
        for word in ("Harbor","bold","italic","notes","Seed"): assert word in text,word
    elif fmt=="md":
        text=path.read_text()
        assert "bold" in text and "italic" in text and TABLE in text and ADDRESS in text
        assert "**bold**" in text and ("*italic*" in text or "_italic_" in text)
    elif fmt=="html":
        doc=HTML();doc.feed(path.read_text()); text=" ".join(doc.words)
        assert all(w in text for w in ("Harbor","bold","italic","notes","Seed"))
        tags=[a for a,_ in doc.tags]
        assert "table" in tags and "td" in tags
        assert any(tag=="a" and attrs.get("href")==ADDRESS for tag,attrs in doc.tags)
        assert "strong" in tags or "b" in tags
        assert "em" in tags or "i" in tags
    else:
        word=fmt=="docx"
        with zipfile.ZipFile(path) as book:
            doc=ET.fromstring(book.read("word/document.xml" if word else "content.xml"))
            nodes=list(doc.iter()); tags=[local(e.tag) for e in nodes]
            assert all(w in " ".join(doc.itertext()) for w in ("Harbor","bold","italic","notes","Seed"))
            assert ("tbl" if word else "table") in tags and ("tc" if word else "table-cell") in tags
            if word:
                assert "b" in tags and "i" in tags and "hyperlink" in tags
                rel=ET.fromstring(book.read("word/_rels/document.xml.rels"))
                assert ADDRESS in [r.get("Target") for r in rel]
            else:
                assert any(local(k)=="href" and v==ADDRESS for e in nodes for k,v in e.attrib.items())
                assert {v for e in nodes for k,v in e.attrib.items() if local(k) in ("font-weight","font-style")} >= {"bold","italic"}


def fixture(fmt,path):
    expected="Café"
    if fmt in ("txt","fixed"): path.write_text(expected)
    elif fmt=="html": path.write_text("<html><meta charset='UTF-8'><body><p>Café <b>bold</b></p></body></html>");expected+=" ◂bold▸"
    elif fmt=="md": path.write_text("Café **bold**");expected+=" ◂bold▸"
    elif fmt=="rtf": path.write_bytes(br"{\rtf1\ansi Caf\'e9 {\b bold}}");expected+=" ◂bold▸"
    elif fmt=="pdf": expected="Tide";path.write_bytes(pdf_bytes(expected))
    else:
        word=fmt=="docx"
        part='word/document.xml' if word else 'content.xml'
        xml=('<w:document xmlns:w="http://schemas.openxmlformats.org/wordprocessingml/2006/main"><w:body><w:p><w:r><w:t>Café</w:t></w:r></w:p></w:body></w:document>'
             if word else '<office:document-content xmlns:office="urn:oasis:names:tc:opendocument:xmlns:office:1.0" xmlns:text="urn:oasis:names:tc:opendocument:xmlns:text:1.0"><office:body><office:text><text:p>Café</text:p></office:text></office:body></office:document-content>')
        with zipfile.ZipFile(path,'w') as archive: archive.writestr(part,xml)
    return expected


TITLE_SOURCE = """━ Topaz ━
─ Quartz ─
─ ─ Ruby
─ ─ ─ Agate
─ ─ ─ ─ ◃Beryl▹
─ ─ ─ ─ ─ Jasper
Granite
● (50%,>,~) CrumbWriter.jpg ○ Ship"""
TITLE_WORDS = ("Topaz", "Quartz", "Ruby", "Agate", "Beryl", "Jasper")
BODY_WORDS = ("Granite", "Ship")


def attribute(element, name):
    return next((value for key, value in element.attrib.items() if local(key)==name), "")


def read_title_fonts(fmt, path):
    """Map actual exported words to families, independent of the Qt document."""
    families = {}
    if fmt == "pdf":
        result = subprocess.check_output(["pdftohtml", "-xml", "-stdout", "-i", path], timeout=15)
        root = ET.fromstring(result)
        faces = {node.get("id"):node.get("family") for node in root.iter("fontspec")}
        for node in root.iter("text"):
            text = "".join(node.itertext()).strip()
            if text: families[text] = faces[node.get("font")]
    elif fmt == "html":
        result = path.read_bytes()
        root = ET.fromstring(result)
        body = next(node for node in root.iter() if local(node.tag)=="body")
        def family(element):
            for prop in element.get("style", "").split(";"):
                if prop.strip().startswith("font-family:"):
                    return prop.split(":", 1)[1].strip().strip("'")
        for node in body.iter():
            tag = local(node.tag)
            if tag not in ("p","h1","h2","h3","h4","h5","h6"): continue
            text = "".join(node.itertext()).strip()
            if text: families[text] = family(node) or family(body)
    else:
        with zipfile.ZipFile(path) as archive:
            result = archive.read("word/document.xml" if fmt=="docx" else "content.xml")
        root = ET.fromstring(result)
        if fmt=="docx":
            for run in root.iter():
                if local(run.tag)!="r": continue
                text = "".join(e.text or "" for e in run.iter() if local(e.tag)=="t").strip()
                if not text: continue
                fonts = next(e for e in run.iter() if local(e.tag)=="rFonts")
                assert attribute(fonts,"ascii")==attribute(fonts,"hAnsi")
                families[text] = attribute(fonts,"ascii")
        else:
            faces = {attribute(e,"name"):attribute(e,"font-family") for e in root.iter()
                     if local(e.tag)=="font-face"}
            styles = {attribute(e,"name"):attribute(t,"font-name") for e in root.iter()
                      if local(e.tag)=="style" for t in e if local(t.tag)=="text-properties"}
            for run in root.iter():
                if local(run.tag) not in ("p","span","h"): continue
                text = "".join(run.itertext()).strip()
                if not text: continue
                family=faces[styles[attribute(run,"style-name")]]
                assert text not in families or families[text]==family
                families[text]=family
    for word in TITLE_WORDS+BODY_WORDS:
        face = families.get(word, "").replace(" ", "")
        assert ("DejaVuSerif" if word in TITLE_WORDS else "DejaVuSans") in face, (word, families)
    assert not any("Manuscript" in word or "~End~" in word for word in families)
    return result


def title_exports(binary, out, home, env, failed):
    import area_sessions
    for fmt in ("docx","odt","html","pdf"):
        reference = None
        for view in ("writing","pretty-text"):
            for spacing in (0,25):
                case=f"titles-{fmt}-{view}-{spacing}"
                try:
                    directory=out/case
                    directory.mkdir(exist_ok=True)
                    manuscript=home/"Harbor.pretty.txt"
                    manuscript.write_text(TITLE_SOURCE)
                    (home/"CrumbWriter.jpg").write_bytes(area_sessions.JPEG)
                    destination=home/case
                    destination.mkdir()
                    export=destination/f"Harbor.{fmt}"
                    observed=directory/"observed.pretty.txt"
                    with (directory/"process.log").open("w") as log:
                        subprocess.run([binary,"export",manuscript,FORMATS[fmt],export,observed,view,str(spacing)],
                                       check=True,timeout=25,env=env,stdout=log,stderr=subprocess.STDOUT)
                    assert observed.read_bytes()==manuscript.read_bytes()==TITLE_SOURCE.encode()
                    sample=directory/export.name
                    sample.write_bytes(export.read_bytes())
                    result=read_title_fonts(fmt,sample)
                    if reference is None: reference=result
                    else: assert reference==result, "The active view or spacing changed the exported document."
                    print(case,"passed",flush=True)
                except (AssertionError, OSError, ValueError, KeyError, StopIteration, ET.ParseError,
                        subprocess.SubprocessError) as error:
                    failed.append(case)
                    print(case, repr(error), file=sys.stderr)


def test_export_names(binary, work, env):
    """Replace the entire suggestion and read the actual file left on disk."""
    work.mkdir()
    manuscript = work / "Original.pretty.txt"
    manuscript.write_text(SOURCE, encoding="utf-8")
    for fmt, filter_name in FORMATS.items():
        if fmt == "rtf":
            continue
        extension = "txt" if fmt == "fixed" else fmt
        names = [("Plan", "Plan." + extension), ("Plan.v2", "Plan.v2." + extension)]
        if fmt in ("html", "md"):
            alternative = "Chapter.htm" if fmt == "html" else "Chapter.markdown"
            names.append((alternative, alternative))
        for entered, expected in names:
            folder = work / fmt / entered
            folder.mkdir(parents=True)
            result = folder / expected
            observed = work / "observed.pretty.txt"
            subprocess.run([binary, "export-untitled", manuscript, filter_name, folder / entered,
                            observed, result], check=True, timeout=25, env=env)
            assert list(folder.iterdir()) == [result], (entered, list(folder.iterdir()))
            assert observed.read_bytes() == manuscript.read_bytes() == SOURCE.encode()
            check_export(fmt, result)
            print(f"Untitled manuscript exported as {fmt} to {result.name}", flush=True)


def test_illustrated_transfer(binary, work, env):
    """Receive only a Word document. Save in another folder and reopen for each export."""
    import area_sessions

    sent, received, saved = (work / name for name in ("Sender", "Receiver", "New folder"))
    for folder in (sent, received, saved):
        folder.mkdir(parents=True)
    original = sent / "Market.pretty.txt"
    text = "Harbor market\n● (50%,>,~) display.jpg ○\n" + TABLE
    original.write_text(text, encoding="utf-8")
    (sent / "display.jpg").write_bytes(area_sessions.JPEG)
    word = sent / "Market.docx"
    observed = work / "observed.pretty.txt"

    def run(operation, manuscript, fmt, selection, *extra):
        subprocess.run([binary, operation, manuscript, FORMATS[fmt], selection, observed, *extra],
                       check=True, timeout=25, env=env)
        return observed.read_text(encoding="utf-8")

    assert run("export", original, "docx", word) == text
    with zipfile.ZipFile(word) as book:
        image = book.read(next(n for n in book.namelist() if n.startswith("word/media/")))
    incoming = received / word.name
    shutil.copyfile(word, incoming)
    renamed = saved / "Harbor.v2"
    saved_file = saved / "Harbor.v2.pretty.txt"
    imported = run("import-save", original, "docx", incoming, renamed)
    picture = received / "Market.images" / (hashlib.sha256(image).hexdigest() + ".png")
    assert picture.read_bytes() == image
    assert imported == text.replace("display.jpg", str(picture)), imported
    assert saved_file.read_text(encoding="utf-8").rstrip("\n") == imported
    assert not renamed.exists()
    for fmt in ("pdf", "odt"):
        copy = saved / ("Harbor." + fmt)
        assert run("export", saved_file, fmt, copy).rstrip("\n") == imported
        if fmt == "pdf":
            words = subprocess.check_output(["pdftotext", "-layout", copy, "-"], text=True)
            assert "Harbor market" in words and "Seed" in words
            # The source JPEG is solid pink. Check visible pixels on the page too.
            page = subprocess.check_output(["pdftoppm", "-singlefile", "-scale-to", "600", copy])
            pixels = page.split(b"\n", 3)[-1]
            assert sum(r > 210 and g < 45 and 105 < b < 165
                       for r, g, b in zip(pixels[::3], pixels[1::3], pixels[2::3])) > 500
        else:
            with zipfile.ZipFile(copy) as book:
                root = ET.fromstring(book.read("content.xml"))
                # OpenDocument can encode a space as a separate text:s element.
                for space in (e for e in root.iter() if local(e.tag) == "s"):
                    space.text = " " * int(attribute(space, "c") or 1)
                assert "Harbor market" in "".join(root.itertext())
                cells = [e for e in root.iter() if local(e.tag) == "table-cell"]
                assert ["".join(c.itertext()) for c in cells] == ["Seed"]
                link = next(attribute(e, "href") for e in root.iter() if local(e.tag) == "image")
                assert book.read(link) == image
    assert incoming.read_bytes() == word.read_bytes() and picture.read_bytes() == image
    # A same-named picture beside the Markdown copy must never take over.
    folder = work / "Copies"
    folder.mkdir()
    neighbor = folder / picture.name
    # Use a bundled picture so the standard CTest suite needs no image library.
    original_neighbor = (Path(__file__).resolve().parents[2] / "data/prettywriter-mascot.png").read_bytes()
    assert original_neighbor != image
    neighbor.write_bytes(original_neighbor)
    markdown = folder / "Market.markdown"
    assert run("export", saved_file, "md", markdown).rstrip("\n") == imported
    address = "../Receiver/Market.images/" + picture.name
    assert f"![image]({address})" in markdown.read_text(encoding="utf-8")
    assert (folder / address).read_bytes() == image
    assert str(picture) in run("import", saved_file, "md", markdown)
    assert neighbor.read_bytes() == original_neighbor and picture.read_bytes() == image
    print("Word import, Save As, reopening, PDF, OpenDocument and Markdown passed.", flush=True)
    return markdown, picture


def test_markdown_warnings(binary, work, env):
    """Keep the text and report broken references without blocking the writer."""
    work.mkdir()
    source = work / "Book.pretty.txt"
    text = '◖Read the notes◗ (#tit2"Notes")'
    for label, extra in (("one", ""), ("several", "\n● Absent.png ○\n● Other.png ○")):
        source.write_text(text + extra, encoding="utf-8")
        observed = work / "observed.pretty.txt"
        markdown = work / (label + ".md")
        message = subprocess.check_output([binary, "export-notices", source, FORMATS["md"], markdown, observed],
                                          timeout=25, env=env, encoding="utf-8")
        assert "Notes" in message and markdown.name in message, message
        if extra:
            assert "Absent.png" in message and "Other.png" in message, message
        first = markdown.read_text(encoding="utf-8").splitlines()[0]
        assert first == "Read the notes", first
        assert observed.read_bytes() == source.read_bytes() == (text + extra).encode("utf-8")
    print("The writer sees missing Markdown destinations and pictures after export.", flush=True)


def main():
    parser=argparse.ArgumentParser(description=__doc__);parser.add_argument("binary",type=Path);parser.add_argument("evidence",type=Path)
    args=parser.parse_args(); binary=args.binary.resolve(); out=args.evidence.resolve();out.mkdir(parents=True,exist_ok=True)
    failed=[]
    with tempfile.TemporaryDirectory() as temp:
        home=Path(temp); env=dict(os.environ,XDG_CONFIG_HOME=str(home/"cfg"),XDG_DATA_HOME=str(home/"data"))
        for test in (test_export_names, test_illustrated_transfer, test_markdown_warnings):
            try:
                test(binary, home / test.__name__, env)
            except (AssertionError, OSError, StopIteration, KeyError, ET.ParseError,
                    subprocess.SubprocessError, zipfile.BadZipFile) as error:
                failed.append(test.__name__)
                print(test.__name__, repr(error), file=sys.stderr)
        title_exports(binary,out,home,env,failed)
        for fmt,fil in FORMATS.items():
            for operation in ("import", "export"):
                if operation=="export" and fmt=="rtf": continue
                case=f"{operation}-{fmt}"
                try:
                    folder=out/case;folder.mkdir(exist_ok=True)
                    extension="txt" if fmt=="fixed" else fmt
                    work=home/case;work.mkdir()
                    manuscript=work/"Cèlia.pretty.txt";manuscript.write_text(SOURCE)
                    chosen=work/f"Tide – Cèlia.{extension}"; observed=folder/"observed.pretty.txt"
                    expected=fixture(fmt,chosen) if operation=="import" else SOURCE
                    with (folder/"process.log").open("w") as log:
                        subprocess.run([binary,operation,manuscript,fil,chosen,observed],check=True,timeout=25,env=env,stdout=log,stderr=subprocess.STDOUT)
                    assert observed.read_text().rstrip("\n")==expected.rstrip("\n"), repr(observed.read_text())
                    if operation=="export":
                        sample=folder/chosen.name; sample.write_bytes(chosen.read_bytes());check_export(fmt,sample)
                    assert manuscript.read_bytes()==SOURCE.encode()
                    print(case,"passed",flush=True)
                except (AssertionError,OSError,ValueError,subprocess.SubprocessError) as error:
                    failed.append(case);print(case,repr(error),file=sys.stderr)
    return int(bool(failed))


if __name__=="__main__": sys.exit(main())
