#!/usr/bin/env python3
"""Type into the native Wayland editor through Weston's outer X11 keyboard."""

import configparser
import os
from pathlib import Path
import re
import socket
import subprocess
import sys
import tempfile
import time


def check(app, run):
    env = dict(os.environ, LC_ALL="C.UTF-8")
    for name in ("config", "data", "state", "cache", "runtime"):
        folder = run / name
        folder.mkdir(mode=0o700)
        env["XDG_" + name.upper() + ("_DIR" if name == "runtime" else "_HOME")] = str(folder)

    preferences = run / "config" / "prettywriter" / "settings.ini"
    preferences.parent.mkdir()
    preferences.write_text("[editor]\nsave-delay=1\n[shortcuts]\neditPrettyText=Shift+F12\n", encoding="utf-8")
    manuscript = run / "Typing.pretty.txt"
    notes = run / "Reading notes.pretty.txt"
    notes.write_text("A second manuscript in the same Wayland window.\n", encoding="utf-8")
    first = "Notes//Crumb 1: First: Original.\n"
    second = "Crumb 2: Second:"
    manuscript.write_bytes((first + second + "\n").encode())
    compositor_log = run / "weston.log"
    client_log = run / "client.log"
    processes = []
    compositor_fd, client_fd = socket.socketpair()

    def wait_for(description, condition):
        deadline = time.monotonic() + 15
        while time.monotonic() < deadline:
            for process in processes:
                if process.poll() is not None:
                    raise AssertionError(f"{process.args[0]} exited with {process.returncode} before {description}")
            result = condition()
            if result:
                return result
            time.sleep(0.08)
        raise AssertionError("Timed out waiting for " + description)

    def outer_window():
        # The X11 backend reports its output XID even without a window manager.
        match = re.search(r"x11 output \d+x\d+, window id (\d+)", compositor_log.read_text(errors="replace"))
        return match[1] if match else None

    def keyboard(*args):
        # No --window here: xdotool sends XTEST input to the focused compositor.
        subprocess.run(["xdotool", *args], check=True, timeout=8)

    def active_toplevel(file):
        log = client_log.read_text(errors="replace")
        titles = re.findall(r'\b(xdg_toplevel[^\s(]*)\.set_title\("([^"]*)"\)', log)
        if titles and titles[-1][1] == file.name + " — Pretty Writer™":
            return titles[-1][0]
        return None

    def last_command():
        settings = configparser.ConfigParser(interpolation=None)
        settings.read(preferences, encoding="utf-8")
        return settings.get("commands", "recent", fallback="").partition(",")[0]

    def delete_once():
        # Wayland reports Linux KEY_DELETE (111) with state 1 on press and 0 on release.
        with client_log.open("rb") as trace:
            start = trace.seek(0, os.SEEK_END)
            keyboard("key", "--clearmodifiers", "Delete")

            def released():
                trace.seek(start)
                events = re.findall(rb"\bwl_keyboard[^\s(]*\.key\(\d+,\s*\d+,\s*111,\s*([01])\)", trace.read())
                if b"0" not in events:
                    return False
                if events != [b"1", b"0"]:
                    raise AssertionError(f"Expected one Delete press and release, received {events!r}")
                return True

            wait_for("the Wayland client to receive Delete and its release", released)
            return start

    def save_and_check(expected, terminal=True, *, read_only_since=None):
        if terminal:
            expected += "\n"
        keyboard("key", "--clearmodifiers", "ctrl+s")
        if read_only_since is not None:
            # An unchanged manuscript already has the expected bytes and title.
            # Wait until the editor handles Save after the read-only Delete.
            wait_for("Save after Delete in read-only Pretty Text", lambda: last_command() == "save")
            changed_title = f'.set_title("• {manuscript.name} — Pretty Writer™")'.encode()
            if changed_title in client_log.read_bytes()[read_only_since:]:
                raise AssertionError("Delete marked the read-only manuscript as changed")
        wait_for(f"saved UTF-8 bytes {expected!r}", lambda: manuscript.read_bytes() == expected.encode("utf-8"))
        wait_for("the window to acknowledge the completed save", lambda: active_toplevel(manuscript))

    try:
        # Give the compositor and this one client a private Wayland connection.
        server_env = dict(env, WAYLAND_SERVER_SOCKET=str(compositor_fd.fileno()))
        # X11 over TCP cannot use the pixman backend's shared-memory surfaces.
        renderer = "pixman" if os.environ["DISPLAY"].startswith(":") else "gl"
        with compositor_log.open("w") as log:
            weston = subprocess.Popen(["weston", "--no-config", "--backend=x11", "--renderer=" + renderer,
                                       "--shell=kiosk", "--width=1040", "--height=720", "--idle-time=0"],
                                      env=server_env, pass_fds=(compositor_fd.fileno(),),
                                      stdout=log, stderr=subprocess.STDOUT)
        processes.append(weston)
        compositor_fd.close()
        window = wait_for("Weston's X11 output ID", outer_window)
        keyboard("windowmap", "--sync", window)
        keyboard("windowfocus", "--sync", window)

        client_env = dict(env, QT_QPA_PLATFORM="wayland", WAYLAND_SOCKET=str(client_fd.fileno()),
                          WAYLAND_DEBUG="client")
        client_env.pop("DISPLAY", None)
        with client_log.open("w") as log:
            editor = subprocess.Popen([app, notes, manuscript], env=client_env, pass_fds=(client_fd.fileno(),),
                                      stdout=log, stderr=subprocess.STDOUT)
        processes.append(editor)
        client_fd.close()
        wait_for("the editor's first Wayland buffer", lambda: re.search(r"wl_surface[^\s(]*\.attach\(wl_buffer",
                                                                       client_log.read_text(errors="replace")))
        wait_for("the Pretty Writer™ desktop ID", lambda: re.search(
            r'xdg_toplevel[^\s(]*\.set_app_id\("org\.thecrumbs\.PrettyWriter"\)', client_log.read_text(errors="replace")))
        print("Wayland window identifies itself with the Pretty Writer™ desktop file.", flush=True)
        keyboard("mousemove", "--window", window, "520", "240", "click", "1")
        wait_for("Wayland keyboard focus", lambda: re.search(r"\bwl_keyboard[^\s(]*\.enter\(",
                                                            client_log.read_text(errors="replace")))
        writer = wait_for("the last file from the command line", lambda: active_toplevel(manuscript))
        keyboard("key", "--clearmodifiers", "ctrl+shift+Tab")
        wait_for("the other startup tab in the same native window", lambda: active_toplevel(notes) == writer)
        keyboard("key", "--clearmodifiers", "ctrl+Tab")
        wait_for("the writing tab in the original Wayland window", lambda: active_toplevel(manuscript) == writer)
        print("Both startup manuscripts use the same Wayland toplevel.", flush=True)

        keyboard("key", "--clearmodifiers", "ctrl+Next")
        keyboard("type", "--clearmodifiers", "--delay", "14", "  I'd say  \"Pepe,\" new--s ... next.  ")
        typed = "  I’d say  “Pepe,” new—s … next.  "
        wait_for("live save preserves the spaces being edited",
                 lambda: manuscript.read_bytes() == (first + second + typed + "\n").encode())
        keyboard("type", "--clearmodifiers", "Another word.")
        keyboard("key", "--clearmodifiers", "--delay", "60", "ctrl+Prior", "ctrl+Next")
        typed += "Another word."
        save_and_check(first + second + typed)
        print("Wayland typing converted punctuation and preserved repeated spaces across live save.", flush=True)

        keyboard("type", "--clearmodifiers", " fox")
        save_and_check(first + second + typed + " fox")
        keyboard("key", "--clearmodifiers", "--repeat", "3", "--delay", "60", "BackSpace")
        wait_for("live save after erasing the last word",
                 lambda: manuscript.read_bytes() == (first + second + typed + " \n").encode())
        keyboard("type", "--clearmodifiers", "panda")
        save_and_check(first + second + typed + " panda")
        keyboard("key", "--clearmodifiers", "--delay", "60", "Left", "Left", "ctrl+w")
        save_and_check(first + second + typed + " ")
        print("Wayland backspacing preserved the separator across autosave; Ctrl+W deleted the whole word.", flush=True)

        # Cross a crumb boundary both ways: first title, first body, second title.
        keyboard("key", "--clearmodifiers", "--delay", "60", "ctrl+Prior", "alt+Down", "alt+Down", "alt+Down", "alt+Up", "alt+Down")
        keyboard("type", "--clearmodifiers", "Verified ")
        verified = first + "Crumb 2: Verified Second:" + typed + " "
        save_and_check(verified)
        print("Wayland Alt+Down and Alt+Up crossed crumbs through titles and bodies.", flush=True)

        keyboard("key", "--clearmodifiers", "ctrl+Prior", "ctrl+space")
        keyboard("type", "--clearmodifiers", "qvErIfIeD")
        keyboard("key", "--clearmodifiers", "Return")
        keyboard("type", "--clearmodifiers", "owls")
        save_and_check("owls" + verified.split("Verified", 1)[1])
        keyboard("key", "--clearmodifiers", "ctrl+z")
        save_and_check(verified)
        print("Wayland phrase selection crossed crumbs. One undo restored the passage after four typed letters.", flush=True)

        keyboard("key", "--clearmodifiers", "--delay", "60", "ctrl+Next", "Down", "Down", "ctrl+Return")
        keyboard("type", "--clearmodifiers", "V")
        save_and_check(verified + "\n\nV", terminal=False)
        keyboard("key", "--clearmodifiers", "ctrl+z")
        save_and_check(verified)
        print("Wayland virtual typing materialized two newlines and one undo restored the original bytes.", flush=True)

        keyboard("key", "--clearmodifiers", "ctrl+a")
        paragraphs = ["Tide Tables", "The Moon", "A goose counted.", "The moon waited."]
        for i, paragraph in enumerate(paragraphs):
            if i:
                keyboard("key", "--clearmodifiers", "Return")
            keyboard("type", "--clearmodifiers", paragraph)
        body = "\n\n".join(paragraphs)
        save_and_check(body, terminal=False)
        keyboard("key", "--clearmodifiers", "--delay", "80", "ctrl+Prior", "Down", "Down", "Home", "ctrl+shift+k", "1")
        # Both existing blank paragraphs become the title's configured spacing.
        prose = body.replace("The Moon", "─ The Moon ─")
        save_and_check(prose, terminal=False)
        keyboard("key", "--clearmodifiers", "ctrl+shift+4")
        keyboard("type", "--clearmodifiers", "moon")
        keyboard("key", "--clearmodifiers", "--delay", "80", "Return", "End")
        keyboard("type", "--clearmodifiers", " tonight")
        prose = prose.replace("─ The Moon ─", "─ The Moon tonight ─")
        save_and_check(prose, terminal=False)
        keyboard("key", "--clearmodifiers", "--delay", "80", "ctrl+shift+k", "2")
        prose = prose.replace("─ The Moon tonight ─", "─ ─ The Moon tonight")
        save_and_check(prose, terminal=False)
        keyboard("key", "--clearmodifiers", "ctrl+Prior")
        # On this Xvfb keymap, asking xdotool for F9 by name also pressed
        # Alt (Wayland key 56). Use the physical X11 evdev keycodes so only
        # the requested modifiers reach the editor through Weston.
        f9, f12 = 75, 96
        keyboard("key", "--clearmodifiers", f"ctrl+shift+{f9}")
        wait_for("Switch Manuscript View", lambda: last_command() == "switchManuscriptView")
        before_delete = delete_once()
        save_and_check(prose, terminal=False, read_only_since=before_delete)

        keyboard("key", "--clearmodifiers", f"shift+{f12}")
        wait_for("Edit Pretty Text", lambda: last_command() == "editPrettyText")
        delete_once()
        save_and_check(prose[1:], terminal=False)
        keyboard("key", "--clearmodifiers", "ctrl+z")
        save_and_check(prose, terminal=False)
        print("Wayland verified title navigation and restyling. Delete left read-only Pretty Text intact, "
              "removed one letter after Edit Pretty Text, and one Undo restored the manuscript.", flush=True)
        keyboard("key", "--clearmodifiers", "alt+w")
        if editor.wait(timeout=8) != 0:
            raise AssertionError("Closing the editor failed")
    except BaseException:
        print("Manuscript bytes:", repr(manuscript.read_bytes()), file=sys.stderr)
        if client_log.exists():
            events = [line for line in client_log.read_text(errors="replace").splitlines()
                      if re.search(r"\bwl_keyboard\S*\.key\(|\.set_title\(", line)]
            print("Last recorded command:", last_command(), file=sys.stderr)
            print("\n".join(events[-32:]), file=sys.stderr)
        for log in (compositor_log, client_log):
            if log.exists():
                print(f"--- {log.name} ---\n{log.read_text(errors='replace')[-7000:]}", file=sys.stderr)
        raise
    finally:
        compositor_fd.close()
        client_fd.close()
        for process in reversed(processes):
            if process.poll() is None:
                process.terminate()
                try:
                    process.wait(timeout=3)
                except subprocess.TimeoutExpired:
                    process.kill()
                    process.wait(timeout=3)


if __name__ == "__main__":
    if len(sys.argv) != 2:
        sys.exit("usage: xvfb-run -a dbus-run-session -- python3 tests/check-wayland.py ./prettywriter")
    with tempfile.TemporaryDirectory(prefix="prettywriter-wayland-") as directory:
        check(Path(sys.argv[1]).resolve(), Path(directory))
