"""Drive one installed executable and compare observations with independent fixtures."""
import argparse
import area_sessions
import csv
import json
import literal_sessions
import menu_sessions
import rendering_sessions
import os
from pathlib import Path
import platform
import random
import shutil
import subprocess
import sys
import tempfile

TABLE = "┌──────┐\n│ Seed │\n└──────┘"
BEGIN = "Moon\n" + TABLE + "\nFin\n\n"
COMPANION = "Cèlia, the pilot\n".encode()
NAME = "La lluna – port.pretty.txt"


def state(text, position, anchor=None, dirty=True, focus=True, readonly=False):
    return dict(text=text, position=position, anchor=position if anchor is None else anchor,
                focus=focus, confirmationVisible=False, dirty=dirty, line=text[:position].count("\n"), scroll=0, readonly=readonly)


def step(action, value, expect, **options):
    if expect.get("confirmationVisible"):
        options.setdefault("wait", True)
    return dict(action=action, value=value, expect=expect, **options)


def scripted():
    s = []
    text = BEGIN
    def add(action, value, position, anchor=None, dirty=True, **options):
        s.append(step(action, value, state(text, position, anchor, dirty), **options))
    # A trailing blank paragraph remains a real part of this fixture.
    add("inspect", "", len(text)-1, dirty=False)
    add("key", "Ctrl+PgUp", 0, dirty=False)
    add("key", "End", 4, dirty=False)
    text = text.replace("Moon", "Moonlit", 1)
    add("type", "lit", 7)
    add("key", "Shift+Home", 0, 7)
    s.append(step("copy", "Ctrl+Q", dict(state(text, 0, 7), clipboard="Moonlit",
                  copyHint="Paragraph copied to the clipboard.", hintClear=True, hintPassive=True)))
    text = text.replace("Moonlit", "Llum", 1)
    add("paste", "Llum", 4)
    text = text.replace("Llum", "Moonlit", 1)
    add("menu", "Edit|Undo", 7)
    text = text.replace("Moonlit", "Llum", 1)
    add("menu", "Edit|Redo", 4)
    for item, source, locked in (("Pretty Text", True, True), ("Edit Pretty Text", True, False),
                                 ("Done Editing", True, True), ("Pretty Text", False, False)):
        s.append(step("menu", "Format|" + item, dict(state(text, 4, readonly=locked), prettyText=source)))
    cell_start = text.index("Seed")
    add("key", "Home", 0)
    add("key", "Down", cell_start)
    add("key", "End", cell_start+4)
    # Replace the last character without changing the table's column width.
    add("key", "Shift+Left", cell_start+3, cell_start+4)
    text = text.replace("Seed", "Seek", 1)
    add("paste", "k", cell_start+4, capture="edited-table")
    add("menu", "File|Save", cell_start+4, dirty=False, wait=True)
    s.append(step("menu", "Window|Close tab", state("Anchor", 6, dirty=False), wait=True))
    add("menu", "Window|Reopen closed tab", cell_start+4, dirty=False, wait=True)
    return s, text


# Unsaved Changes is nonmodal. A window manager may focus the dialog, or
# leave the writer in the manuscript. Record both actual focus states while
# the dialog is open, then require manuscript focus when editing resumes.
def closing():
    # Keep one named tab beside the test manuscript so tab close and reopen
    # exercise the installed writer without ending its process.
    selected = state("New"+BEGIN, 0, 3)
    s=[step("key","Ctrl+PgUp",state(BEGIN,0,dirty=False)),
       step("type","New",state("New"+BEGIN,3)),
       step("key","Shift+Home",selected)]
    for answer in ("Keep Editing","Escape","Window close"):
        s += [step("menu","Window|Close tab",dict(dirty=True, text="New"+BEGIN, position=0, anchor=3, confirmationVisible=True),
                   capture="unsaved-changes" if answer == "Keep Editing" else None),
              step("confirm",answer,selected,wait=True)]
    s += [step("key","Right",state("New"+BEGIN,3)),
          step("menu","Window|Close tab",dict(dirty=True, text="New"+BEGIN, confirmationVisible=True)),
          step("confirm","Discard and Close",state("Anchor",6,dirty=False),wait=True),
          step("menu","Window|Reopen closed tab",state(BEGIN,3,dirty=False),wait=True),
          step("key","Ctrl+PgUp",state(BEGIN,0,dirty=False)),
          step("type","Kept",state("Kept"+BEGIN,4)),
          step("menu","Window|Close tab",dict(dirty=True, text="Kept"+BEGIN, confirmationVisible=True)),
          step("confirm","Save and Close",state("Anchor",6,dirty=False),wait=True),
          step("menu","Window|Reopen closed tab",state("Kept"+BEGIN,4,dirty=False),wait=True)]
    return s, "Kept"+BEGIN


