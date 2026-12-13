"""Known editing outcomes for the two menus in an installed Pretty Writer™."""
import csv
import json
import os
import random
from pathlib import Path
import subprocess
import sys

import area_sessions
import literal_sessions

SETTINGS = literal_sessions.CONFIG + "font-family=Noto Serif\nfont-size=14\nspell-check=false\n"
CRUMBS = "Collection//Crumb 1: Sea: Ashore.\nCrumb 2: Pier: Before" + area_sessions.IMAGE + "after."
ERRORS = (AssertionError, OSError, ValueError, subprocess.SubprocessError)


def examples(driver):
    state, step = driver.state, driver.step
    source = "The ferry sails."
    original = state(source, 2, 8, dirty=False)
    start = step("position", 2, original, anchor=8)
    steps = [start,
             step("palette", "", original, shortcut="Tools", arrows=True, reportName="all", wait=True),
             step("palette", "insertImage", original, query="pÍctUr", matches=["editImage","deleteImage","copyImageAddress"], path="Insert", escape=True, wait=True),
             step("palette", "editHyperlink", original, query="HYPERLINK", matches=["editExistingHyperlink"],
                  first="editHyperlink", binding="Ctrl+J", escape=True, wait=True),
             step("palette", "tableColumnWidth", original, query="column width", disabled=True, path="Table", wait=True),
             step("palette", "", original, query="monospace", matches=["mono.create"], reportName="block-choices", wait=True),
             step("palette", "copy", dict(original, clipboard=source[2:8]), query="cóPy", first="copy", wait=True),
             step("palette", "", original, reportName="recent", first="copy", wait=True)]
    yield "palette-search", source, steps, source, SETTINGS

    config = SETTINGS+'[shortcuts]\ncommandPalette=Ctrl+Alt+9\ncopy-crumb="Ctrl+Alt+8, B"\n'
    end = state(source, len(source), dirty=False)
    copied = dict(end, clipboard=source, **driver.copy_hint("Paragraph"))
    yield "personal-keys", source, [
        step("palette", "copy-crumb", copied, shortcut="Ctrl+Alt+9", binding="Ctrl+Alt+8, B", wait=True),
        step("context", "copy-crumb", copied, binding="Ctrl+Alt+8, B", wait=True),
        step("key", "Ctrl+Alt+8", end),
        step("copy", "B", copied),
        step("inventory", "", {})], source, config

    text = "See ◂the map▸ now."
    selected = state(text, 4, 13, dirty=False)
    linked = "See ◖◂the map▸◗ (island) now."
    updated = "See ◖◂our map▸◗ (harbor) now."
    steps = [step("position", 4, selected, anchor=13),
             step("palette", "editHyperlink", state(linked, linked.index(" now.")), query="Hyperlink",
                  dialog="link", beforeWords="the map", address="island", wait=True),
             step("position", 8, state(linked, 8)),
             step("remember-click", "", state(linked, 8)),
             step("position", 1, state(linked, 1)),
             step("context", "copyLinkAddress", dict(state(linked, 1), clipboard="island"),
                  include=["openLink", "editExistingHyperlink", "removeHyperlink"], point="remembered", wait=True),
             step("context", "editExistingHyperlink", state(updated, updated.index(" now.")), point="remembered",
                  dialog="link", beforeWords="the map", beforeAddress="island", words="our map", address="harbor", wait=True)]
    yield "link-dialogs", text, steps+area_sessions.save_and_reopen(driver, updated, updated.index(" now.")), updated, SETTINGS

    text = "The ◂map▸ lies here."
    ready = state(text, 5, dirty=False)
    locked = dict(state(text, 5, dirty=False, readonly=True), prettyText=True)
    literal = dict(state(text, 9, 4, dirty=False, readonly=True), prettyText=True)
    editable = dict(literal, readonly=False)
    after = "The ◂Xmap▸ lies here."
    steps = [step("position",5,ready),
             step("palette","prettyTextView",locked,wait=True),
             step("position",9,literal,anchor=4),
             step("context","copy",dict(literal,clipboard="◂map▸"),keyboard="Menu",
                  include=["select-all","editPrettyText","writingView"],exclude=["cut","paste","bold"],wait=True),
             step("palette","editPrettyText",editable,view="Pretty Text",wait=True),
             step("context","editPrettyText",literal,keyboard="Shift+F10",include=["cut","paste","undo","redo"],wait=True),
             step("position",5,locked),
             step("palette","writingView",ready,view="Pretty Text",wait=True),
             step("type","X",state(after,6),atFocus=True)]
    yield "source-and-return", text, steps+area_sessions.save_and_reopen(driver, after, 6), after, SETTINGS

    text = "First\nSecond\nThird\nFourth\n"+area_sessions.IMAGE+"\nLast"
    start = state(text,2,dirty=False)
    steps = [step("position",2,start),
             step("context","copyImageAddress",dict(start,clipboard="CrumbWriter.jpg"),point="picture",
                  include=["editImage","deleteImage"],reportName="image-menu",wait=True),
             step("picture","click",area_sessions.selected(driver,text)),
             step("palette","copyImageAddress",dict(area_sessions.selected(driver,text),clipboard="CrumbWriter.jpg"),wait=True),
             step("context","deleteImage",state(text.replace(area_sessions.IMAGE,""),text.index("●")),keyboard="Menu",wait=True),
             step("key","Ctrl+Z",dict(text=text,dirty=True,focus=True,redo=True))]
    yield "picture-commands", text, steps, text, SETTINGS

    text = literal_sessions.PLAIN+"\n"+area_sessions.IMAGE+" https://example.org/ ◃abc▹\n"+literal_sessions.CLOSE+"\nLast"
    at = state(text,106,dirty=False)
    copied = dict(at,clipboard=text.splitlines()[1])
    steps = [step("position",106,at),
             step("context","mono.copy",copied,include=["mono.convert","mono.language","mono.delete"],
                  exclude=["copyImageAddress","editExistingHyperlink","copyLinkAddress"],wait=True),
             step("palette","mono.copy",copied,query="monospace",wait=True)]
    yield "literal-characters", text, steps, text, SETTINGS

    first = state(CRUMBS,18,dirty=False)
    second = state(CRUMBS,CRUMBS.index("Pier"),dirty=False)
    steps = [step("position",second["position"],second),step("remember-click","",second),step("position",18,first)]
    for command, label, content, other, other_label in (
            ("copy-crumb","Crumb 2",CRUMBS.splitlines()[1].replace(area_sessions.IMAGE,"●"),CRUMBS.splitlines()[0].split("//")[1],"Crumb 1"),
            ("copy-lowercase-header","Header “crumb 2”","crumb 2","crumb 1","Header “crumb 1”")):
        steps.append(step("context",command,dict(first,clipboard=content,**driver.copy_hint(label)),point="remembered",wait=True))
        steps.append(step("palette",command,dict(first,clipboard=other,**driver.copy_hint(other_label)),wait=True))
    yield "clicked-crumb", CRUMBS, steps, CRUMBS, SETTINGS

    for name, title, source, after, summary in (
            ("spaces",literal_sessions.CLEAN,"    A   B  \n     "," A B\n",
             ["Replaced repeated spaces with a single space in 2 places.","Removed 7 trailing spaces."]),
            ("tabs",literal_sessions.TABS,"a\tb\nabc\td","a   b\nabc d",["Replaced 2 tabs with 4 spaces in total."])):
        steps = [step("cleanup-report",title,dict(text=after,dirty=True,focus=True),palette=True,
                      report=summary,captureReport="palette",dismiss="Enter",wait=True),
                 step("key","Ctrl+Z",dict(text=source,focus=True,undo=False))]
        yield "palette-cleanup-"+name,source,steps,source,SETTINGS

    # The original caret is in the first paragraph. Edit the picture in the
    # fifth, check the selected reference, and return to the original paragraph.
    source = "First\nSecond\nThird\nFourth\n"+area_sessions.IMAGE+"\nLast"
    after = source.replace(area_sessions.IMAGE,"● (35%,>,~) CrumbWriter.jpg ○")
    steps = [step("position",2,state(source,2,dirty=False)),
             step("context","editImage",state(after,after.index("○")+1,after.index("●")),
                  point="picture",dialog="image",wait=True,capture="edited-fifth-picture"),
             step("position",2,state(after,2))]
    yield "edit-fifth-picture", source, steps+area_sessions.save_and_reopen(driver,after,2), after, SETTINGS

    for mode in ("bare","named"):
        address = "https://example.org/red"
        source = "See "+(address if mode=="bare" else "◖◂red▸◗ ("+address+")")+" and ◖blue◗ (east)."
        after = "See "+("◖sun◗ (west)" if mode=="bare" else "◖◂sun▸◗ (west)")+" and ◖blue◗ (east)."
        first, other, end = 7, source.index("blue")+2, after.index(" and ")
        steps = [step("position",first,state(source,first,dirty=False)),
                 step("remember-click","",state(source,first,dirty=False)),
                 step("position",other,state(source,other,dirty=False)),
                 step("context","editExistingHyperlink",state(after,end),dialog="link",point="remembered",
                      beforeWords=address if mode=="bare" else "red",beforeAddress=address,
                      words="sun",address="west",wait=True)]
        # Type through the actual focus widget before saving. Undo only the
        # new character and verify both links again after reopening.
        typed = after[:end]+"X"+after[end:]
        steps += [step("type","X",state(typed,end+1),atFocus=True),
                  step("key","Ctrl+Z",state(after,end))]
        yield "two-links-"+mode, source, steps+area_sessions.save_and_reopen(driver,after,end), after, SETTINGS

    source = "The ◂day▸ ends."
    caret = source.index("ends")
    ready = state(source,caret,dirty=False)
    locked = dict(ready,prettyText=True,readonly=True)
    editing = dict(ready,prettyText=True)
    for mode in ("writing","read-only","editable"):
        for command in ("prettyTextView","writingView","switchManuscriptView"):
            steps = [step("position",caret,ready)]
            if mode!="writing":
                steps.append(step("palette","prettyTextView",locked,wait=True))
            if mode=="editable":
                steps.append(step("palette","editPrettyText",editing,view="Pretty Text",wait=True))
            pretty = command=="prettyTextView" or (command=="switchManuscriptView" and mode=="writing")
            effect = editing if mode=="editable" and command=="prettyTextView" else locked if pretty else ready
            steps.append(step("palette",command,effect,view="Writing View" if mode=="writing" else "Pretty Text",wait=True))
            if pretty:
                steps.append(step("palette","writingView",ready,view="Pretty Text",wait=True))
            steps.append(step("type","X",state(source.replace("ends","Xends"),caret+1),atFocus=True))
            yield mode+"-"+command, source, steps, source, SETTINGS


