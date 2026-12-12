"""Manuscript and screen expectations for the installed editor, independent of its parser."""
import base64
import json
import os
import random
import re
import subprocess
import sys

# A solid pink JPEG, 96 by 64 pixels. Matching a known color lets the driver
# click the painted picture without asking the application where it put it.
JPEG = base64.b64decode(
    "/9j/4AAQSkZJRgABAQAAAQABAAD/2wBDAAEBAQEBAQEBAQEBAQECAgMCAgICAgQDAwIDBQQFBQUEBAQFBgcGBQUHBgQEBgkGBwgICAgIBQYJCgkICgcICAj/"
    "2wBDAQEBAQICAgQCAgQIBQQFCAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAj/wAARCABAAGADASIAAhEBAxEB/"
    "8QAFQABAQAAAAAAAAAAAAAAAAAAAAn/xAAUEAEAAAAAAAAAAAAAAAAAAAAA/8QAFgEBAQEAAAAAAAAAAAAAAAAAAAgK/8QAFBEBAAAAAAAAAAAAAAAAAAAAAP/"
    "aAAwDAQACEQMRAD8AnuAsBs4AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAf/Z")
IMAGE = "● CrumbWriter.jpg ○"
MISSING = "● Absent.jpg ○"
CONFIG = "[editor]\nlive-save=false\nreopen-last=false\nauto-blank-after-paragraph=true\n"
TITLE = "━ The moon ferry ━"
PROSE = "The ferry returns to port with the tide. " * 5 + "End."
ERRORS = (OSError, ValueError, AssertionError, subprocess.SubprocessError)


def selected(driver, text, dirty=False, reference=IMAGE, occurrence=0):
    start = text.index(reference) if occurrence == 0 else text.rindex(reference)
    return dict(driver.state(text, start + len(reference), start, dirty=dirty),
                status="Image · " + reference[2:-2], horizontalScroll=0)


def at(driver, text, position, dirty=False, raw=False):
    return dict(driver.state(text, position, dirty=dirty, readonly=raw), horizontalScroll=0,
                prettyText=raw, caretVisible=True)


def save_and_reopen(driver, text, position):
    step = driver.step
    return [step("menu", "File|Save", at(driver, text, position), wait=True),
            step("menu", "Window|Close tab", at(driver, "Anchor", 6), wait=True),
            step("menu", "Window|Reopen closed tab", at(driver, text, position), wait=True)]


def picture_offset(driver):
    # A stored source offset may land inside a reference when the manuscript
    # reopens. Writing View places the caret after the entire object.
    source = "Before\n● CrumbWriter.png ○\nAfter"
    wanted = dict(at(driver,source,source.index("○")+1),status="Image · CrumbWriter.png")
    return "picture-offset",source,[driver.step("position",8,wanted,capture="after-reference")]


def witnesses(driver):
    step = driver.step
    name, prior, steps = picture_offset(driver)
    yield name, prior, steps, CONFIG, "position"
    source = "A\n" + IMAGE + "\nB"
    yield "select-picture", source, [
        step("picture", "click", selected(driver, source), capture="selected-picture")], CONFIG, "position"
    # The image must still be an object when it was inserted through the dialog.
    yield "insert-picture", "A\n\nB", [
        step("position", 2, at(driver, "A\n\nB", 2)),
        step("picture", "insert", selected(driver, source, True), capture="inserted-picture", wait=True)], CONFIG, "anchor"
    # Start both builds with the identical source range selected. This
    # isolates each keystroke even though the old click already failed.
    end = 2 + len(IMAGE)
    select = step("position", end, selected(driver,source), anchor=2)
    yield "up-from-picture", source, [select,step("key","Up",at(driver,source,0),
                capture="previous-line")], CONFIG, "line"
    yield "down-onto-picture", source, [step("position",0,at(driver,source,0)),
        step("key","Down",selected(driver,source),capture="picture-line")], CONFIG, "position"
    for name, action, value, inserted in (("type", "type", "e", "e"),
            ("paste", "paste", "eeee", "eeee"), ("enter", "key", "Return", "")):
        result = source[:end]+"\n"+inserted+"\nB"
        yield name+"-below-picture", source, [select,
            step(action,value,at(driver,result,end+1+len(inserted),True),capture="below")], CONFIG, "text"
    yield "fit-writing-area", PROSE, [
        step("key", "F9", dict(focus=True)), step("key", "Shift+F9", dict(focus=True)),
        step("resize", 1600, dict(windowWidth=1600), wait=True),
        step("measure-area", 960, dict(focus=True), capture="fitted-text")], CONFIG, "The writing area has the wrong width or margins."
    yield "end-of-manuscript", "Harbor\n\n", [
        step("measure-end", "main", dict(focus=True), capture="marker")], CONFIG, "The end marker has no accessible label."
    yield "settings-caption", TITLE, [
        step("area-preferences", "caption", dict(focus=True), capture="settings")], CONFIG, "The Settings caption repeats the application name."