def file_commands():
    first="Now"+BEGIN
    last=first.index("Fin")
    text=first.replace("Fin","LastFin")
    return [step("key","Ctrl+PgUp",state(BEGIN,0,dirty=False)),
            step("type","Now",state(first,3)),
            step("position",last,state(first,last)),
            step("type","Last",state(text,last+4)),
            step("position",3,state(text,3)),
            step("backup","",state(text,3),wait=True),
            step("menu","File|Save As…",{"text":text,"dirty":True,"saveAsVisible":True},wait=True),
            step("cancel-chooser","",dict(state(text,3),saveAsVisible=False),wait=True),
            step("open-pretty-source","",dict(state("Source",6,dirty=False),tabs=3),wait=True),
            step("type","X",state("SourceX",7),atFocus=True),
            step("key","Ctrl+Z",dict(state("Source",6),redo=True))], BEGIN


def settings():
    text="Now"+BEGIN
    return [step("settings","turn on",state(BEGIN,len(BEGIN)-1,dirty=False),wait=True),
            step("key","Ctrl+PgUp",state(BEGIN,0,dirty=False)),
            step("type","Now",state(text,3)),
            step("compose","pending",state(text,3,dirty=False),wait=True),
            step("commit","é",state("Nowé"+BEGIN,4)),
            step("inspect","",state("Nowé"+BEGIN,4,dirty=False),wait=True)],"Nowé"+BEGIN


def stale_confirmation():
    text="New"+BEGIN
    return [step("key","Ctrl+PgUp",state(BEGIN,0,dirty=False)),step("type","New",state(text,3)),
            step("menu","Window|Close tab",{"dirty":True,"confirmationVisible":True}),
            step("late-edit","er",{"dirty":True,"text":"Newer"+BEGIN,"confirmationVisible":True}),
            step("confirm","Discard and Close",state("Newer"+BEGIN,5),names=[NAME],wait=True)], BEGIN


def application_close(restore,live,choice,window=False):
    first="Saved"+BEGIN
    steps=[step("key","Ctrl+PgUp",state(BEGIN,0,dirty=False)),
           step("type","Saved",state(first,5)),
           step("menu","File|New File",{"text":"","focus":True,"dirty":False,"tabs":3},wait=True),
           step("type","Untitled draft",{"text":"Untitled draft","focus":True,"dirty":True})]
    for response in ("Keep Editing", choice):
        steps.append(step("window-close" if window else "menu","" if window else "File|Quit Pretty Writer™",
                          {"text":"Untitled draft","confirmationVisible":True}))
        names=[NAME,"Untitled"] + (["draft"] if restore else [])
        expected = {}
        if response == "Keep Editing":
            expected = {"text":"Untitled draft","dirty":True,"focus":True,"confirmationVisible":False}
        elif response == "Save and Close" and not restore:
            expected = {"confirmationVisible":False,"saveAsVisible":True}
        steps.append(step("confirm",response,expected,names=names,wait=True))
    if choice=="Save and Close" and not restore:
        steps.append(step("cancel-chooser","",{"text":"Untitled draft","dirty":True,"focus":True,
                                                 "confirmationVisible":False,"saveAsVisible":False},wait=True))
    else: steps.append(step("finish-quit","",{}))
    return steps,first if choice=="Save and Close" else BEGIN


