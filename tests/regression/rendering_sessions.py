"""Measure accepted letters, suggested letters and the footer in the installed application."""
from pathlib import Path
import json
import os
import random
import subprocess
import sys

INCOMING = "8ae7257f31a93f3431b7514a752027be86025982"
NAMES = "María\nأميرتنا\nWaterfrontHarborMasterOfTheMarshesAndTheManyIslands\n".encode()
SETTINGS = """[editor]
live-save=false
reopen-last=false
spell-check=false
characters-underline=off
recurring-underline=off
font-family=Noto Serif
font-size=14
maximum-writing-width=352
use-title-font=true
title-font-family=DejaVu Serif
auto-blank-after-list-item=false
"""
ERRORS = (AssertionError, OSError, ValueError, subprocess.SubprocessError)


def at(driver, text, position, dirty=True):
    return dict(driver.state(text, position, dirty=dirty), horizontalScroll=0, topLine=0, caretVisible=True)


def table(content):
    # Hold the column widths fixed. Replacing cell padding keeps the expected
    # source independent of the application's table serializer.
    width = 45
    return ("┌" + "─"*width + "┬" + "─"*33 + "┐\n│ " + content.ljust(width-1) +
            "│ " + "Pier".ljust(32) + "│\n└" + "─"*width + "┴" + "─"*33 + "┘")


def pixels(driver, group, scale, incoming=False, fallback=False):
    ship = "● (<,~) CrumbWriter.jpg ○"
    normal = [("end", "Ma"), ("comma", "Ma, in port"), ("bold", "◂Ma▸"),
              ("italics", "◃Ma▹"), ("title", "─ ─ ◃The moon ferry takes a long way home with Ma▹"),
              ("rtl", "أم"), ("wrapped", "Wa")]
    images = [("paragraph", ship+"Ma,"), ("cell", table("Ma,")),
              ("illustrated-cell", table(ship+"Ma,"))]
    cases = images if group == "pictures" else normal
    if incoming or fallback or group=="corrected":
        cases = cases[:1]
    fixtures = [source for _, source in cases] + ["1. Port"]
    original = "\n".join(fixtures)
    end = len(original)
    step = driver.step
    steps = [step("position", 0, at(driver,original,0,False)),
             step("resize", 1140, dict(at(driver, original, 0, False), windowWidth=1140,
                                       displayScale=scale), wait=True,tiled=True),
             step("position", end, at(driver,original,end,False))]
    if fallback:
        steps.append(step("duplicate-colors", "", at(driver, original, end, False)))
    text = original + "\n"
    steps += [step("key", "Return", at(driver, text, end+1)), step("list-ink", "", at(driver, text, end+1)),
              step("key", "Esc", at(driver, text, end+1))]
    start = 0
    for name, source in cases:
        full = {"wrapped": "WaterfrontHarborMasterOfTheMarshesAndTheManyIslands", "rtl": "أميرتنا"}.get(name, "María")
        prefix = full[:2]
        position = start + source.index(prefix) + 2
        steps.append(step("position", position, at(driver, text, position)))
        for action, value, suffix in (("type", full[2], full[2]), ("key", "F5", full[3:])):
            trim = len(suffix) if name.endswith("cell") else 0
            revised = source.replace(prefix, prefix + suffix, 1)
            if trim:
                revised = revised.replace(" " * trim + "│", "│", 1)
            text = text[:start] + revised + text[start+len(source):]
            prefix += suffix
            source = revised
            position += len(suffix)
            expected = at(driver, text, position)
            steps.append(step(action, value, expected))
            steps.append(step("completion-pixels", name, expected, before=action=="type",
                              incoming=incoming, wrap=name=="wrapped", fallback=fallback, samePaper=name=="end"))
        start += len(source) + 1
    return original, steps


