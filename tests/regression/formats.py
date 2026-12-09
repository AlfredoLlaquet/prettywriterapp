"""Known external documents in, independently interpreted file contents out."""
import argparse
from html.parser import HTMLParser
import os
from pathlib import Path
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


def main():
    parser=argparse.ArgumentParser(description=__doc__);parser.add_argument("binary",type=Path);parser.add_argument("evidence",type=Path)
    args=parser.parse_args(); binary=args.binary.resolve(); out=args.evidence.resolve();out.mkdir(parents=True,exist_ok=True)
    failed=[]
    with tempfile.TemporaryDirectory() as temp:
        home=Path(temp); env=dict(os.environ,XDG_CONFIG_HOME=str(home/"cfg"),XDG_DATA_HOME=str(home/"data"))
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