def generated(initial, operations):
    # The reference model is a Python string and two offsets. Every edit
    # begins from a known cursor position. Insertions also exercise Undo and
    # Redo before the next operation, so a failed sequence can be shortened.
    text = initial
    position = len(text)
    dirty = False
    steps = []
    def record(action, value):
        steps.append(step(action, value, state(text, position, dirty=dirty)))
    for kind, at, word in operations:
        position = 0
        record("key", "Ctrl+Home")
        for _ in range(at % (len(text)+1)):
            position += 1
            record("key", "Right")
        if kind == "switch-view":
            for source in (True, False):
                expected = state(text, position, dirty=dirty, readonly=source)
                steps.append(step("key", "Ctrl+Shift+F9", dict(expected, prettyText=source)))
        elif kind == "copy" and text:
            steps.append(step("copy", "Ctrl+Q", dict(state(text, position, dirty=dirty), clipboard=text)))
        elif kind == "select-paste" and position < len(text):
            start = position
            position += 1
            steps.append(step("key", "Shift+Right", state(text, position, start, dirty)))
            text = text[:start] + word + text[position:]
            position = start + len(word)
            dirty = True
            record("paste", word)
        elif kind in ("backspace", "delete") and text:
            if kind == "backspace" and position > 0:
                position -= 1
                text = text[:position]+text[position+1:]
                dirty = True
            elif kind == "delete" and position < len(text):
                text = text[:position]+text[position+1:]
                dirty = True
            record("key", "Backspace" if kind == "backspace" else "Del")
        elif len(text) > 40:
            steps.append(step("key", "Ctrl+A", state(text, len(text), 0, dirty)))
            text, position, dirty = word, len(word), True
            record("paste", word)
        else:
            before, start = text, position
            text = text[:start]+word+text[start:]
            position += len(word)
            dirty = True
            record("type" if kind == "type" else "paste", word)
            after = text
            text, position = before, start
            record("key", "Ctrl+Z")
            text, position = after, start + len(word)
            record("key", "Ctrl+Shift+Z")
    steps.append(step("menu", "File|Save", state(text, position, dirty=False), wait=True))
    return steps, text


