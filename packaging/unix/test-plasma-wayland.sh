#!/bin/sh
# The clean FreeBSD install test supplies an isolated, writer-owned directory
# containing one copy of a manuscript and its companions.
set -eu
test "$(id -u)" != 0
USER=$(id -un)
export USER LOGNAME="$USER"
export HOME="$PWD" XDG_CONFIG_HOME="$PWD/config" XDG_DATA_HOME="$PWD/data"
export XDG_CACHE_HOME="$PWD/cache" XDG_STATE_HOME="$PWD/state" XDG_RUNTIME_DIR="$PWD/runtime"
mkdir -p "$XDG_CONFIG_HOME" "$XDG_DATA_HOME" "$XDG_CACHE_HOME" "$XDG_STATE_HOME" "$XDG_RUNTIME_DIR"
chmod 700 "$XDG_RUNTIME_DIR"
unset DISPLAY WAYLAND_DISPLAY XAUTHORITY DBUS_SESSION_BUS_ADDRESS
export XDG_SESSION_TYPE=wayland QT_QUICK_BACKEND=software QT_QPA_PLATFORM=wayland
dbus-run-session -- sh -eu <<'WAYLAND'
compositor= shell_pid= editor_pid= input_server=
phase='starting the Wayland compositor'
cleanup() {
    result=$?
    if [ "$result" != 0 ]; then
        echo "FreeBSD Wayland check failed while $phase" >&2
        for log in compositor.log plasmashell.log editor.log; do
            if [ -s "$log" ]; then
                echo "$log" >&2
                tail -n 60 "$log" >&2
            fi
        done
    fi
    if [ "$PRETTYWRITER_WAYLAND_DESKTOP" = cage ]; then : > cage-finished; fi
    for pid in "$editor_pid" "$shell_pid" "$compositor" "$input_server"; do
        [ -z "$pid" ] || kill "$pid" 2>/dev/null || :
    done
    wait || :
}
trap cleanup EXIT
has_frame() {
    grep -Eq 'wl_surface[^.]*\.attach\(wl_buffer' "$1"
}
pkg query '%n %v' qt6-base qt6-wayland
# Both compositors take input from this private X server. The installed
# editor and Plasma connect only to Wayland. No physical GPU is required.
Xvfb -screen 0 2560x1600x24 -nolisten tcp -displayfd 1 > input-display &
input_server=$!
for attempt in $(jot 60); do
    kill -0 "$input_server"
    [ ! -s input-display ] || break
    sleep 1
done
read -r number < input-display
case "$PRETTYWRITER_WAYLAND_DESKTOP" in
plasma)
    pkg query '%n %v' plasma6-kwin plasma6-plasma-desktop plasma6-plasma-workspace
    export XDG_CURRENT_DESKTOP=KDE KDE_SESSION_VERSION=6 WAYLAND_DISPLAY=prettywriter-ci
    export PRETTYWRITER_TEST_INPUT_DISPLAY=":$number"
    KWIN_COMPOSE=Q kwin_wayland --x11-display "$PRETTYWRITER_TEST_INPUT_DISPLAY" --width 2560 --height 1600 --no-lockscreen --socket "$WAYLAND_DISPLAY" >compositor.log 2>&1 &
    ;;
cage)
    pkg query '%n %v' cage
    DISPLAY=":$number" WLR_BACKENDS=x11 WLR_RENDERER=pixman cage -- sh -c '
        echo "$WAYLAND_DISPLAY" > cage-display
        for second in $(jot 1200); do
            [ ! -f cage-finished ] || exit 0
            sleep 1
        done' >compositor.log 2>&1 &
    ;;
*) exit 1 ;;
esac
compositor=$!
for attempt in $(jot 60); do
    kill -0 "$compositor"
    if [ -s cage-display ]; then read -r WAYLAND_DISPLAY < cage-display; export WAYLAND_DISPLAY; fi
    if [ -n "${WAYLAND_DISPLAY:-}" ] && [ -S "$XDG_RUNTIME_DIR/$WAYLAND_DISPLAY" ]; then break; fi
    sleep 1