def pictures(driver):
    step = driver.step
    name, text, steps = picture_offset(driver)
    yield name, text, steps, text
    initial = "A\n\nB"
    source = "A\n" + IMAGE + "\nB"
    below = source.index("\nB") + 1
    empty = source[:below] + "\nB"
    after = source[:below] + "eeee\nB"
    steps = [step("position", 2, at(driver, initial, 2)),
             step("picture", "insert", selected(driver, source, True), capture="inserted", wait=True),
             step("key", "Up", at(driver, source, 0, True)),
             step("key", "Left", at(driver, source, 0, True)),
             step("key", "Down", selected(driver, source, True), capture="after-arrows"),
             step("key", "Down", at(driver, source, below, True)),
             step("key", "Down", at(driver, source, below, True)),
             step("key", "Up", selected(driver, source, True)),
             step("key", "Left", at(driver, source, 2, True)),
             step("key", "Right", at(driver, source, below - 1, True)),
             step("key", "Left", at(driver, source, 2, True)),
             step("picture", "click", selected(driver, source, True)),
             step("picture", "double-click", selected(driver, source, True), wait=True),
             step("key", "Return", at(driver, empty, below, True))]
    for count in range(1, 5):
        steps.append(step("type", "e", at(driver, source[:below] + "e"*count + "\nB", below+count, True)))
    steps += [step("key", "Ctrl+Shift+F9", at(driver, after, below+4, True, True), capture="source"),
              step("key", "Ctrl+Shift+F9", at(driver, after, below+4, True)),
              step("key", "Ctrl+Z", at(driver, empty, below, True)),
              step("key", "Ctrl+Shift+Z", at(driver, after, below+4, True))]
    yield "insert-and-navigate", initial, steps + save_and_reopen(driver, after, below+4), after

    for op, value in (("type", "eeee"), ("paste", "Manuscript")):
        result = source[:below] + value + "\nB"
        position = below+len(value)
        steps = [step("picture", "click", selected(driver, source)),
                 step(op, value, at(driver, result, position, True), capture="below"),
                 step("key", "Ctrl+Z", selected(driver, source, True)),
                 step("key", "Ctrl+Shift+Z", at(driver, result, position, True))]
        yield "direct-"+op, source, steps + save_and_reopen(driver, result, position), result

    for key in ("Del", "Backspace"):
        steps = [step("picture", "click", selected(driver, source)),
                 step("key", key, at(driver, initial, 2, True)),
                 step("key", "Ctrl+Z", selected(driver, source, True)),
                 step("picture", "click", selected(driver, source, True), capture="restored")]
        yield "remove-"+key, source, steps, source

    sequence = IMAGE+"\n"+IMAGE+"\n\nX"
    second = selected(driver, sequence, occurrence=1)
    first = selected(driver, sequence)
    blank = sequence.index("\n\n")+1
    steps = [step("position", len(sequence)-1, at(driver, sequence, len(sequence)-1)),
             step("key", "Up", at(driver, sequence, blank)),
             step("key", "Up", second), step("key", "Up", first), step("key", "Up", first),
             step("key", "Down", second), step("key", "Down", at(driver, sequence, blank))]
    yield "neighboring-pictures", sequence, steps, sequence
    missing = "A\n"+MISSING+"\nB"
    yield "missing-picture", missing, [
        step("position", 0, at(driver, missing, 0)),
        step("key", "Down", selected(driver, missing, reference=MISSING), capture="missing-placeholder"),
        step("key", "Del", at(driver, initial, 2, True)),
        step("key", "Ctrl+Z", selected(driver, missing, True, reference=MISSING))], missing

    for mode, prefix, suffix in (("suffix", "", "eeee"), ("both", "before", "after"),
                                 ("crumb", "Book//Crumb 1: Harbor: before", "after")):
        mixed = prefix + IMAGE + suffix
        start, end = len(prefix), len(prefix)+len(IMAGE)
        marked = mixed[:end]+"z"+suffix
        steps = [step("picture", "click", selected(driver, mixed)),
                 step("key", "Left", at(driver, mixed, start)),
                 step("key", "Right", at(driver, mixed, end)),
                 step("key", "Left", at(driver, mixed, start)),
                 step("type", "y", at(driver, prefix+"y"+IMAGE+suffix, start+1, True)),
                 step("key", "Ctrl+Z", at(driver, mixed, start, True)),
                 step("picture", "click", selected(driver, mixed, True)),
                 step("type", "z", at(driver, marked, end+1, True), capture="in-paragraph")]
        if mode == "crumb":
            new = marked+"\nCrumb 2: : "
            steps.append(step("key", "Ctrl+N", at(driver, new, len(new), True)))
            marked, end = new, len(new)-1
        steps.extend(save_and_reopen(driver, marked, end+1))
        if mode != "crumb":
            # Repeat the same close after reopening with the caret beside
            # the picture. The second close has no pending save.
            steps.extend([step("menu", "Window|Close tab", at(driver, "Anchor", 6), wait=True),
                          step("menu", "Window|Reopen closed tab", at(driver, marked, end+1), wait=True)])
        yield "existing-"+mode, mixed, steps, marked

    width = len(IMAGE)+2
    top, bottom = "┌"+"─"*width+"┬──────┐", "└"+"─"*width+"┴──────┘"
    row = "│ "+IMAGE+" │ Port │"
    table = "\n".join(("A", top, row, bottom, "B"))
    next_line = "│ tide"+" "*(width-5)+"│      │"
    result = "\n".join(("A", top, row, next_line, bottom, "B"))
    offset = result.index("tide")+4
    steps = [step("picture", "click", selected(driver, table), capture="cell"),
             step("paste", "tide", at(driver, result, offset, True), capture="new-cell-paragraph"),
             step("key", "Ctrl+Z", selected(driver, table, True)),
             step("key", "Ctrl+Shift+Z", at(driver, result, offset, True))]
    # Qt normalizes nonbreaking spaces when the driver calls toPlainText().
    # Pretty Text uses U+00A0 to mark a new paragraph within the cell on disk.
    saved = result.replace("│ tide", "│\u00a0tide")
    yield "picture-in-cell", table, steps+save_and_reopen(driver, result, offset), saved