def run_generated(binary, out, seed, count, replay=None):
    rng = random.Random(seed)
    operations = json.loads(replay.read_text()) if replay else [
        (rng.choice(("type","paste","select-paste","backspace","delete","copy","switch-view")), rng.randrange(100),
         rng.choice(("x","port","elm","z","oak"))) for _ in range(count)]
    out.mkdir(parents=True, exist_ok=True)
    write_json(out/"seed.json", {"seed":seed,"operations":len(operations)})
    write_json(out/"operations.json", operations)
    def attempt(directory, trial):
        steps, expected = generated("Tide", trial)
        drive(binary, directory, "generated", "Tide", steps, expected)
    try:
        attempt(out, operations)
    except AssertionError as failure:
        write_json(out/"failure.json", {"error":str(failure)})
        # Keep precisely the original discrepancy while reducing the sequence.
        def signature(path):
            f = path/"first-difference.json"
            try:
                diff = json.loads(f.read_text())
                action = diff["action"]
                expected, actual = action["expect"], diff["observed"]
                if not isinstance(expected, dict) or not isinstance(actual, dict):
                    return None
                fields = sorted(k for k in expected if expected[k] != actual.get(k))
                return action["action"], action["value"], fields, diff.get("error")
            except (OSError, ValueError, KeyError, TypeError):
                return None
        wanted=signature(out)
        # A startup or desktop failure has no editing step to shorten.
        if wanted is None:
            raise
        smallest=list(operations)
        chunk=max(1,len(smallest)//2)
        while chunk:
            reduced=False
            for i in range(0,len(smallest),chunk):
                trial=smallest[:i]+smallest[i+chunk:]
                if not trial: continue
                with tempfile.TemporaryDirectory() as temp:
                    try: attempt(Path(temp),trial)
                    except AssertionError:
                        if signature(Path(temp)) == wanted:
                            smallest=trial; reduced=True; break
            if not reduced: chunk//=2
        write_json(out/"minimal-operations.json",smallest)
        raise


def write_json(path, data):
    path.write_text(json.dumps(data, ensure_ascii=False, indent=2)+"\n", encoding="utf-8")


def checked_platform(directory, requested):
    observed = (directory/"qt-platform.txt").read_text().strip()
    if requested in ("wayland", "xcb") and observed != requested:
        raise AssertionError(f"Expected Qt to use {requested}. The editor used {observed}.")
    return observed


def record_interrupted_step(binary, home, out, steps, returncode):
    # On a crash the editor cannot write its usual first-difference report.
    trace = out/"actual.jsonl"
    completed = len(trace.read_bytes().splitlines()) if trace.exists() else 0
    action = steps[completed] if completed < len(steps) else "exit"
    write_json(out/"first-difference.json", {"step": completed+1, "action": action,
                                            "error": f"The editor stopped on signal {-returncode}."})
    # Inspect only a core from this disposable test. Keep the stack trace,
    # and let the temporary directory remove the memory dump.
    core = home/(binary.name+".core")
    debugger = shutil.which("lldb")
    if core.is_file() and debugger:
        with (out/"stack.txt").open("w") as log:
            try:
                subprocess.run([debugger, "--no-lldbinit", "-b", "-c", str(core), str(binary),
                                "-o", "bt"], stdout=log, stderr=subprocess.STDOUT, timeout=25)
            except (OSError, subprocess.TimeoutExpired) as error:
                print(error, file=log)


def drive(binary, out, case, initial, steps, expected, config="[editor]\nlive-save=false\nreopen-last=false\n", characters=COMPANION, second_manuscript="Anchor"):
    out.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="prettywriter-check-") as temp:
        home=Path(temp)
        settings=home/"config"/"prettywriter"/"settings.ini"
        settings.parent.mkdir(parents=True)
        settings.write_text(config)
        picture=home/"CrumbWriter.jpg"
        picture.write_bytes(area_sessions.JPEG)
        document=home/NAME
        document.write_bytes(initial.encode())
        companion=home/NAME.replace(".txt",".characters.txt")
        companion.write_bytes(characters)
        anchor=home/"Anchor.pretty.txt"
        anchor.write_text(second_manuscript)
        write_json(out/"steps.json", steps)
        (out/"original.pretty.txt").write_bytes(initial.encode())
        runtime=home/"runtime"
        runtime.mkdir(mode=0o700)
        if os.environ.get("WAYLAND_DISPLAY") and os.environ.get("XDG_RUNTIME_DIR"):
            # Native Wayland must keep the compositor's socket directory.
            runtime=Path(os.environ["XDG_RUNTIME_DIR"])
        env=dict(os.environ, HOME=str(home), XDG_CONFIG_HOME=str(home/"config"),
                 XDG_DATA_HOME=str(home/"data"), XDG_CACHE_HOME=str(home/"cache"),
                 XDG_STATE_HOME=str(home/"state"), XDG_RUNTIME_DIR=str(runtime),
                 QT_PLUGIN_PATH=os.pathsep.join(filter(None,(str(Path(__file__).resolve().parent),os.environ.get("QT_PLUGIN_PATH")))),
                 PRETTYWRITER_TEST_DRIVER=str(Path(__file__).resolve().parent),
                 QT_QPA_GENERIC_PLUGINS="prettywriter-regression", PRETTYWRITER_TEST_DIRECTORY=str(out.resolve()))
        command=[str(binary), "--", str(anchor), str(document)]
        version=subprocess.check_output([str(binary),"--version"],env=env,text=True).strip()
        write_json(out/"environment.json", {"case":case,"application":version,"kernel":platform.uname()._asdict(),
                   "commit":os.environ.get("PRETTYWRITER_SOURCE_COMMIT",os.environ.get("GITHUB_SHA","")),
                   "platform":env.get("QT_QPA_PLATFORM"),"desktop":env.get("XDG_CURRENT_DESKTOP"),
                   "scale":env.get("QT_SCALE_FACTOR","1")})
        if case=="area-settings" and env.get("QT_QPA_PLATFORM")=="wayland":
            # Observe the native title sent to KWin, independent of Qt's widget title.
            env["WAYLAND_DEBUG"]="client"
        with (out/"process.log").open("w") as log:
            result=subprocess.run(command,stdout=log,stderr=subprocess.STDOUT,env=env,
                                  cwd=home if sys.platform.startswith("freebsd") else None,
                                  timeout=max(40,len(steps)*.2+20))
        if result.returncode < 0 and not (out/"first-difference.json").exists():
            record_interrupted_step(binary,home,out,steps,result.returncode)
        if result.returncode or not (out/"passed").exists():
            location=out/"first-difference.json"
            if location.exists(): print(location.read_text(),file=sys.stderr)
            else: print((out/"process.log").read_text()[-2400:], file=sys.stderr)
            raise AssertionError(f"{case}: installed editing failed ({result.returncode})")
        if case in ("settings","area-settings","palette-search") or case.startswith("application-close"):
            # Start a new installed process with the original profile. Supply
            # no filenames on restart so draft and tab restoration are real.
            restart=out/"restart"
            restart.mkdir(exist_ok=True)
            env["PRETTYWRITER_TEST_DIRECTORY"]=str(restart.resolve())
            if case=="palette-search":
                restart_steps=[step("position",2,state(initial,2,8,False),anchor=8),
                               step("palette","",state(initial,2,8,False),first="copy",reportName="recent",wait=True)]
                arguments=[str(binary),"--",str(document)]
            elif case=="area-settings":
                restart_steps=[step("area-preferences","restart",dict(focus=True),wait=True),
                               step("measure-area",540,dict(focus=True),capture="after-restart")]
                arguments=[str(binary),"--",str(document)]
            elif case=="settings":
                restart_steps=[step("settings","verify",{})]
                arguments=[str(binary),"--",str(document)]
            else:
                restore="restore-on" in case
                saved_draft=restore and "save" in case
                if saved_draft: wanted={"text":"Untitled draft","tabs":3}
                elif restore: wanted={"tabs":2}
                else: wanted={"text":"","tabs":1}
                restart_steps=[step("inspect","",wanted)]
                arguments=[str(binary)]
            write_json(restart/"steps.json",restart_steps)
            with (restart/"process.log").open("w") as log:
                restarted=subprocess.run(arguments,env=env,stdout=log,stderr=subprocess.STDOUT,timeout=25)
            if restarted.returncode or not (restart/"passed").exists():
                diff=restart/"first-difference.json"
                raise AssertionError(f"{case}: restart differs: {diff.read_text() if diff.exists() else restarted.returncode}")
            checked_platform(restart, env.get("QT_QPA_PLATFORM"))
            if case=="area-settings" and env.get("XDG_CURRENT_DESKTOP")=="KDE":
                for directory in (out,restart):
                    area_sessions.verify_captions(directory,env["QT_QPA_PLATFORM"])
        if case == "assigned-shortcut":
            entries = json.loads((out/"commands.json").read_text())
            copy = next(row for row in entries if row["id"] == "copy-crumb")
            if "Ctrl+Alt+9, B" not in copy["shortcuts"]:
                raise AssertionError(f"Keyboard Shortcuts did not display both steps in the new binding. Observed {copy}")
        if case=="inventory":
            with Path(__file__).with_name("command-coverage.tsv").open() as reference:
                cases=list(csv.DictReader(reference,delimiter="\t"))
            coverage={row["command_id"]: row for row in cases}
            catalog=json.loads((out/"commands.json").read_text())
            actual={row["id"]:row["name"] for row in catalog}
            if len(coverage)!=len(cases) or len(actual)!=len(catalog):
                raise AssertionError("A command identifier occurs more than once in the application or its test inventory.")
            for row in cases:
                test=row["verification"]
                if not test or "checks identity" in test or "Independent UI case due" in test:
                    raise AssertionError(f"{row['command']} has no assigned test of its effect.")
            if actual!={ident:row["command"] for ident,row in coverage.items()}:
                raise AssertionError(f"Unmapped, missing, or renamed commands: {sorted(ident for ident in actual.keys()|coverage.keys() if actual.get(ident) != coverage.get(ident,{}).get('command'))}")
        if case in ("save-preview","live-save-preview"):
            backups = list(home.glob(NAME+".*.bak"))
            if not backups or not any(path.read_bytes()==initial.encode() for path in backups):
                raise AssertionError(f"{case}: the automatic startup backup lost the original manuscript")
            if any(path.read_bytes() not in (initial.encode(), expected.encode()) for path in backups):
                raise AssertionError(f"{case}: an unaccepted completion entered an automatic backup")
            write_json(out/"backups.json", [path.read_text() for path in backups])
        if expected is not None and document.read_bytes()!=expected.encode():
            (out/"observed.pretty.txt").write_bytes(document.read_bytes())
            raise AssertionError(f"{case}: reopened UTF-8 bytes differ")
        if picture.read_bytes()!=area_sessions.JPEG:
            raise AssertionError(f"{case}: the referenced JPEG changed")
        if companion.read_bytes()!=characters or anchor.read_bytes()!=second_manuscript.encode():
            raise AssertionError(f"{case}: companion or other manuscript changed")
        qt_platform = checked_platform(out, env.get("QT_QPA_PLATFORM"))
        print(f"{case}: {len(steps)} expected states passed on {qt_platform}",flush=True)


