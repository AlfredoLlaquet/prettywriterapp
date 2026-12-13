"""Independent physical lines and editing results for the Pretty Text v2 amendment."""
import json
import os
from pathlib import Path
import random
import subprocess

PLAIN = " ━" * 50
CPP = " ━[C++] " + " ━" * 46
JS = " ━[JavaScript]" + " ━" * 43
CLOSE = " ═" * 50
CONFIG = "[editor]\nlive-save=false\nreopen-last=false\nauto-blank-after-paragraph=true\nauto-blank-after-list-item=true\ntab-width=4\n"
CLEAN = "Remove Extra and Trailing Spaces"
TABS = "Expand Tabs to Spaces"


def witnesses(driver):
    """Each last step identifies a symptom on the Project 2 handoff."""
    step, state = driver.step, driver.state
    for name, source, offset, wanted in (
            ("amended-opening", CPP+"\n1. Apples\n"+CLOSE, 102, "Fixed-width block · C++"),
            ("counted-single-opening", "@block-lines=2\n"+JS+"\n"+PLAIN+"\n1. Apples\n"+CLOSE, 220,
             "Fixed-width block · JavaScript"),
            ("legacy-opening", "━[C++]"+" ━"*47+"\n1. Apples\n"+CLOSE, 102, "")):
        yield name, source, [step("position", offset, dict(state(source, offset, dirty=False), blockStatus=wanted))], CONFIG, "blockStatus"
    for name, source, location in (("ordinary-blank","Apples\n\nPears",7),("whitespace-only","A\n \t \nB",3)):
        changed = source[:location]+"\n"+source[location:]
        yield name,source,[step("position",location,state(source,location,dirty=False)),
                          step("key","Return",state(changed,location+1))],CONFIG,"text"
    for name, title, source, after, lines in (
            ("space-report",CLEAN,"    A   B  \n     "," A B\n",["Replaced repeated spaces with a single space in 2 places.","Removed 7 trailing spaces."]),
            ("tab-report",TABS,"a\tb\nabc\td","a   b\nabc d",["Replaced 2 tabs with 4 spaces in total."])):
        yield name, source,[step("cleanup-report",title,dict(text=after,dirty=True,focus=True),report=lines,
                                 captureReport=name,dismiss="OK")],CONFIG,"The cleanup report did not open."
    source=JS+"\nX\n"+CLOSE
    position=source.index("X")
    after="@block-lines=2\n"+JS+"\n"+CPP+"\nX\n"+CLOSE
    pos=after.index("\nX")+1
    yield "paste-single-opening",source,[step("position",position,state(source,position,dirty=False)),
                  step("paste",CPP+"\n",state(after,pos))],CONFIG,"text"
    line = "A line of literal writing. "*12
    source = "Above\n"+JS+"\n"+line+"\n\nEnd\n"+CLOSE+"\nBelow"
    yield "wrapped-rule",source,[step("inspect-block-rule",2,dict(text=source,focus=True,dirty=False),
                 capture="wrapped-rule")],CONFIG,"The long literal line did not wrap."


def followup_witnesses(driver):
    """These four checks first failed on the integrated Project 3 checkpoint."""
    step, state = driver.step, driver.state
    source = "A\n◂   ▸\nB"
    after = "A\n \n  \nB"
    yield "visibly-blank-paragraph", source, [
        step("position", 4, state(source, 4, dirty=False)),
        step("key", "Return", state(after, 4), capture="split-paragraph")], CONFIG, "text"

    top, bottom = "┌────────┬───────┐", "└────────┴───────┘"
    source = "\n".join(("A", top, "│ ◂   ▸  │ Other │", bottom, "B"))
    after = "\n".join(("A", top, "│        │ Other │", "│        │       │", bottom, "B"))
    initial = source.index("◂") + 2
    yield "visibly-blank-cell", source, [
        step("position", initial, state(source, initial, dirty=False)),
        step("key", "Return", dict(text=after, focus=True, dirty=True, line=3), capture="split-cell")], CONFIG, "text"

    for name, counted in (("replace-counted-lines", True), ("replace-literal-openings", False)):
        start = "@block-lines=3\n" + JS + "\n" + PLAIN if counted else JS
        source = "Before\n" + start + "\nFERRY\nFERRY\n" + CLOSE + "\nAfter"
        replacement = "first\nsecond" if counted else CPP
        expected_body = (PLAIN+"\n" if counted else "") + replacement+"\n"+replacement
        expected = "Before\n@block-lines=" + ("5" if counted else "2") + "\n" + JS + "\n" + expected_body+"\n"+CLOSE+"\nAfter"
        yield name, source, [
            step("key", "Ctrl+H", dict(text=source, dirty=False, focus=False), wait=True),
            step("apply-all", "FERRY", dict(text=expected, dirty=True, focus=True),
                 replacement=replacement, wait=True, capture="applied-replacements")], CONFIG, "text"