def generated(driver, seed, count):
    """A single atomic picture with independent editable words on either side."""
    rng = random.Random(seed)
    before, after = "deck", "port"
    initial = before+IMAGE+after
    steps = []
    dirty = False
    for _ in range(count):
        source = before+IMAGE+after
        steps.append(driver.step("picture", "click", selected(driver, source, dirty)))
        left = bool(rng.getrandbits(1))
        cursor = len(before)+(0 if left else len(IMAGE))
        steps.append(driver.step("key", "Left" if left else "Right", at(driver, source, cursor, dirty)))
        if rng.randrange(4):
            cursor = len(before)+(len(IMAGE) if left else 0)
            steps.append(driver.step("key", "Right" if left else "Left", at(driver, source, cursor, dirty)))
            left = not left
        token = rng.choice("abcdef")
        if left: before += token
        else: after = token + after
        dirty = True
        steps.append(driver.step(rng.choice(("paste", "type")), token,
                                 at(driver, before+IMAGE+after, cursor+1, dirty)))
    source = before + IMAGE + after
    steps.append(driver.step("menu", "File|Save", at(driver, source, cursor+1), wait=True))
    return "generated-pictures", initial, steps, source



def navigation(driver, expected, visible):
    # Check the panel and keyboard focus together before sending another key.
    return driver.step("key", "F9", dict(expected, navigationVisible=visible), wait=True)