def location(text, offset, **expected):
    return dict(text=text, position=offset, anchor=offset, focus=True, dirty=False,
                line=text[:offset].count("\n"), caretVisible=True, **expected)


def copy_hint(phrase):
    return dict(copyHint=phrase+" copied to the clipboard.", hintPassive=True,
                hintReadable=True, hintClear=True)


def count_digits(count, warning):
    return dict(wordCount=f"Words {count}", boldDigits=warning, redDigits=warning, wordCountVisible=True)


def appearance_steps(scale):
    # The long collection title contributes no words to the first crumb.
    # Three words precede the ordinary body. Four precede the Onslaught.
    first = "The ferry runs from here to the far side of the moon//Crumb 1: Sea:" + " a"*117
    second = "Crumb 2: Onslaught #1:" + " a"*30
    address = "https://example.org/" + "coast/"*42 + "island"
    text = first + "\n" + second + "\nCrumb 3: Links: Read ◖the map◗ (" + address + ")."
    steps = []
    for width, label in ((1140, "normal"), (720, "narrow")):
        steps.append(step("resize", width, dict(windowWidth=width, displayScale=scale), wait=True))
        for pos, count, warning, caption in (
                (len(first), 120, False, "ordinary"),
                (len(first)+len(second)+1, 34, False, "onslaught")):
            expected = location(text, pos, **count_digits(count, warning))
            expected["dirty"] = bool(len(steps) > 1)
            steps.append(step("position", pos, expected,
                              capture=f"{label}-{caption}-{count}", wait=True))
            revised = text[:pos]+" b"+text[pos:]
            steps.append(step("type", " b", dict(location(revised, pos+2), dirty=True,
                              **count_digits(count+1, True)), wait=True))
            line = revised[:pos+2].split("\n")[-1].split("//")[-1]
            crumb = "Crumb 1" if caption == "ordinary" else "Crumb 2"
            steps.append(step("copy", "Ctrl+Q", dict(location(revised, pos+2), dirty=True, clipboard=line,
                              **count_digits(count+1, True), **copy_hint(crumb)),
                              capture=f"{label}-{caption}-{count+1}-hint", wait=True))
            steps.append(step("key", "Ctrl+Z", dict(location(text, pos), dirty=True,
                              **count_digits(count, False)), wait=True))
        pos = text.index("the map")+2
        steps.append(step("position", pos, dict(location(text, pos), dirty=True,
                          destination=address, linkShortened=True, statusReadable=True),
                          capture=f"{label}-destination", wait=True))
    return text, steps


