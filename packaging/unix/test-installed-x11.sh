#!/bin/sh
# Run as the desktop account in an empty working directory on the installation VM.
set -eu
test "$(id -u)" != 0
export HOME="$PWD" XDG_CONFIG_HOME="$PWD/config" XDG_DATA_HOME="$PWD/data"
export XDG_RUNTIME_DIR="$PWD/runtime" XDG_CACHE_HOME="$PWD/cache"
mkdir -p "$XDG_CONFIG_HOME" "$XDG_DATA_HOME" "$XDG_RUNTIME_DIR" "$XDG_CACHE_HOME"
chmod 700 "$XDG_RUNTIME_DIR"
unset WAYLAND_DISPLAY DISPLAY XAUTHORITY DBUS_SESSION_BUS_ADDRESS
export QT_QPA_PLATFORM=xcb XDG_SESSION_TYPE=x11 QT_QUICK_BACKEND=software
dbus-run-session -- sh -eu <<'DESKTOP'
server= manager= shell_pid=
cleanup() {
    for pid in "$shell_pid" "$manager" "$server"; do
        [ -z "$pid" ] || kill "$pid" 2>/dev/null || :
    done
    wait || :
}
trap cleanup EXIT
start_virtual_display() {
    : > display
    Xvfb "$@" -nolisten tcp -displayfd 1 > display &
    server=$!
    for attempt in $(jot 60); do
        kill -0 "$server"
        [ ! -s display ] || break
        sleep 1
    done
    read -r number < display
    export DISPLAY=":$number"
}
start_virtual_display -screen 0 2560x1600x24
if [ "$PRETTYWRITER_WAYLAND_DESKTOP" = plasma ]; then
    export XDG_CURRENT_DESKTOP=KDE KDE_SESSION_VERSION=6
    dbus-update-activation-environment DISPLAY XDG_CURRENT_DESKTOP KDE_SESSION_VERSION QT_QPA_PLATFORM
    KWIN_COMPOSE=N kwin_x11 --replace > kwin.log 2>&1 &
    manager=$!
    gdbus wait --session --timeout 60 org.kde.KWin
    gdbus wait --session --activate=org.kde.ActivityManager --timeout 60 org.kde.ActivityManager
    plasmashell --no-respawn > plasmashell.log 2>&1 &
    shell_pid=$!
    gdbus wait --session --timeout 90 org.kde.plasmashell
    gdbus call --session --dest org.kde.plasmashell --object-path /PlasmaShell \
        --method org.freedesktop.DBus.Properties.Get org.kde.PlasmaShell shell | grep -F org.kde.plasma.desktop
    export PRETTYWRITER_TEST_X11_COPY=1
fi
/usr/local/bin/prettywriter --smoke-test
# Keep independent appearance evidence even when an editing check fails.
result=0
/usr/local/bin/python3 /tmp/prettywriter-regression-driver/run.py /usr/local/bin/prettywriter "$PRETTYWRITER_REGRESSION_EVIDENCE/x11" || result=1
/usr/local/bin/python3 /tmp/prettywriter-regression-driver/run.py /usr/local/bin/prettywriter "$PRETTYWRITER_REGRESSION_EVIDENCE/x11" --case appearance || result=1
if [ -n "$manager" ]; then
    kill -0 "$manager" "$shell_pid"
    # Run on the installed package in this ordinary account. Each test
    # copies the desktop colors to its own otherwise empty settings folder.
    driver=/tmp/prettywriter-regression-driver
    export QT_QPA_PLATFORMTHEME=kde
    for scheme in BreezeLight BreezeDark; do
        plasma-apply-colorscheme "$scheme"
        export PRETTYWRITER_TEST_DARK_DESKTOP=0
        if [ "$scheme" = BreezeDark ]; then export PRETTYWRITER_TEST_DARK_DESKTOP=1; fi
        PYTHONPATH="$driver" /usr/local/bin/python3 - "$driver" "$PRETTYWRITER_REGRESSION_EVIDENCE/$scheme" <<'PYTHON' || result=1
from pathlib import Path
import sys
from writing_desktop import Desktop

desktop = Desktop(Path("/usr/local/bin/prettywriter"), Path(sys.argv[1]), Path(sys.argv[2]), False)
desktop.keyboard()
desktop.keyboard_menu()
desktop.names()
desktop.writing()
desktop.save_failure()
PYTHON
    done
else
    # Use separate X screens so Qt can assign each one its own scale.
    # Xvfb's RandR outputs otherwise share the same name.
    kill "$server"
    wait "$server" || :
    start_virtual_display -extension RANDR -screen 0 1920x1200x24 -screen 1 2160x1500x24
    QT_SCREEN_SCALE_FACTORS='1;1.5' QT_SCALE_FACTOR_ROUNDING_POLICY=PassThrough \
        /usr/local/bin/python3 /tmp/prettywriter-regression-driver/run.py /usr/local/bin/prettywriter \
        "$PRETTYWRITER_REGRESSION_EVIDENCE/x11" --case displays || result=1
fi
exit "$result"
DESKTOP