def cleanup_scenarios(driver):
    step=driver.step
    link="Read ◖the map◗ (folder/a  b.txt#p\"wet  deck\")."
    protected=JS+"\n  on   deck  \n\tStill.\n"+CLOSE
    source="    A   B  \n     \n"+link+"\n"+protected
    after=" A B\n\n"+link+"\n"+protected
    reports=["Replaced repeated spaces with a single space in 2 places.","Removed 7 trailing spaces."]
    cases=[("cleanup-spaces",CLEAN,source,after,reports,"No extra or trailing spaces to remove."),
        ("cleanup-tabs",TABS,"a\tb\nabc\td\n"+protected,"a   b\nabc d\n"+protected,["Replaced 2 tabs with 4 spaces in total."],"No tabs to expand."),
        ("cleanup-one-place",CLEAN,"A  B","A B",["Replaced repeated spaces with a single space in 1 place."],"No extra or trailing spaces to remove."),
        ("cleanup-one-trailing",CLEAN,"A ","A",["Removed 1 trailing space."],"No extra or trailing spaces to remove."),
        ("cleanup-one-tab",TABS,"abc\tx","abc x",["Replaced 1 tab with 1 space in total."],"No tabs to expand.")]
    for name,title,source,after,summary,none in cases:
        steps=[step("position",0,dict(text=source,anchor=1,position=0,focus=True,dirty=False),anchor=1),
               step("cleanup-report",title,dict(text=after,dirty=True,focus=True),report=summary,captureReport="changed",dismiss="Enter"),
               step("cleanup-report",title,dict(text=after,dirty=True,focus=True),shortcut=True,report=[none],captureReport="unchanged",dismiss="Escape"),
               step("key","Ctrl+Z",dict(text=source,focus=True,undo=False)),
               step("key","Ctrl+Shift+Z",dict(text=after,focus=True)),
               step("menu","File|Save",dict(text=after,focus=True,dirty=False),wait=True),
               step("menu","Window|Close tab",dict(text="Anchor",focus=True),wait=True),
               step("menu","Window|Reopen closed tab",dict(text=after,focus=True,dirty=False),wait=True)]
        yield name,source,steps,after,CONFIG


def literal_session(driver, opening=JS):
    step,state=driver.step,driver.state
    starter="A\n"+opening+"\nFirst\n"+CLOSE+"\nZ"
    position=starter.index("First")
    payload=CPP+"\n"
    first="@block-lines=2\n"+opening+"\n"+payload+"First\n"+CLOSE
    text="A\n"+first+"\nZ"
    nextpos=text.index("First")
    changed=text[:nextpos]+"!"+text[nextpos:]
    config=CONFIG.replace("live-save=false","live-save=true\nsave-delay=1")
    steps=[step("position",position,state(starter,position,dirty=False)),
           step("paste",payload,state(text,nextpos)),
           step("inspect","",dict(text=text,dirty=False,focus=True,position=nextpos,anchor=nextpos),wait=True),
           step("block-copy","",dict(state(text,nextpos,dirty=False),clipboard=payload+"First")),
           step("type","!",state(changed,nextpos+1)),
           step("menu","Window|Close tab",dict(text=changed,dirty=True,confirmationVisible=True)),
           step("confirm","Save and Close",dict(text="Anchor",dirty=False,focus=True),wait=True),
           step("menu","Window|Reopen closed tab",state(changed,nextpos+1,dirty=False),wait=True),
           step("block-copy","",dict(state(changed,nextpos+1,dirty=False),clipboard=payload+"!First")),
           step("key","Ctrl+Shift+F9",dict(state(changed,nextpos+1,dirty=False,readonly=True),prettyText=True)),
           step("key","Ctrl+Shift+F9",state(changed,nextpos+1,dirty=False))]
    return ("counted-live-save" if opening == JS else "counted-live-save-text"),starter,steps,changed,config


def enter_cases(driver):
    step, state = driver.step, driver.state
    for raw in (False, True):
        for paragraph in (False, True):
            for list_spacing in (False, True):
                source = "Before\n1. Apples\nAfter" if raw else "Before\n" + JS + "\n1. Apples\n" + CLOSE + "\nAfter"
                position = source.index("Apples") + len("Apples")
                changed = source[:position] + "\n" + source[position:]
                steps = []
                if raw:
                    steps += [step("menu", "Format|Pretty Text", dict(text=source, dirty=False, readonly=True, focus=True)),
                              step("key", "Return", dict(text=source, dirty=False, readonly=True, focus=True)),
                              step("menu", "Format|Edit Pretty Text", dict(text=source, dirty=False, readonly=False, focus=True))]
                steps += [step("position", position, state(source, position, dirty=False)),
                          step("key", "Return", state(changed, position+1)),
                          step("inspect-numbering-pixels", "", state(changed, position+1), numberVisible=False,
                               capture="empty-literal-line"),
                          step("key", "Ctrl+Z", dict(text=source, focus=True)),
                          step("key", "Ctrl+Shift+Z", dict(text=changed, focus=True)),
                          step("menu", "File|Save", dict(text=changed, dirty=False, focus=True), wait=True),
                          step("menu", "Window|Close tab", dict(text="Anchor", dirty=False, focus=True), wait=True),
                          step("menu", "Window|Reopen closed tab", dict(text=changed, dirty=False, focus=True), wait=True)]
                settings = CONFIG.replace("paragraph=true", "paragraph="+str(paragraph).lower())
                settings = settings.replace("item=true", "item="+str(list_spacing).lower())+"smart-lists=true\n"
                yield f"literal-enter-{'source' if raw else 'block'}-{int(paragraph)}{int(list_spacing)}",source,steps,changed,settings

    # The identical pixel measurement must also detect the proposed number
    # on an ordinary list item when automatic numbering is enabled.
    source = "Before\n1. Apples\nAfter"
    position = source.index("Apples")+len("Apples")
    changed = source[:position]+"\n"+source[position:]
    config = CONFIG.replace("item=true", "item=false")+"smart-lists=true\n"
    steps = [step("position",position,state(source,position,dirty=False)),
             step("key","Return",state(changed,position+1)),
             step("inspect-numbering-pixels","",state(changed,position+1),numberVisible=True,
                  capture="ordinary-list-proposal")]
    yield "ordinary-list-number-control",source,steps,source,config