def appearance_matrix(binary, output):
    failures = []
    old_scale = os.environ.get("QT_SCALE_FACTOR")
    try:
        for scale in (1, 1.25, 1.5, 2):
            for theme in ("light", "dark", "desktop"):
                name = f"{theme}-{round(100*scale)}"
                os.environ["QT_SCALE_FACTOR"] = str(scale)
                source, steps = appearance_steps(scale)
                settings = f"[editor]\nlive-save=false\ntheme={theme}\nreopen-last=false\n"
                try:
                    drive(binary, output/name, name, source, steps, source, settings)
                except (AssertionError, OSError, ValueError, subprocess.SubprocessError) as error:
                    failures.append(name)
                    print(error, file=sys.stderr)
    finally:
        if old_scale is None:
            os.environ.pop("QT_SCALE_FACTOR", None)
        else:
            os.environ["QT_SCALE_FACTOR"] = old_scale
    return failures


def editing_examples():
    """Each example has an independent result and an identifiable old failure."""
    text = "The ferry sails."
    initial = state(text, len(text), dirty=False)
    for name, owner, items in (
            ("menu-table", "", ["Insert", "Table"]),
            ("menu-links", "Insert", ["Hyperlink…", "Edit Hyperlink…"]),
            ("menu-images", "Insert", ["Image…", "Edit Image…"]),
            ("menu-divider", "Insert|Divider", ["Insert Divider…", "Change Divider Style…", "Delete Divider"]),
            ("menu-block", "Insert|Fixed-Width Block",
             ["Create Fixed-Width Block…", "Change Block Language…", "Copy Block Contents",
              "Convert Block to Regular Text", "Delete Block"]),
            ("menu-views", "Format", ["Writing View", "Pretty Text"])):
        failure = "Cannot find submenu " if "|" in owner else "Unexpected menu order in "
        yield name, text, [step("menu-order", owner, initial, items=items)], failure

    writing = dict(initial, prettyText=False)
    source = dict(initial, prettyText=True, readonly=True)
    yield "checked-writing", text, [step("checked-view", "writingView", source)], {"prettyText", "readonly"}
    enter = step("key", "Ctrl+Shift+F9", source)
    for name, action, value in (("checked-source", "checked-view", "prettyTextView"),
                                ("switch-view", "key", "Ctrl+Shift+F9")):
        yield name, text, [enter,step(action,value,writing)], {"prettyText", "readonly"}

    link = "A ◖short trip◗ (island)."
    cursor = state(link,5,dirty=False)
    place = step("position",5,cursor)
    yield "link-status", link, [step("position",5,dict(cursor,status="Link · island"))], {"status"}
    yield "edit-label", link, [place,step("inspect-link","short trip",cursor,address="island")], "Cannot edit the link text."
    picture = "Before\n● CrumbWriter.png ○\nAfter"
    block = " ━"*50+"\nFixed text.\n"+" ═"*50
    for name, text, position, status in (
            ("image-status",picture,picture.index("●"),"Image · CrumbWriter.png"),
            ("block-status",block,104,"Fixed-width block · Text")):
        wanted = dict(location(text,position),status=status)
        yield name, text, [step("position",position,wanted)], {"status"}

    crumb = "A collection//Bóci 1: Sea: At the port."
    for name, shortcut, phrase, clipboard in (
            ("copy-crumb","Ctrl+Q","Bóci 1",crumb.split("//")[1]),
            ("copy-header","Ctrl+1","Header “bóci 1”","bóci 1")):
        pos = crumb.index("port")
        original = state(crumb,pos,pos+3,dirty=False)
        after = dict(original,clipboard=clipboard,**copy_hint(phrase))
        yield name, crumb, [step("position",pos,original,anchor=pos+3),
                            step("copy",shortcut,after)], "Copy moved the caret or changed the selection."

    text, steps = appearance_steps(1)
    # Use the same 120 to 121 transition as the installed appearance test.
    # No sleeping is required for a count that updates as each word is typed.
    yield "ordinary-limit", text, [dict(item,wait=False) for item in steps[1:3]], {"boldDigits","redDigits"}


