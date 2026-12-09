"""Drive one installed executable and compare observations with independent fixtures."""
import argparse
import csv
import json
import os
from pathlib import Path
import platform
import random
import subprocess
import sys
import tempfile

TABLE = "┌──────┐\n│ Seed │\n└──────┘"
BEGIN = "Moon\n" + TABLE + "\nFin\n\n"
COMPANION = "Cèlia, the pilot\n".encode()
NAME = "La lluna – port.pretty.txt"


def state(text, position, anchor=None, dirty=True, focus=True, readonly=False):
    return dict(text=text, position=position, anchor=position if anchor is None else anchor,
                focus=focus, dirty=dirty, line=text[:position].count("\n"), scroll=0, readonly=readonly)


def step(action, value, expect, **options):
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
    text = text.replace("Moonlit", "Llum", 1)
    add("paste", "Llum", 4)
    text = text.replace("Llum", "Moonlit", 1)
    add("menu", "Edit|Undo", 7)
    text = text.replace("Moonlit", "Llum", 1)
    add("menu", "Edit|Redo", 4)
    s.append(step("menu", "View|Pretty Text", state(text, 4, readonly=True)))
    add("menu", "View|Writing View", 4)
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


def closing():
    # Keep one named tab beside the test manuscript so tab close and reopen
    # exercise the installed writer without ending its process.
    s=[step("key","Ctrl+PgUp",state(BEGIN,0,dirty=False)),
       step("type","New",state("New"+BEGIN,3))]
    for answer in ("Keep Editing","Escape","Window close"):
        s += [step("menu","Window|Close tab",dict(dirty=True, text="New"+BEGIN, focus=False),
                   capture="unsaved-changes" if answer == "Keep Editing" else None),
              step("confirm",answer,state("New"+BEGIN,3),wait=True)]
    s += [step("menu","Window|Close tab",dict(dirty=True, text="New"+BEGIN, focus=False)),
          step("confirm","Discard and Close",state("Anchor",6,dirty=False),wait=True),
          step("menu","Window|Reopen closed tab",state(BEGIN,3,dirty=False),wait=True),
          step("key","Ctrl+PgUp",state(BEGIN,0,dirty=False)),
          step("type","Kept",state("Kept"+BEGIN,4)),
          step("menu","Window|Close tab",dict(dirty=True, text="Kept"+BEGIN, focus=False)),
          step("confirm","Save and Close",state("Anchor",6,dirty=False),wait=True),
          step("menu","Window|Reopen closed tab",state("Kept"+BEGIN,4,dirty=False),wait=True)]
    return s, "Kept"+BEGIN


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
        if kind == "select-paste" and position < len(text):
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
        (rng.choice(("type","paste","select-paste","backspace","delete")), rng.randrange(100),
         rng.choice(("x","port","elm","z","oak"))) for _ in range(count)]
    out.mkdir(parents=True, exist_ok=True)
    write_json(out/"seed.json", {"seed":seed,"operations":len(operations)})
    write_json(out/"operations.json", operations)
    def attempt(directory, trial):
        steps, expected = generated("Tide", trial)
        drive(binary, directory, "generated", "Tide", steps, expected)
    try:
        attempt(out, operations)
    except AssertionError:
        # Keep precisely the original discrepancy while reducing the sequence.
        def signature(path):
            f = path/"first-difference.json"
            if not f.is_file(): return None
            diff=json.loads(f.read_text())
            expected, actual=diff["action"]["expect"],diff["observed"]
            return diff["action"]["action"], diff["action"]["value"], sorted(k for k in expected if expected[k]!=actual.get(k))
        wanted=signature(out)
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
                        if wanted is not None and signature(Path(temp)) == wanted:
                            smallest=trial; reduced=True; break
            if not reduced: chunk//=2
        write_json(out/"minimal-operations.json",smallest)
        raise


def write_json(path, data):
    path.write_text(json.dumps(data, ensure_ascii=False, indent=2)+"\n", encoding="utf-8")