def examples(driver):
    step = driver.step
    source = "Ma,"
    prefix = at(driver,"Mar,",3)
    accepted = at(driver,"María,",5)
    begin = [step("position",2,at(driver,source,2,False)), step("type","r",prefix)]
    def reopen(text, pos):
        clean = at(driver,text,pos,False)
        return [step("key","Ctrl+S",clean,wait=True),
                step("menu","Window|Close tab",at(driver,"Anchor",6,False),wait=True),
                step("menu","Window|Reopen closed tab",clean,wait=True)]
    yield "accept", begin + [
        step("key","F5",accepted), step("key","Ctrl+Z",prefix),
        step("key","Ctrl+Shift+Z",accepted)] + reopen("María,",5), "María,", SETTINGS
    yield "dismiss", begin + [step("key","Esc",prefix)] + reopen("Mar,",3), "Mar,", SETTINGS
    yield "personal-shortcut", begin + [step("key","Ctrl+Alt+9",accepted),
        step("key","Ctrl+Z",prefix)], source, SETTINGS+'[shortcuts]\ncomplete-name=Ctrl+Alt+9\n'
    yield "save-preview", begin + reopen("Mar,",3), "Mar,", SETTINGS
    yield "live-save-preview", begin + [
        step("inspect","",at(driver,"Mar,",3,False),wait=True),
        step("copy","Ctrl+Q",dict(at(driver,"Mar,",3,False),clipboard="Mar,"))], "Mar,", (
            SETTINGS.replace("live-save=false", "live-save=true\nsave-delay=1"))
    yield "compose", begin + [step("compose","í",prefix),
            step("commit","í",at(driver,"Marí,",4)),step("key","F5",accepted)], source,SETTINGS


def accessibility(driver):
    step = driver.step
    for name,source,words,offset,letter in (
            ("accented","É◂té▸ au port","Été au port",2,"í"),
            ("arabic","مد◂رس▸ة","مدرسة",3,"ي")):
        rtl = name=="arabic"
        end = 7
        point = offset+1
        clean = at(driver,source,point,False)
        changed = source[:point]+letter+source[point:]
        edit = at(driver,changed,point+1)
        raw = dict(edit,prettyText=True,readonly=True)
        steps = [step("position",0,at(driver,source,0,False)),
                 step("accessible","select",dict(at(driver,source,end,False),anchor=0),
                      words=words,first=0,last=5),
                 step("accessible","select",dict(at(driver,source,0,False),anchor=end),
                      words=words,first=5,last=0),
                 step("accessible","click",clean,words=words,first=offset,rtl=rtl),
                 step("compose",letter,clean),step("commit",letter,edit),
                 step("key","Ctrl+Shift+F9",raw),step("accessible","read",raw,words=changed),
                 step("key","Ctrl+Shift+F9",dict(edit,prettyText=False)),
                 step("key","Ctrl+Z",dict(clean,dirty=True)),step("key","Ctrl+S",clean,wait=True)]
        yield name,source,steps
    source = ("─ Moonlit harbor ─\n◖Port◗ (https://example.org/) \\◂\n● CrumbWriter.jpg ○\n"+
              table("◃Été▹")+"\n"+" ━"*50+"\n  ◂literal▸ \\◂  \n"+" ═"*50)
    words = "Moonlit harbor\nPort ◂\n\ufffc\nÉté\tPier\n  ◂literal▸ \\◂  "
    clean = at(driver,source,2,False)
    yield "accessible-manuscript",source,[step("position",0,clean),
        step("accessible","read",clean,words=words),step("key","Ctrl+S",clean,wait=True)]


def generated(driver, seed, count):
    rng = random.Random(seed)
    source = "Ma,"
    step = driver.step
    steps = [step("position",2,at(driver,source,2,False))]
    for _ in range(count):
        prefix = at(driver,"Mar,",3)
        choice = rng.randrange(4)
        steps.append(step("type","r",prefix))
        if choice == 0:
            steps += [step("key","Left",at(driver,"Mar,",2)),step("key","Right",prefix)]
        elif choice == 1:
            steps.append(step("key","Esc",prefix))
        else:
            steps.append(step("key","F5",at(driver,"María,",5)))
            if choice == 3:
                steps += [step("key","Ctrl+Shift+F9",dict(at(driver,"María,",5),readonly=True)),
                          step("key","Ctrl+Shift+F9",at(driver,"María,",5))]
            steps.append(step("key","Ctrl+Z",prefix))
        steps.append(step("key","Backspace",at(driver,source,2)))
    steps.append(step("key","Ctrl+S",at(driver,source,2,False),wait=True))
    return steps