def check_examples(binary, output):
    failures = []
    for name, source, steps, _ in editing_examples():
        try:
            drive(binary, output/name, name, source, steps, source)
        except (OSError,ValueError,AssertionError,subprocess.SubprocessError) as error:
            print(error,file=sys.stderr)
            failures.append(name)
    return failures


def navigation():
    text = "─ ─ Departure\nThe red ferry returns.\nMoon 715.\nLast."
    p = text.index("red")
    end = len(text)
    steps = [step("position", 6, state(text, 6, dirty=False)),
             step("menu", "Edit|Copy Title Address",
                  dict(state(text, 6, dirty=False), clipboard=NAME+'#tit2"Departure"')),
             step("position", p, state(text, p, dirty=False)),
             step("menu", "Edit|Copy Paragraph Address",
                  dict(state(text, p, dirty=False), clipboard=NAME+'#p"The red ferry returns."'))]
    for shortcut, query, result in (("Ctrl+P", "red ferry", "red ferry"), ("Ctrl+R", "Moon [0-9]{3}", "Moon 715")):
        start = text.index(result)
        steps += [step("position", end, state(text, end, dirty=False)),
                  step("key", shortcut, state(text, end, dirty=False, focus=False), wait=True),
                  step("search", query, state(text, start, start+len(result), dirty=False, focus=False),
                       match=result, regularExpression=shortcut == "Ctrl+R", wait=True),
                  step("end-search", "", state(text, start, dirty=False), wait=True)]
    return text, steps


