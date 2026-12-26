#!/bin/bash
# style.sh                      list every part and its styles
# style.sh <part> next|<name>   e.g. style.sh workspaces dots
#
# A part is a folder in styles/, a style is a file in it.

cd "$(dirname "$(readlink -f "$0")")/.." || exit 1
active="active-styles.css"

current() { sed -n "s|.*styles/$1/\(.*\)\.css.*|\1|p" "$active" 2>/dev/null; }
parts() { basename -a styles/*/; }
names() { basename -s .css -a "styles/$1"/*.css; }

if [[ ! $1 ]]; then
    for part in $(parts); do
        echo "$part: $(names "$part" | sed "s/^$(current "$part")\$/[&]/" | paste -sd ' ')"
    done
    exit
fi

part=$1 new=$2
if [[ ! -d styles/$part ]]; then
    echo "No part called '$part'. Available: $(parts | paste -sd ' ')" >&2
    exit 1
fi

if [[ $new == next ]]; then
    new=$(names "$part" | grep -xA1 "$(current "$part")" | sed -n 2p)
    [[ $new ]] || new=$(names "$part" | head -1)
fi

if [[ ! $new || ! -f styles/$part/$new.css ]]; then
    echo "No $part style called '$new'. Available: $(names "$part" | paste -sd ' ')" >&2
    exit 1
fi

# Written in one go, waybar reloads its styles on every change to this file
imports=$(for p in $(parts); do
    [[ $p == "$part" ]] && style=$new || style=$(current "$p")
    echo "@import url(\"styles/$p/${style:-$(names "$p" | head -1)}.css\");"
done)
echo "$imports" >"$active"
