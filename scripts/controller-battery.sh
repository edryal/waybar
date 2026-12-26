#!/bin/bash

STATE_FILE="$HOME/.cache/dualsense-lightbar-state"
DIM="<span color='#8c8794'>_</span>"

render() {
    local dir pct status class="" note="" lightbar=on
    json='{"text":""}'

    for dir in /sys/class/power_supply/ps-controller-battery-*; do
        { read -r pct <"$dir/capacity" && read -r status <"$dir/status"; } 2>/dev/null && break
    done
    [[ $pct && $status ]] || return

    ((pct <= 20)) && class=warning
    ((pct <= 10)) && class=critical
    [[ $status == Charging ]] && class=charging note=", charging"
    [[ $status == Full ]] && note=", full"
    [[ -r $STATE_FILE ]] && read -r lightbar <"$STATE_FILE"

    printf -v json '{"text":"%s%%","class":"%s","tooltip":"<b>DualSense</b>\\n%s   %s%%%s\\n%s  %s"}' \
        "$pct" "$class" "${DIM/_/Battery}" "$pct" "$note" "${DIM/_/Lightbar}" "$lightbar"
}

# Waiting on an empty pipe instead of running "sleep" keeps this to one process
exec 3<> <(:)

while kill -0 "$PPID" 2>/dev/null; do
    render
    [[ $json != "$last" ]] && printf '%s\n' "$json"
    last=$json
    read -r -t 2 -u 3
done