def run(driver, binary, out, seed, count, generated_only=False):
    failures = []
    tests = []
    if not generated_only:
        for name,source,steps in accessibility(driver):
            try:
                driver.drive(binary,out/name,name,source,steps,source,SETTINGS,NAMES)
            except ERRORS as error:
                print(error,file=sys.stderr)
                failures.append(name)
        tests.extend(examples(driver))
    tests.append(("generated-completions",generated(driver,seed,count),"Ma,",SETTINGS))
    for name, steps, expected, config in tests:
        try:
            path = out/name
            path.mkdir(parents=True,exist_ok=True)
            if name.startswith("generated"):
                driver.write_json(path/"seed.json",dict(seed=seed,operations=count))
            driver.drive(binary,path,name,"Ma,",steps,expected,config,NAMES)
        except ERRORS as error:
            print(error,file=sys.stderr)
            failures.append(name)
    return failures


def controls(driver, scale, theme, incoming=False):
    source = "Port"
    state = at(driver, source, len(source), False)
    step = driver.step
    def resize(width):
        return step("resize",width,dict(state,windowWidth=width,displayScale=scale),
                    wait=True,tiled=True,settle=True)
    def footer(value):
        return step("footer",value,state,wait=True,incoming=incoming)
    def lettering(prefix=""):
        return [footer(prefix+value) for value in ("normal","hover","focus")]
    steps = [resize(1140)] + lettering()
    steps += [step("logo",name,state,wait=True,incoming=incoming) for name in ("about","help")]
    if not incoming:
        steps += [resize(350),footer("hidden"),resize(1140),footer("widened"),
                  step("key","Ctrl+Space",state),footer("hidden"),step("key","Esc",state),
                  footer("restored"),footer("activate")]
    if theme=="desktop":
        steps += [footer("palette")] + lettering("updated-")
    return source, steps


def appearance(driver, binary, out):
    failures = []
    old_scale = os.environ.get("QT_SCALE_FACTOR")
    old_commit = os.environ.get("PRETTYWRITER_SOURCE_COMMIT")
    baseline = Path(driver.__file__).resolve().with_name("project-4")
    try:
        if baseline.is_file():
            os.environ["QT_SCALE_FACTOR"] = "1.5"
            os.environ["PRETTYWRITER_SOURCE_COMMIT"] = INCOMING
            try:
                source, steps = pixels(driver,"words",1.5,incoming=True)
                location = out/"incoming-150"
                driver.drive(baseline,location,"incoming",source,steps,source,SETTINGS+"theme=light\n",NAMES)
                data = json.loads((location/"end-pixels.json").read_text())
                if (not data["legacyLabel"] or data["font"]!="Noto Serif" or data["points"]!=14
                        or not data["acceptedPixels"]):
                    raise AssertionError("The Project 4 capture did not use the requested original font and preview.")
                source, steps = controls(driver,1.5,"desktop",incoming=True)
                driver.drive(baseline,out/"incoming-controls","incoming-controls",source,steps,source,
                             SETTINGS+"theme=desktop\n",NAMES)
            except ERRORS as error:
                failures.append("incoming-150")
                print(error,file=sys.stderr)
            finally:
                if old_commit is None: os.environ.pop("PRETTYWRITER_SOURCE_COMMIT",None)
                else: os.environ["PRETTYWRITER_SOURCE_COMMIT"] = old_commit
            try:
                source, steps = pixels(driver,"corrected",1.5)
                driver.drive(binary,out/"corrected-150","corrected",source,steps,source,SETTINGS+"theme=light\n",NAMES)
            except ERRORS as error:
                failures.append("corrected-150")
                print(error,file=sys.stderr)
        for scale in (1,1.25,1.5,2):
            os.environ["QT_SCALE_FACTOR"] = str(scale)
            for theme in ("light","dark","desktop"):
                config = SETTINGS+f"theme={theme}\n"
                for group in ("words","pictures","controls","duplicate"):
                    if group=="duplicate" and theme!="desktop":
                        continue
                    case = f"{group}-{theme}-{round(scale*100)}"
                    try:
                        if group=="controls":
                            source,steps = controls(driver,scale,theme)
                        else:
                            source,steps = pixels(driver,"words" if group=="duplicate" else group,
                                                  scale,fallback=group=="duplicate")
                        driver.drive(binary,out/case,case,source,steps,source,config,NAMES)
                    except ERRORS as error:
                        failures.append(case)
                        print(error,file=sys.stderr)
    finally:
        if old_scale is None: os.environ.pop("QT_SCALE_FACTOR", None)
        else: os.environ["QT_SCALE_FACTOR"] = old_scale
    return failures