def manuscript_session(driver):
    """Keep the original file and an illustrated collection open through the full script."""
    step, state = driver.step, driver.state
    table = "┌──────┬──────┐\n│ Seed │ Port │\n└──────┴──────┘"
    initial = "A\n\nB\n\nRead map.\nMa, Ma.\n"+table+"\nPlain\nEnd."
    text = initial
    steps = []
    def add(action, value, position, anchor=None, dirty=True, **options):
        expected = state(text,position,anchor,dirty)
        expected.update(caretVisible=True,horizontalScroll=0)
        if action=="position" and anchor is not None: options["anchor"]=anchor
        steps.append(step(action,value,expected,**options))
    first = text.index("Ma")+2
    add("position",first,first,dirty=False)
    text = text[:first]+"r"+text[first:]
    add("type","r",first+1)
    text = text.replace("Mar,","María,")
    add("key","F5",first+3)
    second = text.index("Ma.")+2
    add("position",second,second)
    text = text[:second]+"r"+text[second:]
    add("type","r",second+1)
    add("key","Esc",second+1)
    word = text.index("map")
    add("position",word,word,word+3)
    text = text.replace("map","◂map▸")
    add("key","Ctrl+B",word+1,word+4)
    text = text.replace("◂map▸","◖◂map▸◗ (island)")
    add("palette","editHyperlink",text.index("(island)")+8,dialog="link",beforeWords="map",address="island",wait=True)
    add("position",word+3,word+3)
    text = text.replace("◖◂map▸◗ (island)","◖◂chart▸◗ (pier)")
    add("context","editExistingHyperlink",text.index("(pier)")+6,dialog="link",beforeWords="map",
        beforeAddress="island",words="chart",address="pier",wait=True)
    for before, after in (("Seed","Seek"),("Port","Pore")):
        index = text.index(before)+3
        add("position", index, index, index+1)
        text = text.replace(before,after)
        add("paste",after[-1],index+1)
    index = text.index("Plain")
    add("position",index,index)
    text = text.replace("Plain",literal_sessions.PLAIN+"\nPlain\n"+literal_sessions.CLOSE)
    add("palette","mono.create",index+101,dialog="block",wait=True)
    add("position",2,2)
    text = text[:2]+area_sessions.IMAGE+text[2:]
    below = 3+len(area_sessions.IMAGE)
    chosen = area_sessions.selected(driver,text,True)
    steps.append(step("picture","insert",chosen,capture="inserted-picture",wait=True))
    add("key","Up",0)
    add("key","Left",0)
    steps.append(step("key","Down",chosen,capture="down-onto-picture"))
    steps.append(step("picture","click",chosen))
    empty = text = text[:below]+"\n"+text[below:]
    add("key","Return",below)
    for index in range(4):
        text = text[:below]+"e"+text[below:]
        add("type","e",below+index+1,atFocus=True)
    written = text
    steps.append(step("palette","switchManuscriptView",dict(state(text,below+4,readonly=True),prettyText=True),wait=True))
    add("palette","switchManuscriptView",below+4,view="Pretty Text",wait=True)
    text = empty
    add("key","Ctrl+Z",below)
    text = written
    add("key","Ctrl+Shift+Z",below+4)
    add("menu","File|Save",below+4,dirty=False,wait=True)
    steps.append(step("menu","Window|Close tab",state(CRUMBS,len(CRUMBS),dirty=False),wait=True))
    add("menu","Window|Reopen closed tab",below+4,dirty=False,wait=True)
    blank = text.index("\n\nRead")+1
    add("position",blank,blank,dirty=False)
    for _ in range(2):
        text = text[:blank]+"\n"+text[blank:]
        blank += 1
        add("key","Return",blank)
    add("position",below+2,below+2)
    steps.append(step("copy","Ctrl+Q",dict(state(text,below+2),clipboard="eeee",**driver.copy_hint("Paragraph"))))
    text = text[:below+2]+"X"+text[below+2:]
    add("type","X",below+3,atFocus=True)
    add("menu","File|Save",below+3,dirty=False,wait=True)
    other = state(CRUMBS,len(CRUMBS),dirty=False)
    steps += [step("menu","Window|Previous tab",other,wait=True),
              step("copy","Ctrl+Q",dict(other,clipboard=CRUMBS.splitlines()[1].replace(area_sessions.IMAGE,"●"),**driver.copy_hint("Crumb 2"))),
              step("copy","Ctrl+1",dict(other,clipboard="crumb 2",**driver.copy_hint("Header “crumb 2”"))),
              step("key","Ctrl+PgDown",other),
              step("measure-end","collection",other,capture="centered-end"),
              step("key","Ctrl+A",state(CRUMBS,len(CRUMBS),0,False)),
              step("key","Ctrl+C",dict(state(CRUMBS,len(CRUMBS),0,False),clipboard=CRUMBS.replace(area_sessions.IMAGE,"●")))]
    return initial,steps,text


