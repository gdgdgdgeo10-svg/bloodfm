#!/bin/bash
set -eu
app=$(realpath "$(dirname "$0")/foliofm")
root=$(mktemp -d)
cleanup() {
    # GVfs may finish writing metadata just after the test bus exits.
    for delay in 0.1 0.3 0.6; do
        if rm -rf -- "$root" 2>/dev/null; then return; fi
        sleep "$delay"
    done
    rm -rf -- "$root"
}
trap cleanup EXIT
export HOME=$root XDG_DATA_HOME=$root/data XDG_CONFIG_HOME=$root/config XDG_CACHE_HOME=$root/cache XDG_RUNTIME_DIR=$root/run
mkdir -m700 "$XDG_DATA_HOME" "$XDG_CONFIG_HOME" "$XDG_CACHE_HOME" "$XDG_RUNTIME_DIR"
cd "$root"
dbus-run-session -- bash -ec '
    app=$1
    mkdir "Мои файлы"
    echo original >"Мои файлы/пример.txt"
    gio trash -- "Мои файлы/пример.txt"
    test -f "$XDG_DATA_HOME/Trash/files/пример.txt"
    test "$(gio list -u trash:/// | wc -l)" = 1
    uri=$(gio list -u trash:/// | head -1)
    test "$(gio info -a trash::orig-path "$uri" | grep -c "trash::orig-path:")" = 1
    echo occupied >"Мои файлы/пример.txt"
    if gio trash --restore -- "$uri"; then exit 1; fi
    grep -qx occupied "Мои файлы/пример.txt"
    mv "Мои файлы/пример.txt" occupied
    "$app" trash:/// &
    pid=$!
    xdotool search --sync --onlyvisible --name "^Folio FM$" windowfocus sleep 1
    xdotool key Menu sleep .4 key --delay 100 Home Down Return
    for i in {1..50}; do test -f "Мои файлы/пример.txt" && break; sleep .1; done
    grep -qx original "Мои файлы/пример.txt"
    xdotool search --onlyvisible --name "^Folio FM$" windowfocus sleep .4
    xdotool key Escape
    wait "$pid"
    echo "Trash restore OK"
' bash "$app"