def sidebar(driver, binary, out):
    failures = []
    previous = os.environ.get("QT_SCALE_FACTOR")
    try:
        for scale in (1,1.5):
            os.environ["QT_SCALE_FACTOR"] = str(scale)
            for mode in ("generic","crumb"):
                prefix = "" if mode=="generic" else "Harbor//Crumb 1: Tide: "
                source = prefix+"The ferry returns to port. "*5+"harbor"
                point = source.index("harbor")+2
                name = f"{mode}-sidebar-{round(scale*100)}"
                step = driver.step
                text = source
                steps = [step("position", 0, at(driver, text, 0)),
                         navigation(driver, at(driver, text, 0), False),
                         step("key","Shift+F9",dict(at(driver, text, 0), synonymsVisible=False),wait=True),
                         step("resize",1140,dict(at(driver, text, 0),windowWidth=1140,displayScale=scale),wait=True),
                         step("measure-area",960,at(driver, text, 0),capture="wide"),
                         step("resize",750,dict(at(driver, text, 0),windowWidth=750,displayScale=scale),
                              tiled=True,wait=True),
                         step("measure-area",960,at(driver, text, 0),capture="tiled")]
                for raw in (False,True):
                    if raw:
                        steps.append(step("key","Ctrl+Shift+F9",at(driver, text, point, True, True)))
                        steps.append(step("menu","Format|Edit Pretty Text",
                                          dict(at(driver, text, point, True, True),readonly=False)))
                    expected = dict(at(driver, text, point if raw else 0, raw, raw),readonly=False)
                    steps.append(navigation(driver, expected, True))
                    steps.append(step("measure-area",960,expected,capture=f"with-panel-{int(raw)}"))
                    steps.append(step("click-wrapped",point,dict(at(driver,text,point,raw,raw),readonly=False)))
                    text=text[:point]+"x"+text[point:]
                    point += 1
                    edited = dict(at(driver,text,point,True,raw),readonly=False)
                    steps.extend([step("type","x",edited,atFocus=True),
                                  navigation(driver, edited, False),
                                  navigation(driver, edited, True)])
                    # Without clicking again, type through the current focus widget.
                    text=text[:point]+"y"+text[point:]
                    point += 1
                    edited = dict(at(driver,text,point,True,raw),readonly=False)
                    steps.extend([step("type","y",edited,atFocus=True),
                                  navigation(driver, edited, False),
                                  step("measure-end",f"panel-{int(raw)}",edited,capture=f"after-edit-{int(raw)}")])
                steps.append(step("key","Ctrl+Shift+F9",at(driver,text,point,True)))
                steps.extend(save_and_reopen(driver,text,point))
                try: driver.drive(binary,out/name,name,source,steps,text,CONFIG)
                except ERRORS as exc:
                    print(exc,file=sys.stderr)
                    failures.append(name)
    finally:
        if previous is None:os.environ.pop("QT_SCALE_FACTOR",None)
        else:os.environ["QT_SCALE_FACTOR"]=previous
    return failures


def displays(driver, binary, out):
    """Move one open manuscript between virtual X screens and back."""
    width = len(IMAGE)+2
    lines = [PROSE, driver.literal_sessions.JS, "A line of literal writing. "*10, "", "End of block.",
             driver.literal_sessions.CLOSE, "┌"+"─"*width+"┬──────┐", "│ "+IMAGE+" │ Port │",
             "└"+"─"*width+"┴──────┘", "After the table."]
    text = "\n".join(lines)
    first = at(driver, text, 0)
    step = driver.step
    steps = [step("position", 0, first), navigation(driver, first, False),
             step("key", "Shift+F9", dict(first, synonymsVisible=False), wait=True)]
    selection = dict(at(driver, text, 14), anchor=4)
    point = PROSE.index("End.")+1
    body = text.index(lines[2])
    for screen, scale, pixels, tag in [(0,1,1140,"first"), (1,1.5,750,"second"), (0,1,1140,"return")]:
        steps.extend([
            step("position", 14, selection, anchor=4),
            step("move-to-display", screen, dict(selection, displayIndex=screen, windowWidth=pixels,
                 displayScale=scale, viewportScale=scale), width=pixels, wait=True, capture=tag+"-selection"),
            step("measure-area", 960, selection, capture=tag),
            step("click-wrapped", point, at(driver, text, point)),
            step("copy", "Ctrl+Q", dict(at(driver, text, point), clipboard=PROSE,
                 **driver.copy_hint("Paragraph")), capture=tag+"-hint"),
            step("inspect-block-rule", 2, dict(at(driver, text, body), blockStatus="Fixed-width block · JavaScript"),
                 capture=tag+"-block"),
            step("picture", "click", selected(driver, text), capture=tag+"-cell", outline=True),
            step("position", 0, first),
            step("measure-end", tag, first, capture=tag+"-end"),
        ])
    edited = text[:point]+"x"+text[point:]
    steps.extend([step("click-wrapped", point, at(driver, text, point)),
                  step("type", "x", at(driver, edited, point+1, True))])
    steps.extend(save_and_reopen(driver, edited, point+1))
    driver.drive(binary, out/"displays", "displays", text, steps, edited, CONFIG)


