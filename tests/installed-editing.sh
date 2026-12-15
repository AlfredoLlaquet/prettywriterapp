#!/bin/sh
# Build the independent Qt input driver. run.py loads it only into the
# disposable test process. The installed application does not depend on it.
set -eu
[ "$#" -eq 2 ] && { [ "$1" = build ] || [ "$1" = observe ]; } || {
    echo "usage: sh tests/installed-editing.sh build|observe OUTPUT_DIRECTORY" >&2
    exit 2
}
tests=$(cd "$(dirname "$0")" && pwd)
out=$2
moc=${MOC:-$(pkg-config --variable=libexecdir Qt6Core)/moc}
if [ "$1" = observe ]; then
    # The X11 writing tests use desktop input. Keep their read-only observer
    # separate from the driver that sends Qt events in the other tests.
    mkdir -p "$out/observe/generic"
    "$moc" "$tests/regression/writing_observer.cpp" -o "$out/writing_observer.moc"
    ${CXX:-c++} -std=c++17 -fPIC -shared ${QT_DRIVER_CFLAGS:-$(pkg-config --cflags Qt6Widgets)} \
        -I"$out" "$tests/regression/writing_observer.cpp" -o "$out/observe/generic/libprettywriter_regression.so" \
        ${QT_DRIVER_LIBS:-$(pkg-config --libs Qt6Widgets)}
    exit 0
fi
mkdir -p "$out/generic"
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
