#!/bin/sh
# Run as root on a fresh target with Xvfb and a font installed. Dependencies
# are resolved by the package manager. The optional second argument selects
# an existing X display. The CI desktop profile requests an additional
# installed Wayland check under an ordinary account.
set -eu
packages=$(cd "$1" && pwd)
scripts=$(cd "$(dirname "$0")" && pwd)
external_display=${2:-}
work=$(mktemp -d)
editor_pid= server_pid=
cleanup() {
    [ -z "$editor_pid" ] || kill "$editor_pid" 2>/dev/null || :
    [ -z "$server_pid" ] || kill "$server_pid" 2>/dev/null || :
    # Desktop services can still be writing their last settings as D-Bus exits.
    rm -rf "$work" 2>/dev/null || { sleep 2; rm -rf "$work"; }
}
trap cleanup EXIT

test "$(uname -s)" = FreeBSD
major=$(freebsd-version -u | cut -d . -f1)
set -- "$packages"/prettywriter-*-FreeBSD-"$major"-amd64.pkg
test "$#" = 1
test -f "$1"
release=$1
fixture="$packages/UpgradeFixture.pkg"
prefix=/usr/local
expected=$(pkg query -F "$release" '%v')
product_version=${expected%_*}
test "$(basename "$release")" = "prettywriter-$expected-FreeBSD-$major-amd64.pkg"
install_package() { pkg install -y "$1"; }
installed_version() { pkg query '%v' prettywriter; }
remove_package() { pkg delete -y prettywriter; }
verify_docs() {
    test -s "$prefix/share/doc/prettywriter/BETTER_AGENTS.md"
    test -s "$prefix/share/doc/prettywriter/Pretty-Text-Format.txt"
    test -s "$prefix/share/doc/prettywriter/Product-Notices.txt"
    test -s "$prefix/share/doc/prettywriter/CC-BY-4.0.txt"
    test -s "$prefix/share/doc/prettywriter/COPYING-MyThes"
    test -s "$prefix/share/doc/prettywriter/COPYING-BSD-first"
}
export LC_ALL=en_US.UTF-8
test ! -e "$prefix/bin/prettywriter"
export HOME="$work/home" XDG_CONFIG_HOME="$work/home/config" XDG_RUNTIME_DIR="$work/runtime"
mkdir -p "$HOME/Manuscripts" "$XDG_CONFIG_HOME/prettywriter" "$XDG_RUNTIME_DIR"
chmod 700 "$XDG_RUNTIME_DIR"
cd "$HOME/Manuscripts"
name='Lluna – capítol 1.pretty.txt'
stem=${name%.txt}
printf '%s\n' 'Lluna//Crumb 1: The Inspector: A goose audits the moon for bumps.' > "$name"
printf '%s\n' '{"version":2,"bookmarks":[]}' > "$stem.bookmarks.json"
printf '%s\n' 'Núria, the inspector' > "$stem.characters.txt"
printf '%s\n' 'Moon, Luna' > "$stem.recurring.txt"
printf '%s\n' 'Lluna' > "$stem.dictionary.txt"

if [ -f "$fixture" ]; then
    fixture_version=$(pkg query -F "$fixture" '%v')
    test "$(pkg version -t "$fixture_version" "$expected")" = '<'
    install_package "$fixture"
    test "$(installed_version)" = "$fixture_version"
else
    install_package "$release"
fi
if [ -n "$external_display" ]; then
    DISPLAY=$external_display
else
    Xvfb -screen 0 1280x800x24 -nolisten tcp -displayfd 1 > "$work/display" &
    server_pid=$!
    attempt=0
    while [ ! -s "$work/display" ]; do
        test "$attempt" -lt 60
        kill -0 "$server_pid"
        attempt=$((attempt + 1))
        sleep 1
    done
    DISPLAY=":$(cat "$work/display")"
fi
export DISPLAY QT_QPA_PLATFORM=xcb
prettywriter -- "$PWD/$name" &
editor_pid=$!
attempt=0
while :; do
    set -- "$name".*.bak
    [ ! -f "$1" ] || break
    test "$attempt" -lt 60
    kill -0 "$editor_pid"
    attempt=$((attempt + 1))
    sleep 1
