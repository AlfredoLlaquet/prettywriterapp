#!/bin/sh
# Build the independent Qt input driver. run.py loads it only into the
# disposable test process. The installed application does not depend on it.
set -eu
[ "$#" -eq 2 ] && [ "$1" = build ] || { echo "usage: sh tests/installed-editing.sh build OUTPUT_DIRECTORY" >&2; exit 2; }
tests=$(cd "$(dirname "$0")" && pwd)
out=$2
mkdir -p "$out/generic"
moc=${MOC:-$(pkg-config --variable=libexecdir Qt6Core)/moc}
"$moc" "$tests/regression/driver.cpp" -o "$out/driver.moc"
# pkg-config produces the separate compiler and linker arguments.
${CXX:-c++} -std=c++17 -fPIC -shared ${QT_DRIVER_CFLAGS:-$(pkg-config --cflags Qt6Widgets)} \
    -I"$out" "$tests/regression/driver.cpp" -o "$out/generic/libprettywriter_regression.so" \
    ${QT_DRIVER_LIBS:-$(pkg-config --libs Qt6Widgets)}
${CXX:-c++} -std=c++17 -fPIC ${QT_DRIVER_CFLAGS:-$(pkg-config --cflags Qt6Widgets)} \
    "$tests/regression/capture-desktop.cpp" -o "$out/capture-desktop" \
    ${QT_DRIVER_LIBS:-$(pkg-config --libs Qt6Widgets)}
cp "$tests/regression/menu_sessions.py" "$tests/regression/rendering_sessions.py" "$tests/regression/area_sessions.py" "$tests/regression/run.py" "$tests/regression/literal_sessions.py" "$tests/regression/command-coverage.tsv" \
    "$tests/regression/pretty-text-reference.json" "$tests/../docs/Pretty-Text-Format.txt" "$out/"