def check_reports(out):
    for path in out.glob("*.json"):
        observation = json.loads(path.read_text())
        if not isinstance(observation,dict) or "items" not in observation: continue
        if not observation["items"]: raise AssertionError(f"{path}: no commands were visible")
        for axis in ("Width","Height"):
            if abs(observation["pixel"+axis] - observation["expectedPixel"+axis]) > 1:
                raise AssertionError(f"{path}: wrong physical {axis.lower()}")
            if observation[axis.lower()] > observation["screen"+axis]:
                raise AssertionError(f"{path}: menu extends past the available {axis.lower()}")
    report = out/"all.json"
    if report.exists():
        entries = json.loads(report.read_text())["items"]
        with Path(__file__).with_name("command-coverage.tsv").open() as reference:
            commands = {row["command_id"] for row in csv.DictReader(reference,delimiter="\t")}
        ids = {row["id"] for row in entries if row["name"]}
        if commands != ids: raise AssertionError(f"Unexpected or missing commands: {sorted(commands ^ ids)}")


def run(driver, binary, out):
    failures = []
    for case, source, steps, expected, config in examples(driver):
        try:
            driver.drive(binary,out/case,case,source,steps,expected,config)
            check_reports(out/case)
        except ERRORS as error:
            print(error,file=sys.stderr)
            failures.append(case)
    try:
        source, steps, expected = manuscript_session(driver)
        driver.drive(binary,out/"integrated","integrated",source,steps,expected,SETTINGS,characters="María\n".encode(),second_manuscript=CRUMBS)
    except ERRORS as error:
        print(error,file=sys.stderr)
        failures.append("integrated")
    return failures