def drive(binary, out, case, initial, steps, expected, config="[editor]\nlive-save=false\nreopen-last=false\n"):
    out.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="prettywriter-check-") as temp:
        home=Path(temp)
        settings=home/"config"/"prettywriter"/"settings.ini"
        settings.parent.mkdir(parents=True)
        settings.write_text(config)
        document=home/NAME
        document.write_bytes(initial.encode())
        companion=home/NAME.replace(".txt",".characters.txt")
        companion.write_bytes(COMPANION)
        anchor=home/"Anchor.pretty.txt"
        anchor.write_text("Anchor")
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
                 QT_QPA_GENERIC_PLUGINS="prettywriter-regression", PRETTYWRITER_TEST_DIRECTORY=str(out.resolve()))
        command=[str(binary), "--", str(anchor), str(document)]
        version=subprocess.check_output([str(binary),"--version"],env=env,text=True).strip()
        write_json(out/"environment.json", {"case":case,"application":version,"kernel":platform.uname()._asdict(),
                   "commit":os.environ.get("PRETTYWRITER_SOURCE_COMMIT",os.environ.get("GITHUB_SHA","")),
                   "platform":env.get("QT_QPA_PLATFORM"),"desktop":env.get("XDG_CURRENT_DESKTOP"),
                   "scale":env.get("QT_SCALE_FACTOR","1")})
        with (out/"process.log").open("w") as log:
            result=subprocess.run(command,stdout=log,stderr=subprocess.STDOUT,env=env,timeout=max(40,len(steps)*.2+20))
        if result.returncode or not (out/"passed").exists():
            location=out/"first-difference.json"
            if location.exists(): print(location.read_text(),file=sys.stderr)
            else: print((out/"process.log").read_text()[-2400:], file=sys.stderr)
            raise AssertionError(f"{case}: installed editing failed ({result.returncode})")
        if case=="inventory":
            with Path(__file__).with_name("command-coverage.tsv").open() as reference:
                coverage={row["command_id"]: row for row in csv.DictReader(reference,delimiter="\t")}
            actual={row["id"]:row["name"] for row in json.loads((out/"commands.json").read_text())}
            if actual!={ident:row["command"] for ident,row in coverage.items()}:
                raise AssertionError(f"Unmapped, missing, or renamed commands: {sorted(ident for ident in actual.keys()|coverage.keys() if actual.get(ident) != coverage.get(ident,{}).get('command'))}")
        if expected is not None and document.read_bytes()!=expected.encode():
            (out/"observed.pretty.txt").write_bytes(document.read_bytes())
            raise AssertionError(f"{case}: reopened UTF-8 bytes differ")
        if companion.read_bytes()!=COMPANION or anchor.read_bytes()!=b"Anchor":
            raise AssertionError(f"{case}: companion or other manuscript changed")
        print(f"{case}: {len(steps)} expected states passed on {env.get('QT_QPA_PLATFORM')}",flush=True)


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("binary",type=Path)
    parser.add_argument("evidence",type=Path)
    parser.add_argument("--case",choices=("scripted","closing","inventory","generated","all"),default="all")
    parser.add_argument("--seed",type=int,default=None)
    parser.add_argument("--operations",type=int,default=20)
    parser.add_argument("--replay",type=Path)
    args=parser.parse_args()
    binary=args.binary.resolve()
    cases={"scripted":scripted,"closing":closing,"inventory":lambda:([step("inventory","",{})],BEGIN)}
    errors=[]
    for name,factory in cases.items():
        if args.case not in ("all",name): continue
        try:
            steps,expected=factory()
            drive(binary,args.evidence/name,name,BEGIN,steps,expected)
        except (OSError,ValueError,AssertionError,subprocess.SubprocessError) as error:
            print(error,file=sys.stderr); errors.append(name)
    if args.case in ("all","generated"):
        try: run_generated(binary,args.evidence/"generated",args.seed if args.seed is not None else random.SystemRandom().getrandbits(63),args.operations,args.replay)
        except (OSError,ValueError,AssertionError,subprocess.SubprocessError) as error:
            print(error,file=sys.stderr); errors.append("generated")
    return int(bool(errors))


if __name__=="__main__":
    sys.exit(main())