done
cmp "$name" "$1"
kill "$editor_pid"
wait "$editor_pid" || :
editor_pid=
# Preserve writer-owned material, including the actual saved preferences.
settings="$XDG_CONFIG_HOME/prettywriter/settings.ini"
test -s "$settings"
mkdir "$work/before"
cp ./* "$work/before/"
cp "$settings" "$work/settings"

if [ -f "$fixture" ]; then install_package "$release"; fi
test "$(installed_version)" = "$expected"
test "$(prettywriter --version)" = "Pretty Writer™ $product_version"
pkg check -s prettywriter
if [ -n "${PRETTYWRITER_SOURCE_COMMIT:-}" ]; then
    pkg query '%At %Av' prettywriter | grep -Fx "source_commit $PRETTYWRITER_SOURCE_COMMIT"
fi
pkg query '%dn' prettywriter | grep -Fx noto-emoji
pkg query '%dn' prettywriter | grep -Fx kf6-syntax-highlighting
test ! -e "$prefix/share/prettywriter/upgrade-fixture"
desktop="$prefix/share/applications/org.thecrumbs.PrettyWriter.desktop"
grep -Fx 'Exec=prettywriter %F' "$desktop"
test -s "$prefix/share/icons/hicolor/256x256/apps/org.thecrumbs.PrettyWriter.png"
verify_docs
prettywriter --smoke-test
# Every installation runs the package checks. Only the two FreeBSD 15
# desktops also record the individual editing sessions.
if [ -n "${PRETTYWRITER_REGRESSION_EVIDENCE:-}" ]; then
    mkdir -p "$PRETTYWRITER_REGRESSION_EVIDENCE"
    {
        freebsd-version -u
        pkg query '%n-%v' prettywriter
        prettywriter --version
        echo "The installed files, dependencies, desktop entry and application checks passed."
    } > "$PRETTYWRITER_REGRESSION_EVIDENCE/installation.txt"
fi
if [ -n "$server_pid" ]; then
    kill "$server_pid"
    wait "$server_pid" || :
    server_pid=
fi
desktop_status=0
if [ -n "${PRETTYWRITER_WAYLAND_USER:-}" ]; then
    chmod 711 "$work"
    if [ -n "${PRETTYWRITER_REGRESSION_EVIDENCE:-}" ]; then
        chown "$PRETTYWRITER_WAYLAND_USER" "$PRETTYWRITER_REGRESSION_EVIDENCE"
    fi
    # Keep both traces even if the first desktop exposes a regression.
    mkdir "$work/wayland"
    cp "$name" "$stem".*.txt "$stem".bookmarks.json "$scripts/test-plasma-wayland.sh" "$work/wayland/"
    chown -R "$PRETTYWRITER_WAYLAND_USER" "$work/wayland"
    (cd "$work/wayland" && su -m "$PRETTYWRITER_WAYLAND_USER" -c 'sh ./test-plasma-wayland.sh') || desktop_status=1
    cmp "$name" "$work/wayland/$name" || desktop_status=1
    if [ -n "${PRETTYWRITER_REGRESSION_EVIDENCE:-}" ]; then
        mkdir "$work/x11"
        cp "$scripts/test-installed-x11.sh" "$work/x11/"
        chown -R "$PRETTYWRITER_WAYLAND_USER" "$work/x11"
        (cd "$work/x11" && su -m "$PRETTYWRITER_WAYLAND_USER" -c 'sh ./test-installed-x11.sh') || desktop_status=1
    fi
fi
for file in "$work/before/"*; do cmp "$file" "$(basename "$file")"; done
cmp "$settings" "$work/settings"

remove_package
test ! -e "$prefix/bin/prettywriter"
test ! -e "$desktop"
for file in "$work/before/"*; do cmp "$file" "$(basename "$file")"; done
cmp "$settings" "$work/settings"
exit "$desktop_status"
