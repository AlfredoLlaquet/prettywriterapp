"""Use X11 keyboard and mouse input on an isolated desktop with a real window manager."""
import argparse
from contextlib import contextmanager
import json
import os
from pathlib import Path
import shutil
import subprocess
from tempfile import TemporaryDirectory
import time
from zipfile import ZipFile


def wait(check, description, seconds=6):
    end = time.monotonic() + seconds
    while time.monotonic() < end:
        result = check()
        if result:
            return result
        time.sleep(0.02)
    raise AssertionError(f"Timed out waiting for {description}")


def x(*commands):
    subprocess.run(["xdotool", *map(str, commands)], check=True, timeout=6)


def keys(*names):
    x("key", "--delay", "18", *names)


def click(position):
    x("mousemove", *position, "click", "1")


def paste(text):
    subprocess.run(["xclip", "-selection", "clipboard", "-in"], input=str(text).encode(),
                   check=True, timeout=3, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    keys("ctrl+v")


def save_json(path, value):
    path.write_text(json.dumps(value, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")


class Desktop:
    def __init__(self, binary, driver, folder, previous):
        self.binary = binary.resolve()
        self.plugin = (driver / "observe").resolve()
        self.capture_desktop = (driver / "capture-desktop").resolve()
        self.previous = previous
        self.folder = folder / ("previous" if previous else "candidate")
        self.folder.mkdir(parents=True, exist_ok=True)
        self.results = {"version": subprocess.check_output([self.binary, "--version"], text=True).strip()}

    def state(self):
        if self.process.poll() is not None:
            raise AssertionError(f"Pretty Writer exited unexpectedly with status {self.process.returncode}")
        if not self.observations.exists():
            return {"windows": {}, "menu": {}}
        return json.loads(self.observations.read_bytes())

    def window(self, condition, name):
        def match():
            return next((w for w in self.state()["windows"].values() if condition(w)), None)
        return wait(match, name)

    def editor(self, condition=lambda w: True):
        return self.window(lambda w: w.get("focus") and condition(w), "the active manuscript")

    def dialog(self, title):
        return self.window(lambda w: title in w["title"] and w["active"], title)

    def capture(self, name):
        state = self.state()
        save_json(self.out / (name + ".json"), state)
        path = self.out / (name + ".png")
        if self.capture_desktop.is_file():
            subprocess.run([self.capture_desktop, path], check=True, timeout=8)
        else:
            from PIL import ImageGrab
            ImageGrab.grab().save(path)

    @contextmanager
    def open(self, case, contents=None, *, automatic=False, restore=False):
        self.out = self.folder / case
        self.out.mkdir(parents=True, exist_ok=True)
        print(self.results["version"], case, flush=True)
        with TemporaryDirectory(prefix="writing-") as home, (self.out / "application.log").open("w") as log:
            self.home = Path(home)
            self.observations = self.home / "state.json"
            settings = self.home / "config/prettywriter/settings.ini"
            settings.parent.mkdir(parents=True)
            if os.getenv("XDG_CURRENT_DESKTOP") == "KDE" and os.getenv("XDG_CONFIG_HOME"):
                colors = Path(os.environ["XDG_CONFIG_HOME"]) / "kdeglobals"
                if colors.is_file():
                    shutil.copyfile(colors, self.home / "config/kdeglobals")
            settings.write_text(f"[editor]\nlive-save={automatic}\nsave-delay=1\n"
                                f"backup={automatic}\nreopen-last={restore}\n")
            runtime = self.home / "runtime"
            runtime.mkdir(mode=0o700)
            env = dict(os.environ, HOME=home, XDG_CONFIG_HOME=str(self.home / "config"),
                       XDG_DATA_HOME=str(self.home / "data"), XDG_CACHE_HOME=str(self.home / "cache"),
                       XDG_STATE_HOME=str(self.home / "state"), XDG_RUNTIME_DIR=str(runtime),
                       QT_PLUGIN_PATH=os.pathsep.join(filter(None, (str(self.plugin), os.getenv("QT_PLUGIN_PATH")))),
                       QT_QPA_PLATFORM="xcb", QT_QPA_GENERIC_PLUGINS="prettywriter-regression",
                       PRETTYWRITER_TEST_OBSERVATIONS=str(self.observations))
            self.room = self.home / "Room"
            self.room.mkdir()
            self.document = self.room / "Day.pretty.txt"
            command = [self.binary]
            if contents is not None:
                self.document.write_text(contents, encoding="utf-8")
                command.extend(["--", self.document])
            self.launch = lambda args: subprocess.Popen(args, env=env, cwd=home, stdout=log, stderr=log)
            self.process = self.launch(command)
            try:
                editor = self.editor(lambda w: w["text"] == (contents or ""))
                if os.getenv("PRETTYWRITER_TEST_DARK_DESKTOP") == "1":
                    assert editor["dark"], "The installed editor did not follow the dark desktop."
                yield
            except Exception:
                if self.process.poll() is None:
                    self.capture("failure")
                raise
            finally:
                self.room.chmod(0o700)
                if self.process.poll() is None:
                    self.process.terminate()
                    self.process.wait(timeout=6)
                save_json(self.folder / "results.json", self.results)

    def restart(self, expected, *documents):
        assert self.process.wait(timeout=6) == 0
        self.observations.unlink()
        self.process = self.launch([self.binary, *documents])
        self.editor(lambda w: w["text"] == expected)
        self.capture("restarted")

    def menu(self, command, shortcut="F10"):
        keys(shortcut)
        actions = wait(lambda: self.state()["menu"], command)
        assert command in actions, (command, actions)
        for _ in actions:
            selected = self.state().get("selected")
            if selected == command:
                break
            keys("Down")
            wait(lambda: self.state().get("selected") != selected, "the next menu command")
        assert self.state()["selected"] == command
        keys("Return")

    def enter(self, title, filename):
        dialog = self.dialog(title)
        click(dialog["field"])
        keys("ctrl+a")
        paste(filename)
        self.window(lambda w: w.get("filename") == str(filename), f"the filename {filename}")
        keys("Return")

    def keyboard(self):
        for command in ("menu", "shortcut"):
            for prose in ("", "Night"):
                case = f"{command}-{'prose' if prose else 'blank'}"
                with self.open(case, "Dawn"):
                    first = next(iter(self.state()["windows"]))
                    keys("ctrl+shift+n")
                    self.editor(lambda w: w["text"] == "")
                    if prose:
                        x("type", prose)
                        self.editor(lambda w: w["text"] == prose)
                    if command == "menu":
                        self.menu("Open…")
                    else:
                        keys("ctrl+o")
                    self.enter("Open Manuscript", self.document)
                    # Do not activate a window, click, or wait for a particular
                    # editor. The first letters go wherever the desktop sends them.
                    x("type", "--delay", "20", "xyz")
                    self.window(lambda w: "xyz" in w.get("text", ""), "the three typed letters")
                    windows = self.state()["windows"]
                    other, = [w for key, w in windows.items() if key != first]
                    self.capture("after-open")
                    self.results[case] = [windows[first]["text"], other["text"]]
                    if self.previous:
                        assert self.results[case] in (["Dawn", prose + "xyz"], ["Dawnxyz", prose])
                    else:
                        assert self.results[case] == ["Dawnxyz", prose] and windows[first]["focus"]

    def after_command(self, command, before):
        # The menu has closed. Do not repair focus by clicking or directing
        # keystrokes to a particular widget.
        x("type", "xyz")
        if self.previous:
            time.sleep(0.2)
            observed = self.window(lambda w: "text" in w, "the manuscript")
            assert observed["text"] == before and observed["focused widget"] == "manuscriptMenuBar"
        else:
            observed = self.editor(lambda w: w["text"] == before + "xyz")
        self.results["typed after " + command] = observed["text"]
        self.capture("after-" + command.lower())

    def keyboard_menu(self):
        with self.open("save-keyboard", "Clock"):
            x("type", "work")
            self.editor(lambda w: w["text"] == "Clockwork")
            self.menu("Save")
            self.window(lambda w: w.get("text") == "Clockwork" and "•" not in w["title"], "Save")
            assert self.document.read_bytes() == b"Clockwork"
            self.after_command("Save", "Clockwork")
        if self.previous:
            return
        with self.open("find-keyboard", "Clock"):
            keys("ctrl+f")
            self.window(lambda w: w.get("focused widget") == "cw-find", "Find")
            keys("F10")
            wait(lambda: "New File" in self.state()["menu"], "File")
            keys("Right")
            wait(lambda: "Select All" in self.state()["menu"], "Edit")
            # Breeze returns directly to Find. Fusion leaves the menu bar
            # selected. A second Escape in Find would close the search panel.
            keys("Escape")
            wait(lambda: not self.state()["menu"], "the Edit menu to close")
            target = self.window(lambda w: w.get("focused widget") in ("cw-find", "manuscriptMenuBar"),
                                 "Find or the menu bar")
            self.results["focus after closing Edit"] = target["focused widget"]
            if target["focused widget"] == "manuscriptMenuBar":
                keys("Escape")
            self.window(lambda w: w.get("focused widget") == "cw-find", "the previous Find field")
            x("type", "ock")
            self.window(lambda w: w.get("find") == "ock" and w["text"] == "Clock", "typing in Find")
            self.capture("find")
            self.results["Find after menu navigation"] = "ock"

    def names(self):
        with self.open("save-name"):
            x("type", "Clock")
            keys("ctrl+s")
            self.enter("Save Manuscript As", self.room / "Harbor.v2")
            expected = "Harbor.v2" if self.previous else "Harbor.v2.pretty.txt"
            self.editor(lambda w: expected in w["title"] and "•" not in w["title"])
            assert (self.room / expected).read_bytes() == b"Clock"
            self.menu("Open…")
            dialog = self.dialog("Open Manuscript")
            assert "*.pretty.txt" in dialog["filter"]
            if not self.previous:
                self.window(lambda w: expected in w.get("items", ()), "the saved name in Open")
            self.capture("default-open")
            self.results["saved"] = expected
            keys("Escape")
            self.editor()
            list_path = self.room / "Ship.pretty.recurring.txt"
            list_path.write_text("Penguins\n")
            self.menu("Save As…")
            self.enter("Save Manuscript As", self.room / "Ship.pretty.txt")
            if self.previous:
                self.editor(lambda w: "Ship.pretty.txt" in w["title"])
                copy = self.room / "Ship.pretty.txt"
            else:
                dialog = self.window(lambda w: "Ship.pretty.recurring.txt" in w.get("notice", ""), "the list warning")
                assert dialog["filename"] == "Ship (2).pretty.txt"
                self.capture("list-warning")
                keys("Return")
                self.editor(lambda w: "Ship (2).pretty.txt" in w["title"])
                copy = self.room / "Ship (2).pretty.txt"
                assert not (self.room / "Ship.pretty.txt").exists()
            assert copy.read_bytes() == b"Clock" and list_path.read_bytes() == b"Penguins\n"
            self.results["list conflict"] = copy.name
            self.capture("after-save-as")

        with self.open("export-name", "Clock"):
            wrong, right = self.room / "Book.pdf", self.room / "Book.docx"
            self.menu("Export…")
            assert ".docx" in self.dialog("Export a copy")["filter"]
            self.enter("Export a copy", wrong)
            if not self.previous:
                self.window(lambda w: w.get("filename") == right.name, "the corrected Word name")
                self.capture("corrected")
                keys("Return")
            self.window(lambda w: "Exported " in w.get("notice", ""), "the export notice")
            self.after_command("Export", "Clock")
            copy = wrong if self.previous else right
            with ZipFile(copy) as doc:
                assert b"Clock" in doc.read("word/document.xml")
            self.results["Word export"] = copy.name
            shutil.copyfile(copy, self.out / copy.name)

    def save_failure(self):
        if os.geteuid() == 0:
            raise RuntimeError("Run as an ordinary account so folder permissions apply.")
        with self.open("save-permission", "Clock"):
            self.room.chmod(0o500)
            x("type", "work")
            keys("ctrl+s")
            message = self.editor(lambda w: w.get("notice"))["notice"]
            self.results["permission warning"] = message
            assert self.document.read_bytes() == b"Clock"
            draft, = (self.home / "data/prettywriter/drafts").glob("*.txt")
            assert draft.read_bytes() == b"Clockwork"
            shutil.copyfile(draft, self.out / "recovery.txt")
            self.capture("refused")
            if not self.previous:
                assert "permission" in message and "Save As" in message and str(self.document) in message
            self.room.chmod(0o700)
            self.menu("Save")
            self.window(lambda w: w.get("text") == "Clockwork" and "•" not in w["title"], "Save")
            assert self.document.read_bytes() == b"Clockwork" and not draft.exists()
            time.sleep(6.2)
            keys("ctrl+t")
            self.editor(lambda w: w["text"] == "")
            keys("ctrl+Tab")
            after = self.editor(lambda w: w["text"] == "Clockwork")
            self.results["notice after retry"] = after.get("notice", "")
            self.capture("after-retry")
            assert bool(self.results["notice after retry"]) == self.previous

    def file_commands(self):
        text = "Wind//Leaf 1: Title: Wind."
        with self.open("custom-label", text):
            self.menu("New crumb")
            self.editor(lambda w: w["text"] == text + "\nLeaf 2: : ")
            x("type", "Cloud")
            self.menu("Save")
            self.editor(lambda w: "•" not in w["title"])
            assert self.document.read_text() == text + "\nLeaf 2: : Cloud"
            self.capture("leaf")
            self.results["custom label"] = self.document.read_text()
        with self.open("open-source", "Clock"):
            markdown = self.room / "Memo.md"
            markdown.write_text("**March**")
            self.menu("Open as Pretty Text…")
            self.enter("Open manuscript", markdown)
            self.editor(lambda w: w["text"] == "**March**")
            self.capture("source")
            self.menu("Import…")
            self.enter("Import a document", markdown)
            imported = self.editor(lambda w: "◂March▸" in w["text"])
            assert "Untitled" in imported["title"] and markdown.read_text() == "**March**"
            self.results["imported"] = imported["text"]
            self.capture("imported")
        with self.open("outside-edit", "Clock"):
            x("type", "work")
            self.editor(lambda w: w["text"] == "Clockwork")
            self.document.write_text("Outside")
            self.menu("Save")
            self.editor(lambda w: "changed on disk" in w.get("notice", ""))
            assert self.document.read_bytes() == b"Outside"
            draft, = (self.home / "data/prettywriter/drafts").glob("*.txt")
            assert draft.read_bytes() == b"Clockwork"
            self.capture("refused")
            self.menu("Save As…")
            self.dialog("Save Manuscript As")
            keys("Escape")
            self.editor(lambda w: w["text"] == "Clockwork")
            self.menu("Save As…")
            new = self.room / "Inside.pretty.txt"
            self.enter("Save Manuscript As", new)
            self.editor(lambda w: new.name in w["title"])
            assert self.document.read_bytes() == b"Outside" and new.read_bytes() == b"Clockwork"
            self.capture("both-copies")
            self.results["outside edit"] = [self.document.read_text(), new.read_text()]

    def quit_choices(self):
        for choice in ("Save and Close", "Discard and Close"):
            with self.open(choice, "Clock"):
                x("type", "work")
                self.editor(lambda w: w["text"] == "Clockwork")
                for response in ("Keep Editing", choice):
                    self.menu("Quit Pretty Writer™")
                    dialog = self.dialog("Unsaved Changes")
                    self.capture(response)
                    click(dialog["buttons"][response])
                    if response == "Keep Editing":
                        self.editor(lambda w: w["text"] == "Clockwork")
                expected = "Clockwork" if choice == "Save and Close" else "Clock"
                self.restart(expected, self.document)
                assert self.document.read_text() == expected
                assert not list((self.home / "data/prettywriter/drafts").glob("*.txt"))
                self.results[choice] = expected
        with self.open("automatic-and-draft", "Clock", automatic=True, restore=True):
            x("type", "work")
            wait(lambda: self.document.read_bytes() == b"Clockwork", "automatic save")
            backup, = self.room.glob("*.bak")
            assert backup.read_bytes() == b"Clock"
            self.menu("New File")
            self.editor(lambda w: w["text"] == "")
            x("type", "Draft")
            self.editor(lambda w: w["text"] == "Draft")
            self.menu("Quit Pretty Writer™")
            click(self.dialog("Unsaved Changes")["buttons"]["Save and Close"])
            self.restart("Draft")
            draft, = (self.home / "data/prettywriter/drafts").glob("*.txt")
            assert draft.read_bytes() == b"Draft"
            shutil.copyfile(draft, self.out / "recovery.txt")
            keys("ctrl+Tab")
            self.editor(lambda w: w["text"] == "Clockwork")
            self.capture("named")
            self.results["backup, saved, restored"] = ["Clock", "Clockwork", "Draft"]

    def writing(self):
        with self.open("statistics", "Clock"):
            positions = []
            for i in range(20):
                keys("ctrl+shift+i")
                self.dialog("Manuscript Statistics")
                # Wait until the window manager has added the title bar.
                time.sleep(0.2)
                dialog = self.dialog("Manuscript Statistics")
                positions.append([dialog["frame"], dialog["buttons"]["Copy"]])
                if i in (0, 9, 19):
                    self.capture(f"opening-{i + 1}")
                keys("Escape")
                self.editor()
            self.results["statistics positions"] = positions
            assert (positions[0] != positions[9]) == self.previous
            if not self.previous:
                assert all(item == positions[0] for item in positions)
        with self.open("bullet"):
            paste("• One")
            keys("Return")
            x("type", "Two")
            text = self.editor(lambda w: w["text"].endswith("Two"))["text"]
            self.capture("typed")
            self.results["typed bullet"] = text
            assert text == "• One\n\n" + ("Two" if self.previous else "• Two")
            self.menu("New File")
            self.editor(lambda w: w["text"] == "")
            paste("• One")
            keys("Return")
            paste("Two")
            pasted = self.editor(lambda w: w["text"].endswith("Two"))["text"]
            self.results["pasted bullet"] = pasted
            assert pasted == text
        block = " ━" * 50 + "\nClock\n" + " ═" * 50
        with self.open("caption", block):
            self.menu("New paragraph")
            x("type", "Caption")
            text = self.editor(lambda w: "Caption" in w["text"])["text"]
            self.capture("caption")
            self.results["caption"] = text
            assert text == (block.replace("Clock", "Clock\nCaption") if self.previous else block + "\nCaption")

    def help(self):
        with self.open("help"):
            keys("F1")
            self.dialog("Keyboard Shortcuts")
            self.capture("shortcuts")
            keys("Escape")
            self.editor()
            self.menu("Pretty Writer™ Help", "alt+h")
            self.dialog("Pretty Writer™ Help")
            for topic, words in {
                    "Write and save a manuscript": ["Ctrl+S", "Harbor.v2.pretty.txt"],
                    "Import and export": ["Harbor.images", "MacRoman", "Markdown"],
                    "Fixed-width blocks": ["New paragraph", "Copy Block Contents"],
                    "Smart lists": ["•", "Ctrl+Shift+Enter"],
                    "Statistics and daily count": ["Ctrl+Shift+I", "Ctrl+C"]}.items():
                keys("ctrl+a")
                paste(topic)
                self.window(lambda w: all(item in w.get("help", "") for item in words), topic)
                self.capture(topic)
            self.results["Help topics checked"] = 5


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("binary", type=Path)
    parser.add_argument("evidence", type=Path)
    parser.add_argument("--driver", type=Path, required=True)
    parser.add_argument("--wm", choices=["openbox", "icewm"], required=True)
    parser.add_argument("--previous", type=Path)
    args = parser.parse_args()
    if "window id" in subprocess.check_output(["xprop", "-root", "_NET_SUPPORTING_WM_CHECK"], text=True):
        raise RuntimeError("Run this test on a fresh Xvfb display without a window manager.")
    folder = args.evidence.resolve() / args.wm
    folder.mkdir(parents=True, exist_ok=True)
    with TemporaryDirectory() as home, (folder / "desktop.log").open("w") as log:
        manager = subprocess.Popen([args.wm], env=dict(os.environ, HOME=home), stdout=log, stderr=log)
        try:
            wait(lambda: "window id" in subprocess.check_output(
                ["xprop", "-root", "_NET_SUPPORTING_WM_CHECK"], text=True), args.wm)
            for binary, previous in ((args.binary, False), (args.previous, True)):
                if not binary:
                    continue
                desktop = Desktop(binary, args.driver, folder, previous)
                desktop.keyboard()
                desktop.keyboard_menu()
                if args.wm == "openbox":
                    desktop.names()
                    desktop.writing()
                    if not previous:
                        desktop.help()
                        desktop.file_commands()
                        desktop.quit_choices()
                    desktop.save_failure()
            print(f"Installed writing checks passed on {args.wm}.")
        finally:
            manager.terminate()
            manager.wait(timeout=6)


if __name__ == "__main__":
    main()