def appearance(driver, binary, out):
    failures = []
    previous = os.environ.get("QT_SCALE_FACTOR")
    try:
        source = "The ferry returns."
        for scale in (1, 1.25, 1.5, 2):
            os.environ["QT_SCALE_FACTOR"]=str(scale)
            for theme in ("light","dark","desktop"):
                case = f"{theme}-{round(scale*100)}"
                ready = driver.state(source,5,dirty=False)
                steps = [driver.step("position",5,ready)]
                for width, label in ((1140,"normal"),(720,"narrow")):
                    steps += [driver.step("resize",width,dict(ready,windowWidth=width,displayScale=scale),settle=True,wait=True),
                              driver.step("context","",ready,include=["cut","copy","paste","bold","italics","editHyperlink"],
                                          reportName=label+"-menu",wait=True),
                              driver.step("palette","",ready,query="hyperlink",reportName=label+"-palette",wait=True)]
                try:
                    driver.drive(binary,out/case,case,source,steps,source,SETTINGS+f"theme={theme}\n")
                    check_reports(out/case)
                except ERRORS as error:
                    print(error,file=sys.stderr)
                    failures.append(case)
    finally:
        if previous is None: os.environ.pop("QT_SCALE_FACTOR",None)
        else: os.environ["QT_SCALE_FACTOR"]=previous
    return failures