def run(driver, binary, out, seed, count):
    failures = sidebar(driver, binary, out)
    tests = list(pictures(driver)) + [generated(driver, seed, count)]
    settings = [driver.step("resize",1140,dict(windowWidth=1140),wait=True),
                driver.step("area-preferences", "apply", dict(focus=True), wait=True),
                driver.step("measure-area", 540, dict(focus=True), capture="changed")]
    tests.append(("area-settings", TITLE, settings, TITLE))
    for case, source, steps, expected in tests:
        try:
            directory = out/case
            directory.mkdir(parents=True, exist_ok=True)
            if case.startswith("generated"):
                driver.write_json(directory/"seed.json", {"seed":seed, "operations":count})
            driver.drive(binary, directory, case, source, steps, expected, CONFIG)
        except ERRORS as exc:
            print(exc, file=sys.stderr)
            failures.append(case)
    return failures


def appearance(driver, binary, out):
    failures = []
    previous = os.environ.get("QT_SCALE_FACTOR")
    source = "Harbor\n"+IMAGE+"\nLast paragraph.\n\n"
    try:
        for scale in (1, 1.25, 1.5, 2):
            os.environ["QT_SCALE_FACTOR"] = str(scale)
            for theme in ("light", "dark", "desktop"):
                case = f"{theme}-{round(scale*100)}"
                steps = []
                for width, size in ((1140, "normal"), (720, "narrow")):
                    steps.extend([driver.step("resize", width, dict(windowWidth=width, displayScale=scale), wait=True),
                                  driver.step("measure-area", 960, dict(focus=True), capture=size),
                                  driver.step("position", 0, at(driver, source, 0)),
                                  driver.step("picture", "click", selected(driver, source),
                                              capture=size+"-selection", outline=True),
                                  driver.step("position", 0, at(driver, source, 0)),
                                  driver.step("measure-end", size, at(driver, source, 0), capture=size+"-end"),
                                  driver.step("key", "Ctrl+Shift+F9", at(driver, source, 0, raw=True)),
                                  driver.step("measure-end", size+"-raw", at(driver, source, 0, raw=True),
                                              capture=size+"-raw"),
                                  driver.step("key", "Ctrl+Shift+F9", at(driver, source, 0))])
                try: driver.drive(binary, out/case, case, source, steps, source, CONFIG+f"theme={theme}\n")
                except ERRORS as exc:
                    print(exc, file=sys.stderr)
                    failures.append(case)
    finally:
        if previous is None:os.environ.pop("QT_SCALE_FACTOR", None)
        else:os.environ["QT_SCALE_FACTOR"] = previous
    return failures


def decode_caption(data):
    # xprop may emit UTF-8 bytes as individual octal or hexadecimal escapes.
    def unescape(match):
        return bytes([int(match[1],16) if match[1] else int(match[2],8)])
    return re.sub(rb"\\(?:x([0-9a-fA-F]{2})|([0-7]{3}))",unescape,data).decode("utf-8", errors="replace")


def verify_captions(directory, platform):
    if platform == "wayland":
        lines = decode_caption((directory/"process.log").read_bytes()).splitlines()
        titles = [line.split('set_title("')[1].split('")')[0] for line in lines
                  if 'set_title("Settings' in line]
    else:
        titles = [decode_caption(path.read_bytes()).partition('"')[2].partition('"')[0]
                  for path in directory.glob("*-title.txt")]
    (directory/"native-captions.json").write_text(json.dumps(titles, ensure_ascii=False, indent=2))
    if len(list(directory.glob("*-desktop.png")))!=4 or not titles:
        raise AssertionError(f"Missing decorated Settings windows or native titles on {platform}")
    if not all(t.startswith("Settings") and t.count("Pretty Writer™")==1 for t in titles):
        raise AssertionError(f"Unexpected native Settings titles on {platform}: {titles}")