def assigned_shortcut():
    source = "The ferry returns."
    steps = [step("key", "Ctrl+Alt+9", state(source, len(source), dirty=False)),
             step("copy", "B", dict(state(source, len(source), dirty=False), clipboard=source,
                                    **copy_hint("Paragraph"))),
             step("inventory", "", {})]
    binding = '[editor]\nlive-save=false\nreopen-last=false\n[shortcuts]\ncopy-crumb="Ctrl+Alt+9, B"\n'
    return source, steps, binding


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("binary",type=Path)
    parser.add_argument("evidence",type=Path)
    parser.add_argument("--case",choices=("scripted","closing","inventory","generated","file-commands","settings","stale-confirmation","application-close","navigation","assigned-shortcut","appearance","literal","literal-appearance","area","area-appearance","rendering","rendering-appearance","displays","commands","menus","menu-sequences","menu-appearance","all"),default="all")
    parser.add_argument("--seed",type=int,default=None)
    parser.add_argument("--operations",type=int,default=20)
    parser.add_argument("--replay",type=Path)
    args=parser.parse_args()
    binary=args.binary.resolve()
    if args.case == "displays":
        area_sessions.displays(sys.modules[__name__],binary,args.evidence)
        return 0
    cases={"scripted":scripted,"closing":closing,"file-commands":file_commands,"settings":settings,"stale-confirmation":stale_confirmation,"inventory":lambda:([step("inventory","",{})],BEGIN)}
    errors=[]
    if args.case=="menu-sequences" or (args.case in ("all","generated") and not args.replay):
        seed = args.seed if args.seed is not None else random.SystemRandom().getrandbits(63)
        try:
            menu_sessions.generated(sys.modules[__name__],binary,args.evidence/"menu-sequences",
                                    seed,args.operations,args.replay)
        except (OSError,ValueError,AssertionError,subprocess.SubprocessError) as error:
            print(error,file=sys.stderr)
            errors.append("menu-sequences")
    if args.case in ("all","menus"):
        errors.extend(menu_sessions.run(sys.modules[__name__],binary,args.evidence/"menus"))
    if args.case in ("appearance","menu-appearance"):
        errors.extend(menu_sessions.appearance(sys.modules[__name__],binary,args.evidence/"menu-appearance"))
    if args.case in ("all", "rendering") or (args.case=="generated" and not args.replay):
        render_seed = args.seed if args.seed is not None else random.SystemRandom().getrandbits(63)
        errors.extend(rendering_sessions.run(sys.modules[__name__],binary,args.evidence/"rendering",
                                             render_seed,args.operations,args.case=="generated"))
    if args.case in ("appearance", "rendering-appearance"):
        errors.extend(rendering_sessions.appearance(sys.modules[__name__],binary,args.evidence/"rendering-appearance"))
    if args.case in ("appearance", "area-appearance"):
        errors.extend(area_sessions.appearance(sys.modules[__name__],binary,args.evidence/"area-appearance"))
    if args.case in ("all", "area"):
        errors.extend(area_sessions.run(sys.modules[__name__],binary,args.evidence/"area",args.seed or 7801,args.operations))
    if args.case in ("appearance","literal-appearance"):
        if args.case=="appearance":errors.extend(appearance_matrix(binary, args.evidence/"appearance"))
        errors.extend(literal_sessions.appearance(sys.modules[__name__],binary,args.evidence/"literal-appearance"))
        return int(bool(errors))
    if args.case in ("all","literal"):
        errors.extend(literal_sessions.run(sys.modules[__name__],binary,args.evidence/"literal",args.seed or 5659,args.operations))
    if args.case in ("commands","all"):
        errors.extend(check_examples(binary, args.evidence/"commands"))
    for name in ("navigation", "assigned-shortcut"):
        if args.case not in ("all", name):
            continue
        try:
            if name == "navigation":
                source, steps = navigation()
                drive(binary, args.evidence/name, name, source, steps, source)
            else:
                source, steps, config = assigned_shortcut()
                drive(binary, args.evidence/name, name, source, steps, source, config)
        except (OSError,ValueError,AssertionError,subprocess.SubprocessError) as error:
            print(error,file=sys.stderr); errors.append(name)
    for name,factory in cases.items():
        if args.case not in ("all",name): continue
        try:
            steps,expected=factory()
            drive(binary,args.evidence/name,name,BEGIN,steps,expected)
        except (OSError,ValueError,AssertionError,subprocess.SubprocessError) as error:
            print(error,file=sys.stderr); errors.append(name)
    if args.case in ("all","application-close"):
        for restore in (False,True):
            for live in (False,True):
                for choice in ("Save and Close","Discard and Close"):
                    case=f"application-close-{'restore-on' if restore else 'restore-off'}-live-{int(live)}-{'save' if choice.startswith('Save') else 'discard'}"
                    try:
                        steps,expected=application_close(restore,live,choice,window=live)
                        # A long live interval leaves the confirmation data
                        # dirty while keeping automatic saving enabled.
                        config=f"[editor]\nlive-save={str(live).lower()}\nsave-delay=600\nreopen-last={str(restore).lower()}\n"
                        drive(binary,args.evidence/case,case,BEGIN,steps,expected,config)
                    except (OSError,ValueError,AssertionError,subprocess.SubprocessError) as error:
                        print(error,file=sys.stderr);errors.append(case)
    if args.case in ("all","generated"):
        try:
            seed=args.seed if args.seed is not None else random.SystemRandom().getrandbits(63)
            run_generated(binary,args.evidence/"generated",seed,args.operations,args.replay)
            if args.case=="generated" and not args.replay:
                name,initial,steps,result=area_sessions.generated(sys.modules[__name__],seed,args.operations)
                directory=args.evidence/name
                directory.mkdir(parents=True,exist_ok=True)
                write_json(directory/"seed.json",{"seed":seed,"operations":args.operations})
                drive(binary,directory,name,initial,steps,result,area_sessions.CONFIG)
                name,initial,steps,result,configuration=literal_sessions.generated(sys.modules[__name__],seed,args.operations)
                directory=args.evidence/name
                directory.mkdir(parents=True,exist_ok=True)
                write_json(directory/"seed.json",{"seed":seed,"operations":args.operations})
                drive(binary,directory,name,initial,steps,result,configuration)
        except (OSError,ValueError,AssertionError,subprocess.SubprocessError) as error:
            print(error,file=sys.stderr); errors.append("generated")
    return int(bool(errors))


if __name__=="__main__":
    sys.exit(main())