def independent_sequences(driver, seeds):
    """A fresh short manuscript for each seed keeps failures independently replayable."""
    step, state = driver.step, driver.state
    initial = text = "Harbor"
    dirty = False
    steps = []
    for seed in seeds:
        rng = random.Random(seed)
        steps.append(step("key","Ctrl+A",state(text,len(text),0,dirty)))
        text = rng.choice(("Cedar","Ash","Elm")) + str(rng.randrange(100)) + " sea"
        steps.append(step("paste",text,state(text,len(text))))
        dirty = True
        pos = len(text)
        for _ in range(rng.randint(1,3)):
            pos -= 1
            steps.append(step("key","Left",state(text,pos)))
        end = pos
        for _ in range(rng.randint(1,3)):
            pos -= 1
            steps.append(step("key","Shift+Left",state(text,pos,end)))
        if rng.randrange(8)==0:
            steps.append(step("context","copy",dict(state(text,pos,end),clipboard=text[pos:end]),keyboard="Menu"))
        text = text[:pos]+text[end:]
        steps.append(step("key",rng.choice(("Backspace","Del")),state(text,pos)))
        token = rng.choice(("x","y","z"))
        changed = text[:pos]+token+text[pos:]
        steps.append(step("type",token,state(changed,pos+1)))
        steps.append(step("key","Ctrl+Z",state(text,pos)))
        text = changed
        steps.append(step("key","Ctrl+Shift+Z",state(text,pos+1)))
        if rng.randrange(12)==0:
            steps.append(step("palette","copy-crumb",dict(state(text,pos+1),clipboard=text),wait=True))
    return initial,steps


def generated(driver, binary, out, seed, count, replay=None):
    rng = random.Random(seed)
    seeds = json.loads(replay.read_text()) if replay else [rng.getrandbits(63) for _ in range(count)]
    out.mkdir(parents=True,exist_ok=True)
    driver.write_json(out/"seeds.json",seeds)
    def attempt(directory, trial):
        initial, steps = independent_sequences(driver,trial)
        driver.drive(binary,directory,"menu-sequences",initial,steps,initial,SETTINGS)
    try:
        attempt(out,seeds)
    except AssertionError:
        difference = out/"first-difference.json"
        if not difference.exists(): raise
        def signature(path):
            found = json.loads(path.read_text())
            action = found.get("action",{})
            mismatch = sorted(k for k,v in action.get("expect",{}).items() if found.get("observed",{}).get(k)!=v)
            return (action.get("action"),action.get("value"),mismatch,found.get("error"))
        expected = signature(difference)
        index = json.loads(difference.read_text()).get("step")
        if not index: raise
        end = 0
        for number, item in enumerate(seeds):
            end += len(independent_sequences(driver,[item])[1])
            if index<=end: break
        # Try the failing seed alone first, then include the preceding
        # sequence if undo history or an earlier command is required.
        reduced = seeds[:number+1]
        for length in (1,2,4,8,16,32,64,128):
            if length>=len(reduced): break
            trial = reduced[-length:]
            directory = out/("replay-"+str(length))
            try: attempt(directory,trial)
            except AssertionError:
                path = directory/"first-difference.json"
                if path.exists() and signature(path)==expected:
                    reduced=trial
                    break
        driver.write_json(out/"replay-seeds.json",reduced)
        raise