done
test -S "$XDG_RUNTIME_DIR/$WAYLAND_DISPLAY"
if [ "$PRETTYWRITER_WAYLAND_DESKTOP" = plasma ]; then
    phase='focusing the compositor window for native keyboard input'
    # KWin publishes the process ID on its output window. xdotool's title
    # search reads a different X11 property from the one KWin uses.
    host_display() { DISPLAY="$PRETTYWRITER_TEST_INPUT_DISPLAY" "$@"; }
    if ! compositor_window=$(host_display timeout 30 xdotool search --onlyvisible --limit 1 --sync --pid "$compositor"); then
        host_display xwininfo -root -tree >&2
        exit 1
    fi
    host_display xprop -id "$compositor_window" _NET_WM_PID _NET_WM_NAME WM_NAME
    host_display timeout 15 xdotool windowfocus --sync "$compositor_window"
    focused_window=$(host_display xdotool getwindowfocus -f)
    echo "KWin output window $compositor_window, focused window $focused_window."
    test "$focused_window" = "$compositor_window"
    # Plasma loads its desktop only after the activity manager starts. D-Bus
    # services must inherit the display chosen after the session bus started.
    phase='starting the Plasma activity manager'
    dbus-update-activation-environment WAYLAND_DISPLAY XDG_CURRENT_DESKTOP KDE_SESSION_VERSION QT_QPA_PLATFORM
    gdbus wait --session --activate=org.kde.ActivityManager --timeout 45 org.kde.ActivityManager
    phase='waiting for the Plasma desktop to display its first frame'
    WAYLAND_DEBUG=client plasmashell --no-respawn >plasmashell.log 2>&1 &
    shell_pid=$!
    gdbus wait --session --timeout 90 org.kde.plasmashell
    # The bus name is registered before the desktop's first Wayland frame.
    for attempt in $(jot 60); do
        kill -0 "$shell_pid" "$compositor"
        if has_frame plasmashell.log; then break; fi
        sleep 1
    done
    has_frame plasmashell.log
    gdbus call --session --dest org.kde.plasmashell --object-path /PlasmaShell \
        --method org.freedesktop.DBus.Properties.Get org.kde.PlasmaShell shell | grep -F org.kde.plasma.desktop
fi
phase='launching the installed editor'
/usr/local/bin/prettywriter --smoke-test
if [ -n "${PRETTYWRITER_REGRESSION_EVIDENCE:-}" ]; then
    if [ "$PRETTYWRITER_WAYLAND_DESKTOP" = plasma ]; then
        phase='waiting for Plasma to deliver keyboard input consistently'
        # Only the disposable window may be reopened during desktop startup.
        # Each actual editing session must still pass on its first launch.
        log="$PRETTYWRITER_REGRESSION_EVIDENCE/plasma-keyboard.log"
        ready=no
        for attempt in $(jot 5); do
            kill -0 "$shell_pid" "$compositor" "$input_server"
            if /tmp/prettywriter-regression-driver/capture-desktop --check-keyboard >> "$log" 2>&1; then
                ready=yes
                break
            fi
        done
        cat "$log"
        test "$ready" = yes
    fi
    phase='editing, saving, closing and reopening with the installed editor'
    editing_status=0
    /usr/local/bin/python3 /tmp/prettywriter-regression-driver/run.py /usr/local/bin/prettywriter "$PRETTYWRITER_REGRESSION_EVIDENCE/wayland" || editing_status=$?
    /usr/local/bin/python3 /tmp/prettywriter-regression-driver/run.py /usr/local/bin/prettywriter "$PRETTYWRITER_REGRESSION_EVIDENCE/wayland" --case appearance || editing_status=$?
    test "$editing_status" -eq 0
fi
set -- ./*.pretty.txt
test "$#" = 1
name=$1
WAYLAND_DEBUG=client /usr/local/bin/prettywriter -- "$name" >editor.log 2>&1 &
editor_pid=$!
phase='checking the editor window and its manuscript backup'
for attempt in $(jot 60); do
    set -- "$name".*.bak
    if [ -f "$1" ] && has_frame editor.log; then break; fi
    kill -0 "$editor_pid" "$compositor"
    sleep 1
done
cmp "$name" "$1"
grep -E 'xdg_toplevel.*set_app_id\("org\.thecrumbs\.PrettyWriter"\)' editor.log >/dev/null
has_frame editor.log
kill -0 "$editor_pid" "$compositor"
if [ -n "$shell_pid" ]; then kill -0 "$shell_pid"; fi
echo "The installed Wayland editor displayed the manuscript and made an exact backup under $PRETTYWRITER_WAYLAND_DESKTOP."
WAYLAND