def generated(driver,seed,count):
    rng=random.Random(seed)
    word="Seed"
    column="Tea"
    def assemble(body,cell):
        return "A\n"+JS+"\n"+body+"\n"+CLOSE+"\n┌──────────┐\n│ "+cell+" "*(9-len(cell))+"│\n└──────────┘\nZ"
    initial=text=assemble(word,column)
    step=driver.step
    steps=[]
    for i in range(count):
        in_table=rng.randrange(2)==0
        original=column if in_table else word
        where=text.index("│ ")+2 if in_table else len("A\n"+JS+"\n")
        offset=rng.randrange(len(original))
        location=where+offset
        dirty=bool(i)
        # Replace one character with one character so the independently specified table frame stays fixed.
        steps.append(step("position",location+1,dict(text=text,position=location+1,anchor=location,focus=True,dirty=dirty),anchor=location))
        replacement=rng.choice(tuple("ferryABC") if in_table else ("◂","\\","b"," ","+"))
        if replacement==original[offset]:replacement="p" if replacement!="p" else "q"
        amended=original[:offset]+replacement+original[offset+1:]
        if in_table:column=amended
        else:word=amended
        previous=text;text=assemble(word,column)
        steps += [step("paste",replacement,dict(text=text,position=location+1,anchor=location+1,dirty=True,focus=True)),
                  step("key","Ctrl+Z",dict(text=previous,focus=True)),
                  step("key","Ctrl+Shift+Z",dict(text=text,focus=True))]
    steps.append(step("menu","File|Save",dict(text=text,dirty=False,focus=True),wait=True))
    return "generated-literal-table",initial,steps,text,CONFIG


def run(driver,binary,out,seed,operations):
    tests=list(enter_cases(driver))+list(cleanup_scenarios(driver))+[literal_session(driver),literal_session(driver,PLAIN),generated(driver,seed,operations)]
    for name,source,steps,conf,_ in (*witnesses(driver), *followup_witnesses(driver)):
        tests.append((name,source,steps,source,conf))
    files=Path(__file__).resolve().parent
    reference=(files/"Pretty-Text-Format.txt").read_bytes().decode()
    oracle=files/"pretty-text-reference.json"
    tests.append(("published-reference",reference,[driver.step("inspect-publication",str(oracle),dict(focus=True,dirty=False))],reference,CONFIG))
    failures=[]
    for case,source,steps,expected,config in tests:
        try: driver.drive(binary,out/case,case,source,steps,expected,config)
        except (OSError,AssertionError,ValueError,subprocess.SubprocessError) as exc:
            print(exc,file=driver.sys.stderr);failures.append(case)
    return failures


def appearance(driver,binary,out):
    failures=[]
    previous=os.environ.get("QT_SCALE_FACTOR")
    long_line="for each word in the manuscript, keep every written character. "*5
    lines=["Before",JS]+([long_line,"", "int count = 12;"]*40)+[CLOSE,"After"]
    source="\n".join(lines)
    try:
        for scale in (1,1.25,1.5,2):
            os.environ["QT_SCALE_FACTOR"]=str(scale)
            for theme in ("light","dark","desktop"):
                name=f"{theme}-{round(100*scale)}"
                steps=[]
                for width,label in ((1140,"normal"),(720,"narrow")):
                    steps.append(driver.step("resize",width,dict(windowWidth=width,displayScale=scale),wait=True))
                    for line,location in ((2,"top"),(74,"scrolled")):
                        steps.append(driver.step("inspect-block-rule",line,dict(text=source,focus=True,dirty=False,
                                 status="Fixed-width block · JavaScript"),capture=f"{label}-{location}",scrolled=(location=="scrolled")))
                try:driver.drive(binary,out/name,name,source,steps,source,CONFIG+f"theme={theme}\n")
                except (OSError,AssertionError,ValueError,subprocess.SubprocessError) as exc:
                    print(exc,file=driver.sys.stderr);failures.append(name)
    finally:
        if previous is None:os.environ.pop("QT_SCALE_FACTOR",None)
        else:os.environ["QT_SCALE_FACTOR"]=previous
    return failures
